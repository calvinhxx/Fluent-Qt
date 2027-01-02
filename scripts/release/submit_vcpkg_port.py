"""Submit a validated release overlay from an isolated microsoft/vcpkg checkout."""

import argparse
import json
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

from package_vcpkg_overlay import STABLE_TAG, SOURCE_HASH


UPSTREAM = "microsoft/vcpkg"
FORK = "calvinhxx/vcpkg"
PORT = Path("ports/fluent-qt")
VERSIONS = Path("versions/f-/fluent-qt.json")
BASELINE = Path("versions/baseline.json")


def run(*args):
    result = subprocess.run(args, stdout=subprocess.PIPE, encoding="utf-8")
    if result.returncode:
        print(result.stdout, file=sys.stderr)
        result.check_returncode()
    return result.stdout.strip()


def version(port):
    value = json.loads((port / "vcpkg.json").read_bytes())["version-semver"]
    return tuple(map(int, value.split(".")))


def same_archive(left, right):
    left_hash = SOURCE_HASH.search((left / "portfile.cmake").read_text(encoding="utf-8"))
    right_hash = SOURCE_HASH.search((right / "portfile.cmake").read_text(encoding="utf-8"))
    return left_hash and right_hash and left_hash[2].lower() == right_hash[2].lower()


def open_prs():
    # The first, manually submitted port predates the per-release branch names.
    query = ('.[] | select(.head.repo.full_name == "calvinhxx/vcpkg" and '
             '(.head.ref == "add-fluent-qt-1.12.3" or '
             '(.head.ref | startswith("release/fluent-qt-v")))) | '
             '{number, branch: .head.ref, url: .html_url, title, body} | @json')
    rows = run("gh", "api", "--paginate", "-X", "GET", f"repos/{UPSTREAM}/pulls",
               "-f", "state=open", "-f", "base=master", "-f", "per_page=100", "--jq", query)
    return [json.loads(row) for row in rows.splitlines()]


def prepare_fork(upstream_tip):
    """Keep upstream workflow changes out of the port branch push."""
    repo = json.loads(run("gh", "api", f"repos/{FORK}"))
    if (repo.get("parent", {}).get("full_name") != UPSTREAM
            or repo.get("default_branch") != "master"):
        raise ValueError(f"Expected {FORK}:master to be a fork of {UPSTREAM}")
    if repo.get("permissions", {}).get("push") is not True:
        raise ValueError(f"Check VCPKG_PR_TOKEN write access to {FORK} before retrying")

    def fork_tip():
        sha = run("gh", "api", f"repos/{FORK}/git/ref/heads/master", "--jq", ".object.sha")
        if len(sha) != 40 or any(c not in "0123456789abcdef" for c in sha):
            raise ValueError(f"Cannot verify {FORK}:master")
        return sha

    current = fork_tip()
    if current == upstream_tip:
        return
    # The registry checkout has the full upstream history. A missing commit can
    # belong to a diverged or newer fork. Never reset or merge that branch.
    try:
        run("git", "merge-base", "--is-ancestor", current, upstream_tip)
    except subprocess.CalledProcessError as error:
        raise ValueError(f"{FORK}:master is outside this upstream history. "
                         "Inspect the fork and rerun with a fresh checkout.") from error
    if not run("git", "diff", "--name-only", current, upstream_tip, "--", ".github/workflows"):
        return
    print(f"Upstream workflows changed. Syncing {FORK}:master before submission.", flush=True)
    try:
        run("gh", "repo", "sync", FORK, "--source", UPSTREAM, "--branch", "master")
    except subprocess.CalledProcessError as error:
        raise ValueError(f"Sync fork at https://github.com/{FORK} and rerun Submit vcpkg port. "
                         "No release rebuild is needed.") from error
    if fork_tip() != upstream_tip:
        raise ValueError("The fork and validated upstream checkout differ after sync. "
                         "Rerun Submit vcpkg port with a fresh checkout.")


def pr_checklist(template, registered, previous_body):
    kind = "PORT UPDATE" if registered else "NEW PORT"
    heading = "### Port update checklist" if registered else "### New port checklist"
    before, marker, _ = template.partition(f"END OF {kind} CHECKLIST")
    section = before.rsplit("<!--", 1)[-1]
    start = section.find("- [ ] ")
    if not marker or start < 0:
        raise ValueError(f"Cannot find the {kind.lower()} checklist in the upstream PR template")
    checklist = section[start:].strip().replace("REPLACE_WITH_PORT_NAME", PORT.name)
    previous = previous_body.partition(heading)[2].strip()
    if previous:
        lines = previous.splitlines()
        count = len(checklist.splitlines())
        # Keep checked boxes and supporting evidence when the upstream wording still matches.
        if "\n".join(lines[:count]).replace("[x]", "[ ]") == checklist:
            return f"{heading}\n\n{previous}"
    return f"{heading}\n\n{checklist}"


