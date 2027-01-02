import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import submit_vcpkg_port as submitter
from backport_vcpkg_port import backport


class VcpkgSubmissionTest(unittest.TestCase):
    def test_widgets_backport_rejects_an_unrecognized_port_and_leaves_other_tags_alone(self):
        with tempfile.TemporaryDirectory() as directory:
            port = Path(directory)
            recipe = port / "portfile.cmake"
            original = b"unexpected recipe\n        -DFLUENT_QT_DEBUG_RELEASE_RUNTIME=OFF\n"
            recipe.write_bytes(original)
            for tag in ("v1.14.3", "v1.14.5"):
                backport(tag, port)
                self.assertEqual(recipe.read_bytes(), original)
            with self.assertRaisesRegex(ValueError, "Unexpected v1.14.4"):
                backport("v1.14.4", port)
            self.assertEqual(recipe.read_bytes(), original)

    def prepare(self, *, current, changed="", verified=None, push=True, fail=None, parent=submitter.UPSTREAM):
        upstream = "a" * 40
        calls = []
        tips = iter([current, verified or upstream])

        def command(*args):
            self.assertNotIn("--force", args)
            calls.append(args)
            if args[:2] == fail:
                raise subprocess.CalledProcessError(1, args)
            if args == ("gh", "api", f"repos/{submitter.FORK}"):
                return json.dumps({"default_branch": "master", "parent": {"full_name": parent},
                                   "permissions": {"push": push}})
            if args[:2] == ("gh", "api") and args[2].endswith("/git/ref/heads/master"):
                return next(tips)
            if args[:2] == ("git", "merge-base"):
                self.assertEqual(args[2:], ("--is-ancestor", current, upstream))
            elif args[:2] == ("git", "diff"):
                self.assertEqual(args[2:], ("--name-only", current, upstream, "--", ".github/workflows"))
                return changed
            else:
                self.assertEqual(args, ("gh", "repo", "sync", submitter.FORK, "--source",
                                        submitter.UPSTREAM, "--branch", "master"))
            return ""

        with patch.object(submitter, "run", side_effect=command):
            submitter.prepare_fork(upstream)
        return calls

    def test_sync_only_when_workflow_files_changed(self):
        for current, changed, expected in (("a" * 40, "", 0), ("b" * 40, "", 0),
                                           ("b" * 40, ".github/workflows/codeql.yml", 1)):
            with self.subTest(current=current, changed=changed):
                calls = self.prepare(current=current, changed=changed)
                self.assertEqual(sum(call[:3] == ("gh", "repo", "sync") for call in calls), expected)

    def test_fork_sync_fails_closed_without_overwriting_a_branch(self):
        for settings, reason in (({"push": False}, "write access"), ({"parent": "other/repo"}, "fork of"),
                                 ({"fail": ("git", "merge-base")}, "outside this upstream history"),
                                 ({"fail": ("gh", "repo")}, "Sync fork"),
                                 ({"verified": "c" * 40}, "differ after sync")):
            with self.subTest(settings=settings), self.assertRaisesRegex(ValueError, reason):
                self.prepare(current="b" * 40, changed=".github/workflows/codeql.yml", **settings)
        with self.assertRaisesRegex(ValueError, "Cannot verify"):
            self.prepare(current="")

    def test_reads_utf8_command_output(self):
        text = "更新 ✓"
        command = f"import sys; sys.stdout.buffer.write({text.encode('utf-8')!r})"
        self.assertEqual(submitter.run(sys.executable, "-c", command), text)

    def test_external_reader_can_open_the_complete_pr_body(self):
        bodies = []

        def registry_command(*args):
            if args[:2] == ("git", "show"):
                return "<!-- NEW PORT CHECKLIST\n- [ ] 验证 REPLACE_WITH_PORT_NAME\nEND OF NEW PORT CHECKLIST -->"
            if args[:4] == ("gh", "api", "--method", "POST"):
                self.assertEqual(args[4], "repos/microsoft/vcpkg/pulls")
                self.assertIn("base=master", args)
                self.assertIn("head=calvinhxx:release/fluent-qt-v1.12.3", args)
                body_file = args[args.index("-F") + 1].removeprefix("body=@")
                reader = "import pathlib, sys; sys.stdout.buffer.write(pathlib.Path(sys.argv[1]).read_bytes())"
                bodies.append(subprocess.check_output([sys.executable, "-c", reader, body_file]).decode("utf-8"))
                return '{"state":"open","html_url":"https://example.org/pr/123"}'
            return ""

        with tempfile.TemporaryDirectory() as directory:
            previous = Path.cwd()
            try:
                os.chdir(directory)
                Path(".vcpkg-root").touch()
                submitter.BASELINE.parent.mkdir()
                submitter.BASELINE.write_text("{}", encoding="utf-8")
                overlay = Path("overlay")
                overlay.mkdir()
                (overlay / "vcpkg.json").write_text('{"version-semver": "1.12.3"}', encoding="utf-8")
                with patch.object(submitter, "run", side_effect=registry_command), \
                     patch.object(submitter, "prepare_fork") as prepare:
                    submitter.submit("v1.12.3", overlay, dry_run=True)
                    prepare.assert_not_called()
                    submitter.PORT.rename("dry-run-port")
                    submitter.submit("v1.12.3", overlay, dry_run=False)
                    prepare.assert_called_once()
            finally:
                os.chdir(previous)
        self.assertEqual(len(bodies), 1)
        self.assertIn("### New port checklist\n\n- [ ] 验证 fluent-qt", bodies[0])

    def test_update_after_a_successful_push_only_needs_the_pull_request_rest_endpoint(self):
        pr = {"number": 123, "branch": "existing", "url": "https://example.org/pr/123",
              "title": "Add version 1.12.3", "body": "### New port checklist\n\n- [x] 验证 fluent-qt"}
        calls = []

        def registry_command(*args):
            self.assertNotIn("push", args)
            if args[:2] == ("git", "ls-remote"):
                return "existing head"
            if args[:2] == ("git", "show"):
                return "<!-- NEW PORT CHECKLIST\n- [ ] 验证 REPLACE_WITH_PORT_NAME\nEND OF NEW PORT CHECKLIST -->"
            if args[0] == "gh":
                self.assertEqual(args[:5], ("gh", "api", "--method", "PATCH", "repos/microsoft/vcpkg/pulls/123"))
                self.assertIn("title=[fluent-qt] Add version 1.12.4", args)
                message = args[args.index("-F") + 1]
                self.assertTrue(message.startswith("body=@"))
                calls.append(Path(message[6:]).read_text(encoding="utf-8"))
                return '{"state":"open","html_url":"https://example.org/pr/123"}'
            return ""

        with tempfile.TemporaryDirectory() as directory:
            previous = Path.cwd()
            try:
                os.chdir(directory)
                Path(".vcpkg-root").touch()
                submitter.BASELINE.parent.mkdir()
                submitter.BASELINE.write_text("{}")
                with patch.object(submitter, "open_prs", return_value=[pr]), \
                     patch.object(submitter, "version", return_value=(1, 12, 4)), \
                     patch.object(submitter, "same_archive", return_value=True), \
                     patch.object(submitter, "run", side_effect=registry_command):
                    submitter.submit("v1.12.4", Path("overlay"), dry_run=False)
            finally:
                os.chdir(previous)
        self.assertEqual(len(calls), 1)
        self.assertIn(pr["body"], calls[0])


if __name__ == "__main__":
    unittest.main()
