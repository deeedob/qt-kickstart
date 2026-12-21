import datetime
import json
import shutil
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

PROJECT = Path(__file__).resolve().parents[2]
import make_it_yours as setup


class TemplateSetupTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(dir=PROJECT / "tests")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.root_patch = patch.object(setup, "ROOT", self.root)
        self.root_patch.start()
        self.addCleanup(self.root_patch.stop)
        self.git_patch = patch.object(setup, "git", return_value=None)
        self.git_patch.start()
        self.addCleanup(self.git_patch.stop)

    def copy(self, relative):
        target = self.root / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(PROJECT / relative, target)
        return target

    def plan(self, **overrides):
        values = dict(name="River", display_name="River Studio", bundle_id="org.example.river",
                      description="A drawing app", holder='Example "Labs" \\ Research', prefix="App",
                      remove_demo=False, remove_guide=False, remove_script=False)
        values.update(overrides)
        return setup.Plan(**values)

    def test_remove_guide_removes_both_workflows(self):
        workflows = [self.copy(f".github/workflows/{name}.yml") for name in ("docs", "guide")]
        setup.remove_guide("River")
        for path in workflows:
            self.assertFalse(path.exists(), path)

    def test_branch_rules_require_only_available_checks(self):
        rules = setup.branch_rules(remove_guide=False)
        checks = rules["rules"][1]["parameters"]["required_status_checks"]
        self.assertEqual([check["context"] for check in checks], ["CI", "Git policy", "Guide"])
        self.assertEqual(rules["conditions"]["ref_name"]["include"], ["~DEFAULT_BRANCH"])
        self.assertEqual(rules["bypass_actors"], [])
        self.assertEqual(rules["rules"][0]["type"], "pull_request")
        self.assertEqual(rules["rules"][0]["parameters"]["allowed_merge_methods"], ["rebase"])
        self.assertIn("required_linear_history", [r["type"] for r in rules["rules"]])
        checks = setup.branch_rules(remove_guide=True)["rules"][1]["parameters"]["required_status_checks"]
        self.assertEqual([check["context"] for check in checks], ["CI", "Git policy"])

    @patch.object(setup, "confirm", return_value=True)
    @patch.object(setup, "github")
    def test_protect_only_confirmed_origin(self, api, confirm):
        setup.git.return_value = "git@github.com:example/River.git\n"
        api.side_effect = [{"permissions": {"admin": True}}, [], {}, {}, {}]
        self.assertTrue(setup.protect_default_branch(True))
        self.assertIn("example/River", confirm.call_args.args[0])
        api.assert_any_call("repos/example/River/rulesets", "POST", setup.branch_rules(True))

    def test_protection_does_not_replace_existing_rules(self):
        setup.git.return_value = "https://github.com/example/River"
        with patch.object(setup, "github", side_effect=[
                {"permissions": {"admin": True}}, [{"name": "Default branch checks", "id": 8}],
                setup.branch_rules(False)]) as api, patch("builtins.print"):
            self.assertFalse(setup.protect_default_branch(True))
            self.assertEqual(api.call_count, 3)

    def test_no_write_without_approval_or_admin(self):
        setup.git.return_value = "https://github.com/example/River.git"
        with patch.object(setup, "github", side_effect=[
                {"permissions": {"admin": False}}, {"permissions": {"admin": True}}, []]) as api, \
                patch.object(setup, "confirm", return_value=False), patch("builtins.print"):
            self.assertFalse(setup.protect_default_branch(False))
            self.assertTrue(setup.protect_default_branch(False))
            self.assertTrue(all(len(call.args) == 1 for call in api.call_args_list))

    def test_identity_preserves_third_party_attribution(self):
        for path in ("CMakeLists.txt", "LICENSE", "REUSE.toml"):
            self.copy(path)
        original = (self.root / "REUSE.toml").read_text().splitlines()
        plan = self.plan()
        setup.set_identity(plan)
        updated = (self.root / "REUSE.toml").read_text().splitlines()
        self.assertEqual(json.loads(updated[10].split(" = ", 1)[1]),
                         f"{datetime.date.today().year} {plan.holder}")
        self.assertEqual(updated[11:], original[11:])
        self.assertIn(plan.holder, (self.root / "LICENSE").read_text())

    def test_invalid_display_name_is_rejected(self):
        answers = iter(['River', 'River "Studio"', 'River Studio', 'org.example.river',
                        'A drawing app', 'Example Person', 'App', 'n', 'n', 'n'])
        with patch("builtins.input", side_effect=lambda _: next(answers)):
            with patch("builtins.print"):
                plan = setup.collect_plan()
        self.assertEqual(plan.display_name, "River Studio")

    def test_prefix_includes_showcase(self):
        showcase = self.copy("tests/manual/Showcase/showcase.cpp")
        self.copy("AGENTS.md")
        setup.rename_prefix("Nova")
        text = showcase.read_text()
        self.assertIn('engine.loadFromModule("Nova", "Main")', text)
        self.assertIn("Nova::Notify::NotificationManager", text)
        self.assertNotIn("App::", text)

    def test_prefix_preserves_namespace_case_and_generated_include_path(self):
        source = self.root / "src/main.cpp"
        source.parent.mkdir(parents=True)
        source.write_text('#include <App/Gen/BuildInfo.hpp>\n'
                          'namespace App { App::Gen::BuildInfo info; }\n')
        cmake = self.root / "cmake/BuildInfo.cmake"
        cmake.parent.mkdir()
        cmake.write_text('set(header "${generated_dir}/App/Gen/BuildInfo.hpp")\n')
        setup.rename_prefix("Nova")
        self.assertIn('#include <Nova/Gen/BuildInfo.hpp>', source.read_text())
        self.assertIn('namespace Nova { Nova::Gen::BuildInfo info; }', source.read_text())
        self.assertIn('${generated_dir}/Nova/Gen/BuildInfo.hpp', cmake.read_text())

    def test_prefix_renames_resource_paths_and_inline_imports(self):
        source = self.root / "tests/tst_Example.cpp"
        source.parent.mkdir(parents=True)
        source.write_text('u":/qt/qml/App/Controls/fonts/InterVariable.ttf"_s;\n'
                          'R"(import App\nimport App.Controls\n)";\n')
        setup.rename_prefix("Nova")
        text = source.read_text()
        self.assertIn(":/qt/qml/Nova/Controls/fonts/InterVariable.ttf", text)
        self.assertIn("import Nova\nimport Nova.Controls\n", text)

    def test_demo_removal_removes_canvas_links_and_test(self):
        cmake = self.copy("src/CMakeLists.txt")
        self.copy("vcpkg.json")
        self.copy("tests/manual/Showcase/showcase.cpp")
        setup.remove_demo()
        self.assertNotIn("app_canvas", cmake.read_text())
        self.assertNotIn("app_sketchbook", cmake.read_text())
        self.assertFalse((self.root / "tests/Canvas").exists())
        self.assertFalse((self.root / "tests/manual/Showcase").exists())

    def test_demo_removal_removes_demo_parts_of_root_tests(self):
        runtime = self.copy("tests/tst_ApplicationRuntime.cpp")
        recovery = self.copy("tests/tst_CloseRecovery.cpp")
        cmake = self.copy("tests/CMakeLists.txt")
        self.copy("vcpkg.json")
        setup.remove_demo()
        self.assertNotIn("Sketchbook", runtime.read_text())
        self.assertNotIn("Canvas", runtime.read_text())
        self.assertIn("loadsTheRootWindow", runtime.read_text())
        self.assertFalse(recovery.exists())
        self.assertNotIn("tst_CloseRecovery", cmake.read_text())
        self.assertIn("tst_ApplicationRuntime", cmake.read_text())

    def test_demo_removal_strips_sketchbook_error_state(self):
        main = self.copy("src/Main.qml")
        self.copy("vcpkg.json")
        setup.remove_demo()
        text = main.read_text()
        self.assertNotIn("SketchbookViewModel", text)
        self.assertNotIn("hasFailedChanges", text)
        self.assertNotIn("storageLog", text)
        self.assertIn('required property NotificationManager notifications', text)
        self.assertIn('NotificationHost {', text)

    def test_demo_removal_keeps_notification_injection_and_dependencies(self):
        main = self.copy("src/Main.qml")
        runtime = self.copy("src/ApplicationRuntime.cpp")
        cmake = self.copy("src/CMakeLists.txt")
        self.copy("vcpkg.json")
        setup.remove_demo()
        self.assertIn('required property NotificationManager notifications', main.read_text())
        self.assertIn('"notifications"_L1', runtime.read_text())
        self.assertNotIn('"sketchbook"_L1', runtime.read_text())
        self.assertIn("app_notifyplugin", cmake.read_text())
        self.assertNotIn("SketchbookViewModel", main.read_text())

    def test_customization_removes_template_about_links(self):
        for path in ("CMakeLists.txt", "LICENSE", "REUSE.toml"):
            self.copy(path)
        about = self.copy("src/AboutDialog.qml")
        setup.apply(self.plan())
        self.assertNotIn("github.com/deeedob/qt-kickstart", about.read_text())
        self.assertNotIn("deeedob.github.io/qt-kickstart", about.read_text())

    def test_customization_removes_template_tests_and_cmake_registration(self):
        for path in ("CMakeLists.txt", "LICENSE", "REUSE.toml", "src/AboutDialog.qml"):
            self.copy(path)
        test = self.copy("tools/make-it-yours/test_make_it_yours.py")
        cmake = self.copy("tools/make-it-yours/CMakeLists.txt")
        script = self.copy("tools/make-it-yours/make_it_yours.py")
        setup.apply(self.plan())
        self.assertFalse(test.exists())
        self.assertFalse(cmake.exists())
        self.assertTrue(script.exists())
        self.assertNotIn("add_subdirectory(tools/make-it-yours)",
                         (self.root / "CMakeLists.txt").read_text())

    def test_customization_removes_script_and_test_registration(self):
        for path in ("CMakeLists.txt", "LICENSE", "REUSE.toml", "src/AboutDialog.qml"):
            self.copy(path)
        test = self.copy("tools/make-it-yours/test_make_it_yours.py")
        script = self.copy("tools/make-it-yours/make_it_yours.py")
        cmake = self.copy("tools/make-it-yours/CMakeLists.txt")
        setup.apply(self.plan(remove_script=True))
        self.assertFalse(test.exists())
        self.assertFalse(script.exists())
        self.assertFalse(cmake.exists())
        self.assertFalse(cmake.parent.exists())
        self.assertNotIn("add_subdirectory(tools/make-it-yours)",
                         (self.root / "CMakeLists.txt").read_text())


if __name__ == "__main__":
    unittest.main()
