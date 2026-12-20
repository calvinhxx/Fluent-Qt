#!/usr/bin/env python3
"""Stage and verify an exact GitHub Release inventory before publication."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import time
from pathlib import Path
from typing import BinaryIO

CHECKSUMS = "SHA256SUMS.txt"
DRAFT_LOOKUP_DELAYS = (1, 2, 4, 8)
TAG = re.compile(r"v[0-9]+\.[0-9]+\.[0-9]+(?:-rc\.[0-9]+)?")


def sha256(stream: BinaryIO) -> str:
    digest = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        digest.update(block)
    return digest.hexdigest()


def local_inventory(paths: list[Path]) -> dict[str, str]:
    files = {path.name: path for path in paths}
    if len(files) != len(paths) or CHECKSUMS not in files or len(files) < 2:
        raise ValueError("Expected unique package names and SHA256SUMS.txt")
    digests = {}
    for name, path in files.items():
        if (not path.is_file() or path.is_symlink() or not path.stat().st_size
                or any(c in name for c in "#\n\r\\")):
            raise ValueError(f"Invalid release asset: {path}")
        with path.open("rb") as stream:
            digests[name] = sha256(stream)
    expected = "".join(f"{digests[name]}  {name}\n" for name in sorted(files) if name != CHECKSUMS)
    if files[CHECKSUMS].read_bytes() != expected.encode("utf-8"):
        raise ValueError("SHA256SUMS.txt must cover all staged files exactly")
    return digests


class GitHub:
    def __init__(self, repo: str, tag: str, notes: Path):
        if not TAG.fullmatch(tag):
            raise ValueError("Unsupported release tag")
        self.repo = repo
        self.tag = tag
        self.endpoint = f"repos/{repo}/releases"
        self.title = f"Fluent-Qt {tag}"
        self.notes = notes.read_text(encoding="utf-8").rstrip()
        self.metadata = ["--repo", repo, "--title", self.title, "--notes-file", str(notes)]

    def pages(self, endpoint: str) -> list[dict]:
        data = subprocess.check_output(
            ["gh", "api", endpoint + "?per_page=100", "--paginate", "--slurp"]
        )
        return [entry for page in json.loads(data) for entry in page]

    def lookup(self) -> dict | None:
        # The tag endpoint alone cannot distinguish a draft from an absent release.
        matches = [r for r in self.pages(self.endpoint) if r["tag_name"] == self.tag]
        if len(matches) > 1:
            raise ValueError(f"Multiple releases already use {self.tag}")
        return matches[0] if matches else None

    def check_state(self, release_id: int, draft: bool, prerelease: bool) -> dict:
        data = json.loads(subprocess.check_output(["gh", "api", f"{self.endpoint}/{release_id}"]))
        if (data["id"] != release_id or data["tag_name"] != self.tag
                or data["draft"] is not draft or data["prerelease"] is not prerelease):
            raise ValueError("Release identity or publication state changed")
        return data

    def create(self, prerelease: bool) -> None:
        subprocess.run(["gh", "release", "create", self.tag, *self.metadata, "--verify-tag",
                        "--draft", f"--prerelease={str(prerelease).lower()}"], check=True)

    def assets(self, release_id: int) -> list[dict]:
        return self.pages(f"{self.endpoint}/{release_id}/assets")

    def download_digest(self, asset_id: int) -> str:
        # Older assets may lack a server-supplied digest. Never accept size alone.
        command = ["gh", "api", f"{self.endpoint}/assets/{asset_id}",
                   "-H", "Accept: application/octet-stream"]
        with subprocess.Popen(command, stdout=subprocess.PIPE) as process:
            digest = sha256(process.stdout)
            if process.wait():
                raise ValueError(f"Could not read asset {asset_id}")
            return digest

    def upload(self, paths: list[Path], *, replace: bool) -> None:
        command = ["gh", "release", "upload", self.tag, "--repo", self.repo]
        if replace:
            command.append("--clobber")
        subprocess.run([*command, *(str(path) for path in paths)], check=True)

    def edit(self, draft: bool, prerelease: bool) -> None:
        subprocess.run(["gh", "release", "edit", self.tag, *self.metadata,
                        f"--draft={str(draft).lower()}", f"--prerelease={str(prerelease).lower()}"],
                       check=True)


def differences(client: GitHub, release_id: int, expected: dict[str, str]) -> tuple[set[str], set[str]]:
    seen = set()
    conflicts = set()
    for asset in client.assets(release_id):
        name = asset["name"]
        if name in seen or name not in expected:
            raise ValueError(f"Unexpected or duplicate remote asset: {name}")
        seen.add(name)
        if asset["state"] != "uploaded":
            conflicts.add(name)
            continue
        digest = asset.get("digest") or "sha256:" + client.download_digest(asset["id"])
        if digest != "sha256:" + expected[name]:
            conflicts.add(name)
    return expected.keys() - seen, conflicts


def publish(client: GitHub, paths: list[Path], *, draft: bool, prerelease: bool) -> None:
    expected = local_inventory(paths)
    files = {p.name: p for p in paths}
    release = client.lookup()
    if release is None:
        client.create(prerelease)
        # A successful create can take a few seconds to appear in the list.
        # Only retry an absent record. Never repeat a write or hide API errors.
        release = client.lookup()
        for delay in DRAFT_LOOKUP_DELAYS:
            if release is not None:
                break
            print(f"Waiting {delay}s for draft {client.tag} to appear", flush=True)
            time.sleep(delay)
            release = client.lookup()
        if (release is None or release["draft"] is not True
                or release["prerelease"] is not prerelease or release["tag_name"] != client.tag):
            raise ValueError(f"New draft could not be confirmed for {client.tag}. Check Releases before retrying.")
    release_id = release["id"]
    is_draft = release["draft"]
    if not is_draft and (draft or release["prerelease"] != prerelease):
        raise ValueError("Refusing to change the publication state of an existing public release")
    def check_original_state() -> dict:
        return client.check_state(release_id, is_draft, release["prerelease"])

    def inspect() -> tuple[set[str], set[str]]:
        missing, conflicts = differences(client, release_id, expected)
        if conflicts and not is_draft:
            raise ValueError(f"Conflicting public assets: {sorted(conflicts)}")
        return missing, conflicts

    # Keep the aggregate checksum file last. An interrupted run can resume without
    # replacing published data, including packages uploaded by a previous run.
    missing, conflicts = inspect()
    for names in (files.keys() - {CHECKSUMS}, {CHECKSUMS}):
        if not names.intersection(missing | conflicts):
            continue
        for batch, replace in ((names & missing, False), (names & conflicts, True)):
            if batch:
                check_original_state()
                client.upload([files[name] for name in sorted(batch)], replace=replace)
        missing, conflicts = inspect()
        if (missing | conflicts) - {CHECKSUMS}:
            raise ValueError(f"Release verification failed: missing={sorted(missing)}, changed={sorted(conflicts)}")
    if missing or conflicts:
        raise ValueError("Release verification failed: invalid or missing SHA256SUMS.txt")

    current = check_original_state()
    if (draft != is_draft or prerelease != current["prerelease"] or current["name"] != client.title
            or (current["body"] or "").rstrip() != client.notes):
        client.edit(draft, prerelease)
        client.check_state(release_id, draft, prerelease)
    print(f"Verified {len(expected)} GitHub assets for {client.tag}, draft={draft}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--notes", type=Path, required=True)
    parser.add_argument("--draft", choices=("true", "false"), required=True)
    parser.add_argument("--prerelease", choices=("true", "false"), required=True)
    parser.add_argument("assets", type=Path, nargs="+")
    args = parser.parse_args()
    try:
        publish(GitHub(args.repo, args.tag, args.notes), args.assets,
                draft=args.draft == "true", prerelease=args.prerelease == "true")
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"Release failed: {error}")


if __name__ == "__main__":
    main()
