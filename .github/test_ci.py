import unittest
from unittest.mock import patch

import ci


class RoutingTest(unittest.TestCase):
    @patch("ci.subprocess.check_output")
    def test_pr_includes_code_before_a_docs_only_tip(self, git):
        git.side_effect = ["fork\n", b"src/main.cpp\0docs/05-git.qmd\0"]
        with patch.dict("os.environ", {"GITHUB_EVENT_NAME": "pull_request",
                                       "BASE": "base", "HEAD_SHA": "tip"}):
            self.assertEqual(ci.route(), "strict")
        self.assertEqual(git.call_args.args[0][-3:], ["fork", "tip", "--"])

    def test_first_main_push_builds_without_comparing_to_itself(self):
        with patch.dict("os.environ", {"GITHUB_EVENT_NAME": "push", "BASE": "0" * 40,
                                       "HEAD_SHA": "a" * 40}, clear=True):
            self.assertEqual(ci.route(), "build")

    def test_only_documentation_skips_compilation(self):
        self.assertTrue(ci.docs_only(["docs/a.md", "README.md"]))
        for paths in ([], ["docs/a.md", "src/main.cpp"], [".github/workflows/docs.yml"],
                      ["docs2/a.md"], ["external/vcpkg"], ["foo\nREADME.md"]):
            self.assertFalse(ci.docs_only(paths))

    def test_only_expected_skips_are_green(self):
        self.assertTrue(ci.passed("docs", "skipped", "skipped", "skipped"))
        self.assertTrue(ci.passed("build", "success", "success", "skipped"))
        self.assertTrue(ci.passed("strict", "success", "success", "success"))
        for result in ("skipped", "failure", "cancelled"):
            self.assertFalse(ci.passed("strict", result, "success", "success"))
            self.assertFalse(ci.passed("strict", "success", result, "success"))
            self.assertFalse(ci.passed("strict", "success", "success", result))
        self.assertFalse(ci.passed("", "skipped", "skipped", "skipped"))
