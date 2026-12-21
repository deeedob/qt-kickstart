import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import ci
import release


class RoutingTest(unittest.TestCase):
    @patch("ci.subprocess.check_output")
    def test_pr_includes_code_before_a_docs_only_tip(self, git):
        git.side_effect = ["fork\n", b"src/main.cpp\0docs/05-git.qmd\0"]
        with patch.dict("os.environ", {"GITHUB_EVENT_NAME": "pull_request",
                                       "BASE": "base", "HEAD_SHA": "tip"}):
            self.assertEqual(ci.route(), "strict")
        self.assertEqual(git.call_args.args[0][-3:], ["fork", "tip", "--"])

    def test_manual_run_requires_every_build(self):
        with patch.dict("os.environ", {"GITHUB_EVENT_NAME": "workflow_dispatch"}, clear=True):
            self.assertEqual(ci.route(), "strict")

    def test_only_documentation_skips_compilation(self):
        self.assertTrue(ci.docs_only(["docs/a.md", "README.md"]))
        for paths in ([], ["docs/a.md", "src/main.cpp"], [".github/workflows/docs.yml"],
                      ["docs2/a.md"], ["external/vcpkg"], ["foo\nREADME.md"]):
            self.assertFalse(ci.docs_only(paths))

    def test_only_expected_skips_are_green(self):
        self.assertTrue(ci.passed("docs", "skipped", "skipped", "skipped"))
        self.assertFalse(ci.passed("build", "success", "success", "skipped"))
        self.assertTrue(ci.passed("strict", "success", "success", "success"))
        for result in ("skipped", "failure", "cancelled"):
            self.assertFalse(ci.passed("strict", result, "success", "success"))
            self.assertFalse(ci.passed("strict", "success", result, "success"))
            self.assertFalse(ci.passed("strict", "success", "success", result))
        self.assertFalse(ci.passed("", "skipped", "skipped", "skipped"))


class ReviewTest(unittest.TestCase):
    @patch("release.gh")
    def test_release_requires_matching_reviewed_tree_and_checks(self, gh):
        pr = '[{"merged_at":"today","merge_commit_sha":"tip","base":{"ref":"main"},"head":{"sha":"head"}}]'
        checks = '{"check_runs":[{"name":"CI","app":{"id":15368},"conclusion":"success"}]}'
        for pulls, tree, results in (("[]", "tree", checks), (pr, "other", checks),
                                     (pr, "tree", checks.replace("success", "failure")),
                                     (pr, "tree", checks.replace("15368", "1"))):
            gh.side_effect = [pulls, tree, results]
            with self.assertRaises(ValueError):
                release.check_review("tip", "main", "tree", {"CI"})
        gh.side_effect = [pr, "tree", checks]
        release.check_review("tip", "main", "tree", {"CI"})


class BundleTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.packages = Path(work.name) / "packages"
        self.dist = Path(work.name) / "dist"
        self.packages.mkdir()
        self.sha = "1234567" + "0" * 33
        self.apk = self.packages / "android-build-release-signed.apk"
        for name in ("App-1.0.0-1234567-Darwin-arm64.dmg", "App-1.0.0-1234567-Windows-AMD64.zip",
                     "App-1.0.0-1234567-Linux-x86_64.AppImage", "android-build-release.aab", self.apk.name):
            (self.packages / name).write_bytes(b"package")

    def bundle(self):
        release.bundle(self.packages, self.dist, "App", "1.0.0", self.sha, "123")

    def test_exact_commit_and_content(self):
        self.bundle()
        release.verify(self.dist, "App", "1.0.0", self.sha, "123")
        for args in (("2.0.0", self.sha, "123"), ("1.0.0", "a" * 40, "123"), ("1.0.0", self.sha, "456")):
            with self.subTest(args=args), self.assertRaises(ValueError):
                release.verify(self.dist, "App", *args)
        (self.dist / "App-1.0.0-Android-arm64.apk").write_bytes(b"bad")
        with self.assertRaises(ValueError):
            release.verify(self.dist, "App", "1.0.0", self.sha, "123")

    def test_unexpected_and_duplicate_files(self):
        extra = self.packages / "other"
        extra.mkdir()
        for name in ("extra", self.apk.name):
            file = extra / name
            file.write_bytes(b"package")
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.bundle()
            file.unlink()

    def test_incomplete_or_unsigned(self):
        self.apk.unlink()
        with self.assertRaises(ValueError):
            self.bundle()
        (self.packages / "android-build-release-unsigned.apk").write_bytes(b"package")
        with self.assertRaises(ValueError):
            self.bundle()
