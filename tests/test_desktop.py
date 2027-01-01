"""Download-style KDE entry points, with no GUI, real downloads or live profiles."""
import base64
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from tools import desktop, package, standalone


class DesktopInstaller(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.file = self.home / "Téléchargements & test (2) # 50%.run"
        self.file.write_bytes(b"import sys\nprint('manager', sys.flags.isolated, len(sys.argv))\n")
        self.launcher = package.desktop_installer(self.file)
        self.launcher.chmod(0o644)
        self.file.unlink()
        self.env = dict(HOME=str(self.home), TMPDIR=str(self.home), PATH="", LANG="C.UTF-8")
        self.contents = self.launcher.read_text(encoding="utf-8")

    def launch(self, path):
        entry, = [line for line in self.launcher.read_text(encoding="utf-8").splitlines() if line.startswith("Exec=")]
        prefix, suffix = 'Exec=python3 -I -c "', '" %k'
        self.assertTrue(entry.startswith(prefix) and entry.endswith(suffix))
        command = entry[len(prefix):-len(suffix)].replace(r"\n", "\n")
        return subprocess.run([sys.executable, "-I", "-c", command, path],
                              env=self.env, cwd=self.home, text=True, capture_output=True, timeout=10)

    @unittest.skipIf(os.geteuid() == 0, "the launcher rejects root")
    def test_self_contained_launch(self):
        self.assertNotIn(str(self.home), self.contents)
        self.assertNotIn("BUNDLE_SHA256", self.contents)
        self.assertNotIn("http:", self.contents)
        self.assertNotIn("https:", self.contents)
        if shutil.which("desktop-file-validate"):
            subprocess.run(["desktop-file-validate", self.launcher], check=True)
        for location in (str(self.launcher), self.launcher.as_uri()):
            result = self.launch(location)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.strip(), "manager 1 1")
            self.assertEqual(list(self.home.iterdir()), [self.launcher])

    def test_refuse_damaged_or_ambiguous_payload(self):
        key = "\n# DD-Bundle:"
        header, data = self.contents.rsplit(key, 1)
        for payload in ("", key + "!", key + base64.b64encode(b"print('bad')").decode(),
                        key + data + key + data):
            self.launcher.write_text(header + payload, encoding="utf-8")
            result = self.launch(str(self.launcher))
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, "")

    def test_only_current_gallery_is_packaged(self):
        for name in ("docs/2.12.1/onyx-fr.png", "docs/2.12.1/graphite-en.png", "docs/guide.md",
                     "resources/module/layout.so", "tests/profile.py"):
            self.assertTrue(package.include_in_kit(name, "2.12.1"), name)
        for name in ("docs/2.12.0/onyx-fr.png", "docs/graphite.png", "docs/2.12.1/other.png", "docs/2.12.1/folder-en.png"):
            self.assertFalse(package.include_in_kit(name, "2.12.1"), name)

    @unittest.skipIf(os.geteuid() == 0, "the launcher rejects root")
    def test_large_bundle_uses_short_comments(self):
        self.file.write_bytes(b"print('offline')\n#" + b"payload" * 150000)
        desktop = package.desktop_installer(self.file)
        self.file.unlink()
        lines = desktop.read_bytes().splitlines(keepends=True)
        self.assertLessEqual(max(map(len, lines)), 4096)
        self.assertGreater(sum(line.startswith(b"# DD-Bundle:") for line in lines), 300)
        self.assertFalse(any(line.startswith(b"X-DolphinDesign-Bundle=") for line in lines))
        self.assertEqual(self.launch(str(desktop)).stdout.strip(), "offline")
        for changed in (lines[:-1], lines + lines[-1:], lines[:-1] + [b"# DD-Bundle:!\n"]):
            desktop.write_bytes(b"".join(changed))
            result = self.launch(str(desktop))
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, "")

    def test_local_files_only(self):
        for location in ("file://other" + self.launcher.as_uri()[7:], "https://example.invalid", self.launcher.name):
            self.assertNotEqual(self.launch(location).returncode, 0)
        with patch.object(desktop.os, "geteuid", return_value=0):
            with self.assertRaisesRegex(ValueError, "sudo"):
                desktop.main()

    @unittest.skipIf(os.geteuid() == 0, "the launcher rejects root")
    def test_missing_openssl_and_french_notification(self):
        with patch.object(sys, "argv", ["installer.run"]), patch.dict(os.environ, {"DOLPHIN_DESIGN_LANGUAGE": "fr"}), \
                patch.object(shutil, "which", side_effect=lambda name: name == "notify-send"), \
                patch.object(subprocess, "run") as notify:
            with self.assertRaisesRegex(RuntimeError, "OpenSSL 3 ou supérieur"):
                standalone.main()
            standalone.report("Test")
            notify.assert_called_once_with(["notify-send", "Dolphin Design", "Test"])
