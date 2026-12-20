"""Exercise the release write protocol without contacting GitHub."""

import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

if __package__:
    from . import publish_github as release
else:
    import publish_github as release


def digest(data):
    return "sha256:" + hashlib.sha256(data).hexdigest()


class FakeGitHub:
    tag = "v1.2.3"
    title = "Fluent-Qt v1.2.3"
    notes = "Notes"

    def __init__(self, draft=None, prerelease=False):
        self.release = None
        if draft is not None:
            self.create(prerelease)
            self.release["draft"] = draft
        self.data = {}
        self.writes = []

    def lookup(self):
        return self.release.copy() if self.release else None

    def create(self, prerelease):
        self.release = {"id": 1, "tag_name": self.tag, "draft": True, "prerelease": prerelease,
                        "name": self.title, "body": self.notes}

    def assets(self, release_id):
        assert release_id == self.release["id"]
        return [{"id": i, "name": name, "state": "uploaded", "digest": digest(data)}
                for i, (name, data) in enumerate(self.data.items())]

    def check_state(self, release_id, draft, prerelease):
        if (release_id, draft, prerelease) != (
                self.release["id"], self.release["draft"], self.release["prerelease"]):
            raise ValueError("Release identity or publication state changed")
        return self.release.copy()

    def upload(self, paths, *, replace):
        assert not replace or self.release["draft"]
        self.writes.append(("upload", [p.name for p in paths], replace))
        for p in paths:
            assert replace == (p.name in self.data)
            self.data[p.name] = p.read_bytes()

    def edit(self, draft, prerelease):
        self.writes.append(("edit", draft, prerelease))
        self.release.update(draft=draft, prerelease=prerelease)


class PublishTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        folder = Path(temporary.name)
        self.notes = folder / "notes.md"
        self.notes.write_text("Notes", encoding="utf-8")
        self.files = {"library.deb": b"lib", "gallery.deb": b"demo"}
        self.files[release.CHECKSUMS] = "".join(
            f"{hashlib.sha256(data).hexdigest()}  {name}\n"
            for name, data in sorted(self.files.items())).encode()
        self.paths = []
        for name, data in self.files.items():
            path = folder / name
            path.write_bytes(data)
            self.paths.append(path)

    def publish(self, remote, draft=False, prerelease=False):
        release.publish(remote, self.paths, draft=draft, prerelease=prerelease)

    @patch.object(release.time, "sleep")
    def test_delayed_visibility_only_retries_the_read(self, sleep):
        remote = FakeGitHub()
        lookup = remote.lookup
        with patch.object(remote, "create", wraps=remote.create) as create, \
             patch.object(remote, "lookup", side_effect=lambda: lookup() if sleep.call_count >= 2 else None):
            self.publish(remote)
        create.assert_called_once_with(False)
        self.assertEqual([call.args[0] for call in sleep.call_args_list], [1, 2])
        self.assertEqual(remote.data, self.files)
        self.assertFalse(remote.release["draft"])

    @patch.object(release.time, "sleep")
    def test_invisible_draft_stops_before_upload_and_can_resume(self, sleep):
        remote = FakeGitHub()
        with patch.object(remote, "create", wraps=remote.create) as create, \
             patch.object(remote, "lookup", return_value=None):
            with self.assertRaisesRegex(ValueError, "could not be confirmed"):
                self.publish(remote)
        create.assert_called_once_with(False)
        self.assertEqual(sleep.call_count, len(release.DRAFT_LOOKUP_DELAYS))
        self.assertEqual(remote.writes, [])
        with patch.object(remote, "create", side_effect=AssertionError("duplicate draft")):
            self.publish(remote)

    @patch.object(release.time, "sleep")
    def test_unexpected_draft_state_and_api_errors_are_not_retried(self, sleep):
        for result in ({"draft": False}, {"draft": True, "prerelease": True},
                       {"draft": True, "prerelease": False, "tag_name": "v9.0.0"},
                       subprocess.CalledProcessError(1, "gh")):
            remote = FakeGitHub()
            with self.subTest(result=result), patch.object(remote, "lookup", side_effect=[None, result]):
                with self.assertRaises((ValueError, subprocess.CalledProcessError)):
                    self.publish(remote)
                self.assertEqual(remote.writes, [])
                sleep.assert_not_called()

    def test_stages_packages_then_checksum_before_publishing(self):
        remote = FakeGitHub()
        self.publish(remote)
        self.assertEqual(remote.data, self.files)
        self.assertEqual(remote.writes, [
            ("upload", ["gallery.deb", "library.deb"], False),
            ("upload", [release.CHECKSUMS], False),
            ("edit", False, False)])

    def test_draft_and_prerelease_flags_remain_explicit(self):
        remote = FakeGitHub()
        self.publish(remote, draft=True, prerelease=True)
        self.assertTrue(remote.release["draft"])
        self.assertTrue(remote.release["prerelease"])
        self.publish(remote, prerelease=True)
        self.assertEqual(remote.writes[-1], ("edit", False, True))

    def test_replacing_staged_bytes_is_permitted_only_on_drafts(self):
        remote = FakeGitHub(True)
        remote.data = {"gallery.deb": b"old", release.CHECKSUMS: b"old"}
        self.publish(remote)
        self.assertEqual(remote.data, self.files)
        self.assertEqual(remote.writes[:3], [
            ("upload", ["library.deb"], False), ("upload", ["gallery.deb"], True),
            ("upload", [release.CHECKSUMS], True)])

    def test_idempotent_public_retry_uploads_nothing(self):
        remote = FakeGitHub(False)
        remote.data = self.files.copy()
        self.publish(remote)
        self.assertEqual(remote.writes, [])

    def test_partial_public_retry_fills_missing_assets_only(self):
        remote = FakeGitHub(False)
        remote.data = self.files.copy()
        del remote.data["gallery.deb"]
        self.publish(remote)
        self.assertEqual(remote.data, self.files)
        self.assertEqual(remote.writes, [("upload", ["gallery.deb"], False)])

    def test_public_conflict_blocks_all_writes_even_if_packages_missing(self):
        for name in ("library.deb", release.CHECKSUMS):
            remote = FakeGitHub(False)
            remote.data = {name: b"wrong"}
            with self.assertRaisesRegex(ValueError, "Conflicting public"):
                self.publish(remote)
            self.assertEqual(remote.writes, [])

    def test_extra_and_duplicate_assets_block_even_on_drafts(self):
        for draft in (True, False):
            remote = FakeGitHub(draft)
            remote.data = {"diagnostics.zip": b"not a public artifact"}
            with self.assertRaisesRegex(ValueError, "Unexpected"):
                self.publish(remote)
            remote.data = self.files.copy()
            with patch.object(remote, "assets", return_value=remote.assets(1) * 2):
                with self.assertRaisesRegex(ValueError, "duplicate"):
                    self.publish(remote)
            self.assertEqual(remote.writes, [])

    def test_public_release_cannot_be_demoted_or_reclassified(self):
        for draft, pre in ((True, False), (False, True)):
            remote = FakeGitHub(False)
            with self.assertRaisesRegex(ValueError, "publication state"):
                self.publish(remote, draft, pre)
            self.assertEqual(remote.writes, [])

    def test_network_failure_leaves_draft_resumable(self):
        remote = FakeGitHub()
        upload = remote.upload

        def interrupted(paths, *, replace):
            upload(paths[:1], replace=replace)
            raise subprocess.CalledProcessError(1, "gh")

        with patch.object(remote, "upload", side_effect=interrupted):
            with self.assertRaises(subprocess.CalledProcessError):
                self.publish(remote)
        self.assertTrue(remote.release["draft"])
        self.assertNotIn(release.CHECKSUMS, remote.data)
        self.publish(remote)
        self.assertEqual(remote.writes[1], ("upload", ["library.deb"], False))
        self.assertEqual(remote.data, self.files)

    def test_corrupt_upload_never_publishes(self):
        for target in ("gallery.deb", release.CHECKSUMS):
            remote = FakeGitHub()
            upload = remote.upload

            def corrupt(paths, *, replace):
                upload(paths, replace=replace)
                if target in remote.data:
                    remote.data[target] = b"corrupted"

            with patch.object(remote, "upload", side_effect=corrupt):
                with self.assertRaisesRegex(ValueError, "verification failed"):
                    self.publish(remote)
            self.assertTrue(remote.release["draft"])
            if target != release.CHECKSUMS:
                self.assertNotIn(release.CHECKSUMS, remote.data)

    def test_no_digest_requires_bytes_and_incomplete_assets_are_not_verified(self):
        remote = FakeGitHub(False)
        remote.data = self.files.copy()
        assets = remote.assets(1)
        first = assets[0]
        old_digest = first.pop("digest")
        with patch.object(remote, "assets", return_value=assets):
            with patch.object(remote, "download_digest", create=True, return_value=old_digest[7:]) as read:
                self.publish(remote)
                read.assert_called_once_with(first["id"])
            first["state"] = "starter"
            with self.assertRaisesRegex(ValueError, "Conflicting public"):
                self.publish(remote)

    def test_local_manifest_must_match_before_any_remote_writes(self):
        remote = FakeGitHub()
        self.paths[0].write_bytes(b"unexpected")
        with self.assertRaisesRegex(ValueError, "SHA256SUMS"):
            self.publish(remote)
        self.assertIsNone(remote.release)

    def test_release_lookup_reads_all_pages_and_fails_closed(self):
        gh = release.GitHub("org/repo", "v1.2.3", self.notes)
        old = {"tag_name": "v1.2.2"}
        wanted = {"tag_name": "v1.2.3"}
        with patch.object(subprocess, "check_output") as run:
            run.return_value = json.dumps([[old], [wanted]])
            self.assertEqual(gh.lookup(), wanted)
            self.assertIn("--paginate", run.call_args.args[0])
            run.return_value = json.dumps([[wanted], [wanted]])
            with self.assertRaisesRegex(ValueError, "Multiple releases"):
                gh.lookup()
            run.side_effect = subprocess.CalledProcessError(1, "gh")
            with self.assertRaises(subprocess.CalledProcessError):
                gh.lookup()

    def test_external_promotion_blocks_draft_replacement(self):
        remote = FakeGitHub(True)
        remote.data = {"gallery.deb": b"previous"}
        listing = remote.assets

        def concurrent_promotion(release_id):
            remote.release["draft"] = False
            return listing(release_id)

        with patch.object(remote, "assets", side_effect=concurrent_promotion):
            with self.assertRaisesRegex(ValueError, "publication state changed"):
                self.publish(remote)
        self.assertEqual(remote.writes, [])

    def test_unconfirmed_publication_is_not_success(self):
        remote = FakeGitHub(True)
        remote.data = self.files.copy()
        with patch.object(remote, "edit"):
            with self.assertRaisesRegex(ValueError, "publication state changed"):
                self.publish(remote)

    def test_note_correction_does_not_reupload_assets(self):
        remote = FakeGitHub(False)
        remote.data = self.files.copy()
        remote.release["body"] = "Old notes"
        self.publish(remote)
        self.assertEqual(remote.writes, [("edit", False, False)])

    def test_reader_rejects_substituted_release(self):
        gh = release.GitHub("org/repo", "v1.2.3", self.notes)
        state = {"id": 1, "tag_name": "v1.2.4", "draft": True, "prerelease": False}
        with patch.object(subprocess, "check_output", return_value=json.dumps(state)):
            with self.assertRaisesRegex(ValueError, "identity"):
                gh.check_state(1, True, False)

    def test_cli_uses_verified_tag_and_starts_as_draft(self):
        gh = release.GitHub("org/repo", "v1.2.3", self.notes)
        with patch.object(subprocess, "run") as run:
            gh.create(False)
            args = run.call_args.args[0]
            self.assertIn("--draft", args)
            self.assertIn("--verify-tag", args)
            gh.upload(self.paths, replace=False)
            self.assertNotIn("--clobber", run.call_args.args[0])
            gh.edit(False, False)
            self.assertIn("--draft=false", run.call_args.args[0])


if __name__ == "__main__":
    unittest.main()