def submit(tag, overlay, dry_run):
    match = STABLE_TAG.fullmatch(tag)
    if not match:
        raise ValueError(f"Expected a stable release tag, got {tag!r}")
    wanted = version(overlay)
    if wanted != tuple(map(int, match.groups())):
        raise ValueError("Release tag and overlay manifest disagree")
    if not Path(".vcpkg-root").is_file() or not BASELINE.is_file() or run("git", "status", "--porcelain"):
        raise ValueError("Run the submitter in a clean vcpkg registry checkout")
    upstream_tip = run("git", "rev-parse", "HEAD")
    registered = PORT.is_dir()
    if registered and version(PORT) >= wanted:
        if version(PORT) == wanted and not same_archive(PORT, overlay):
            raise ValueError(f"Registry already contains a different archive for {tag}")
        print(f"The registry already contains {tag} or newer: https://github.com/{UPSTREAM}/tree/master/{PORT}")
        return

    prs = open_prs()
    if len(prs) > 1:
        raise ValueError("Multiple Fluent-Qt update PRs are open: " + ", ".join(p["url"] for p in prs))
    pr = next(iter(prs), None)
    branch = pr["branch"] if pr else f"release/fluent-qt-{tag}"
    fork_url = f"https://github.com/{FORK}.git"
    ref = f"refs/heads/{branch}"
    # Also recover a successful push followed by a failed PR creation.
    if run("git", "ls-remote", "--heads", fork_url, ref):
        if not pr:
            closed = run("gh", "api", "-X", "GET", f"repos/{UPSTREAM}/pulls", "-f", "state=closed",
                         "-f", f"head=calvinhxx:{branch}", "-f", "base=master", "--jq", ".[0].html_url // empty")
            if closed:
                raise ValueError(f"Review the previously closed PR before resubmitting: {closed}")
        run("git", "fetch", fork_url, ref)
        run("git", "checkout", "--detach", "FETCH_HEAD")
        pending = version(PORT)
        if pending > wanted:
            print(f"A newer release is already pending at {pr['url'] if pr else branch}.")
            return
        if pending == wanted and not same_archive(PORT, overlay):
            raise ValueError(f"The fork already contains a different archive for {tag}")
    else:
        if pr:
            raise ValueError(f"The head branch for {pr['url']} has disappeared")
        pending = None
        run("git", "checkout", "--detach", upstream_tip)

    title = f"[fluent-qt] {'Update to' if registered else 'Add version'} {tag[1:]}"
    if pending == wanted and pr and tag[1:] == pr["title"].split()[-1]:
        print(f"Already submitted: {pr['url']}")
        return

    if pending != wanted:
        if not dry_run:
            prepare_fork(upstream_tip)
        if pending is not None:
            run("git", "merge", "--no-edit", upstream_tip)
        if PORT.exists():
            shutil.rmtree(PORT)
        shutil.copytree(overlay, PORT)
        run("git", "add", "--", PORT)
        run("git", "commit", "-m", title)
        # Keep all published versions. Supersede only the earlier, unmerged proposal.
        if registered:
            run("git", "restore", "--source", upstream_tip, "--", VERSIONS)
        elif VERSIONS.exists():
            VERSIONS.unlink()
        tool = str(Path("vcpkg").resolve())
        root = f"--vcpkg-root={Path.cwd()}"
        run(tool, "x-add-version", "fluent-qt", root)
        run("git", "add", "--", BASELINE, VERSIONS)
        run("git", "commit", "-m", "Update version database")
        run(tool, "x-ci-verify-versions", root)
    template = run("git", "show", f"{upstream_tip}:.github/pull_request_template.md")
    checklist = pr_checklist(template, registered, pr["body"] if pr else "")
    if dry_run:
        print(f"Dry run for {tag}: {FORK}:{branch} -> {UPSTREAM}:master")
        return

    if pending != wanted:
        run("git", "-c", "credential.helper=", "-c", "credential.helper=!gh auth git-credential",
            "push", fork_url, f"HEAD:{ref}")
    release = f"https://github.com/calvinhxx/Fluent-Qt/releases/tag/{tag}"
    overlay_link = f"[published overlay]({release.replace('/tag/', '/download/')}/fluent-qt-{tag}-vcpkg.zip)"
    if tag == "v1.14.4":
        overlay_link += " with one packaging fix (`FLUENT_QT_INTERFACE_ZOOM_LIVE=OFF` to avoid a private Qt probe)"
    body = (f"Packages the Qt Widgets SDK from [Fluent-Qt {tag}]({release}).\n\n"
            f"Windows and Linux consumers built and ran in Debug and Release using the {overlay_link}. "
            "The workflow ran `vcpkg x-add-version fluent-qt` and `vcpkg x-ci-verify-versions`.\n")
    if os.getenv("GITHUB_RUN_ID"):
        body += f"\n[Release checks](https://github.com/calvinhxx/Fluent-Qt/actions/runs/{os.environ['GITHUB_RUN_ID']})\n"
    body += f"\n{checklist}\n"
    with tempfile.TemporaryDirectory() as directory:
        message = Path(directory) / "body.md"
        message.write_bytes(body.encode("utf-8"))
        endpoint = f"repos/{UPSTREAM}/pulls"
        if pr:
            request = ("--method", "PATCH", f"{endpoint}/{pr['number']}")
        else:
            request = ("--method", "POST", endpoint, "-f", "base=master", "-f", f"head=calvinhxx:{branch}")
        response = json.loads(run("gh", "api", *request, "-f", f"title={title}", "-F", f"body=@{message}"))
        if response["state"] != "open":
            raise RuntimeError(f"{response['html_url']} closed during submission. Rerun against the current registry.")
        print(response["html_url"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("overlay", type=Path)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    submit(args.tag, args.overlay.resolve(), args.dry_run)
