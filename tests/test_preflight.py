"""Simulated Linux sessions. No calls to the user's desktop."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import installer
from resources import preflight as checks
from resources.module import runtime


class Platforms(unittest.TestCase):
    def setUp(self):
        self.temp = self.enterContext(tempfile.TemporaryDirectory())
        self.root = Path(self.temp)
        self.env = dict(XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6",
                        KDE_FULL_SESSION="true", XDG_SESSION_TYPE="wayland")
        self.enterContext(patch.dict(os.environ, self.env, clear=True))

    def test_plasma_desktop_variants(self):
        for desktop in ["KDE", "KDE:Plasma", "plasma", "KDE-Plasma", "plasmaWayland", "plasmax11"]:
            for session in ["x11", "wayland"]:
                env = dict(self.env, XDG_CURRENT_DESKTOP=desktop, XDG_SESSION_TYPE=session)
                self.assertEqual(checks.plasma(env), "KDE Plasma 6")
        self.assertEqual(checks.plasma(dict(KDE_SESSION_VERSION="6", XDG_SESSION_DESKTOP="plasma")),
                         "KDE Plasma 6")

    def test_conflicting_or_missing_signals(self):
        for change in (dict(KDE_SESSION_VERSION="5"), dict(KDE_SESSION_VERSION=""),
                       dict(KDE_FULL_SESSION="false"), dict(XDG_SESSION_TYPE="tty"),
                       dict(XDG_CURRENT_DESKTOP=""), dict(XDG_CURRENT_DESKTOP="ubuntu:GNOME"),
                       dict(XDG_CURRENT_DESKTOP="XFCE", XDG_SESSION_DESKTOP="KDE"),
                       dict(XDG_CURRENT_DESKTOP="Cinnamon"), dict(XDG_CURRENT_DESKTOP="NotKDE")):
            with self.subTest(change=change), self.assertRaises(checks.Blocked):
                checks.plasma(dict(self.env, **change))

    def test_no_distribution_allowlist(self):
        self.enterContext(patch.object(os, "geteuid", return_value=1000))
        self.enterContext(patch.object(runtime, "executable", return_value=self.root / "dolphin"))
        self.enterContext(patch.object(runtime, "series", return_value="26.12"))
        self.enterContext(patch.object(checks, "elf"))
        self.enterContext(patch.object(checks, "active_dolphin", return_value=False))
        self.enterContext(patch.object(checks.shutil, "which", return_value="/usr/bin/tool"))
        for distro in ("Fedora Kinoite", "Kubuntu", "Debian", "Arch Linux", "openSUSE", "NixOS", "Unknown"):
            report = {}
            with patch.object(checks.platform, "freedesktop_os_release", return_value={"NAME": distro}):
                checks.session(report, self.root)
                self.assertEqual(report["distribution"], distro)
        with patch.object(checks.platform, "freedesktop_os_release", side_effect=OSError):
            self.assertEqual(checks.distribution(), "Linux")
        with patch.object(checks, "active_dolphin", return_value=True), self.assertRaises(checks.Blocked) as cm:
            checks.session({}, self.root)
        self.assertEqual(cm.exception.code, "open")
        with patch.object(checks.shutil, "which", return_value=None), self.assertRaises(checks.Blocked) as cm:
            checks.session({}, self.root)
        self.assertEqual(cm.exception.code, "tools")
        for key in ["SNAP", "FLATPAK_ID"]:
            with patch.dict(os.environ, {key:"sandbox"}), self.assertRaises(checks.Blocked) as cm:
                checks.session({}, self.root)
            self.assertEqual(cm.exception.code, "sandbox")
        with patch.object(runtime, "executable", side_effect=RuntimeError), self.assertRaises(checks.Blocked) as cm:
            checks.session({}, self.root)
        self.assertEqual(cm.exception.code, "native")

    def test_architecture_series_and_integrity_checked_before_loader(self):
        binary = self.root / "dolphin"
        binary.write_bytes(b"\x7fELF\x02\x01" + bytes(12) + b"\x3e\x00")
        data = {"series":"26.12", "modules":{}}
        for name in runtime.MODULES:
            module = self.root / name
            module.write_bytes(binary.read_bytes())
            data["modules"][name] = runtime.digest(module)
        validate = self.enterContext(patch.object(runtime, "validate"))
        with self.assertRaises(checks.Blocked) as cm:
            checks.modules(binary, self.root, data, "25.12")
        self.assertEqual(cm.exception.code, "build")
        module.write_bytes(module.read_bytes()[:-2] + b"\xb7\x00")
        with self.assertRaises(checks.Blocked) as cm:
            checks.modules(binary, self.root, data, data["series"])
        self.assertEqual(cm.exception.code, "integrity")
        data["modules"][name] = runtime.digest(module)
        with self.assertRaises(checks.Blocked) as cm:
            checks.modules(binary, self.root, data, data["series"])
        self.assertEqual(cm.exception.code, "build")
        validate.assert_not_called()

    def test_filemanager_service_does_not_block_or_receive_close(self):
        config = self.root / ".config"
        def process(pid, args):
            entry = self.root / str(pid)
            entry.mkdir()
            (entry / "comm").write_text("dolphin\n")
            (entry / "environ").write_bytes(b"HOME=" + os.fsencode(self.root) + b"\0")
            (entry / "cmdline").write_bytes(b"/usr/bin/dolphin\0" + args)
            return entry
        service = process(123, b"--daemon\0")
        window = process(456, b"--new-window\0/tmp\0")
        with patch.object(Path, "glob", return_value=[service]):
            self.assertFalse(checks.active_dolphin(config))
        with patch.object(Path, "glob", return_value=[service, window]):
            self.assertEqual(list(checks.dolphin_processes(config)), [456])
            with patch.object(checks.shutil, "which", return_value="kquitapp6"), \
                    patch.object(checks.subprocess, "run") as quit_service, \
                    patch.object(checks, "active_dolphin", return_value=False):
                checks.request_close(config)
                quit_service.assert_called_once_with(["kquitapp6", "--service", "org.kde.dolphin-456"],
                                                     timeout=12, capture_output=True)

    def test_only_exact_daemon_invocation_is_ignored(self):
        entry = self.root / "789"
        entry.mkdir()
        (entry / "comm").write_text("dolphin\n")
        (entry / "environ").write_bytes(b"HOME=" + os.fsencode(self.root) + b"\0")
        with patch.object(Path, "glob", return_value=[entry]):
            self.assertTrue(checks.active_dolphin(self.root / ".config"))
            for args in (b"", b"dolphin\0", b"dolphin\0--daemon\0/home/demo\0",
                         b"dolphin\0--\0--daemon\0", b"dolphin\0/tmp/--daemon\0"):
                (entry / "cmdline").write_bytes(args)
                self.assertTrue(checks.active_dolphin(self.root / ".config"))
            self.assertFalse(checks.active_dolphin(self.root / "other"))

    def test_blocked_cli_does_not_create_state(self):
        if os.geteuid() == 0:
            self.skipTest("non-root installation required")
        env = dict(self.env, HOME=self.temp, XDG_CURRENT_DESKTOP="GNOME", DOLPHIN_DESIGN_TERMINAL="1")
        for action in ("install", "rollback", "enable", "build", "diagnose"):
            r = subprocess.run([sys.executable, "-B", installer.__file__, action], env=env,
                               cwd=self.root, text=True, capture_output=True, timeout=5)
            if action == "diagnose":
                self.assertEqual(json.loads(r.stdout)["code"], "desktop")
            else:
                self.assertNotEqual(r.returncode, 0)
                self.assertIn("Plasma", r.stderr)
            self.assertFalse(list(self.root.iterdir()))

    def test_desktop_entries_only_open_the_manager(self):
        for name, action in [("install", "gui"), ("uninstall", "remove-gui")]:
            source = (installer.ROOT / (name+".desktop")).read_text()
            self.assertIn("%k "+action+"\n", source)
            self.assertNotIn("%k "+name+"\n", source)
