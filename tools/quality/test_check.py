"""Regression tests for the changed-line and function baseline rules."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


CHECK = Path(__file__).with_name("check.py").resolve()
LEGACY = (
    "#include <vector>\n" * 2
    + "int legacy(int x) {\n"
    + "".join(f"    if (x == {i}) return x;\n" for i in range(16))
    + "    return 0;\n}\n"
)


class ChangedCodeTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.source = self.root / "engine.cpp"
        self.source.write_text(LEGACY)
        self.git("init", "-q")
        self.git("config", "user.name", "Test")
        self.git("config", "user.email", "test@example.com")
        self.git("add", ".")
        self.git("commit", "-qm", "Baseline")
        self.git("branch", "base")

    def git(self, *args):
        subprocess.run(["git", *args], cwd=self.root, check=True)

    def check(self, expected_code, *options):
        result = subprocess.run(
            [sys.executable, str(CHECK), "--base", "base", *options],
            cwd=self.root,
            capture_output=True,
            text=True,
        )
        self.assertEqual(
            result.returncode, expected_code, result.stdout + result.stderr
        )
        return result.stdout

    def test_existing_violations_survive_an_edit_and_rename(self):
        self.git("mv", "engine.cpp", "renamed file.cpp")
        (self.root / "renamed file.cpp").write_text(
            LEGACY.replace("return 0;", "return 1;")
        )
        self.check(0, "--complexity")

    def test_committed_regression_only(self):
        self.source.write_text(
            LEGACY.replace("return 0;", "if (x < 0) return 1;\n    return 0;")
        )
        self.git("add", ".")
        self.git("commit", "-qm", "Add a branch")
        self.check(0)
        result = self.check(1, "--complexity")
        self.assertIn("cyclomatic_complexity 18", result)
        self.assertNotIn("build/include", result)

    def test_new_untracked_sources_and_vendor_exclusion(self):
        (self.root / "new.cpp").write_text(LEGACY)
        (self.root / "helper.py").write_text("import os\n")
        vendor = self.root / "src" / "3rd party"
        vendor.mkdir(parents=True)
        (vendor / "ignored.cpp").write_text(LEGACY)
        result = self.check(1)
        for finding in ("build/include", "F401"):
            self.assertIn(finding, result)
        self.assertNotIn("cyclomatic_complexity", result)
        result = self.check(1, "--complexity")
        for finding in ("build/include", "cyclomatic_complexity 17", "F401"):
            self.assertIn(finding, result)
        self.assertNotIn("ignored.cpp", result)

    def test_function_size_and_parameter_limits(self):
        (self.root / "size.cpp").write_text(
            "int sum(int a, int b, int c, int d, int e, int f, int g) {\n"
            + "    a += b;\n" * 80
            + "    return a;\n}\n"
        )
        self.check(0)
        result = self.check(1, "--complexity")
        self.assertIn("(limit 80)", result)
        self.assertIn("parameter_count 7", result)


if __name__ == "__main__":
    unittest.main()
