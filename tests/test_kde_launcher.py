"""Portable launcher, with simulated desktop and ABI checks and no profile changes."""
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import installer
from resources import preflight
from resources.module import runtime
from tools import standalone


class KdeLauncher(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.binary = root / "dolphin"
        self.payload = root / "resources"
        self.payload.mkdir()
        (self.payload / "dolphin-design-manager").touch()
        self.enterContext(patch.dict(os.environ, dict(
            XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6", XDG_SESSION_TYPE="wayland",
            DOLPHIN_DESIGN_LANGUAGE="en"), clear=True))
        self.enterContext(patch.object(os, "geteuid", return_value=1000))
        self.enterContext(patch.object(installer, "PAYLOAD", self.payload))
        self.enterContext(patch.object(installer, "read_json", return_value={}))
        self.enterContext(patch.object(installer, "has_sources", return_value=True))
        self.enterContext(patch.object(runtime, "series", return_value="26.12"))
        self.enterContext(patch.object(runtime, "executable", return_value=self.binary))
        self.elf = self.enterContext(patch.object(preflight, "elf", return_value="local"))
        self.tools = self.enterContext(patch.object(preflight.shutil, "which", return_value="tool"))
        self.open = self.enterContext(patch.object(preflight, "active_dolphin", return_value=False))
        self.manager = self.enterContext(patch.object(preflight, "manager_probe"))
        self.modules = self.enterContext(patch.object(preflight, "modules"))
        self.build = self.enterContext(patch.object(installer, "compile_kit"))
        self.notice = self.enterContext(patch.object(standalone, "build_notice", return_value=True))

    def test_native_kit_uses_compatibility_not_distribution_name(self):
        for name in ("Fedora", "Bazzite", "Kubuntu", "Debian", "Arch Linux", "openSUSE", "Unknown"):
            for session in ("x11", "wayland"):
                with self.subTest(name=name, session=session), patch.dict(os.environ, XDG_SESSION_TYPE=session), \
                        patch.object(preflight.platform, "freedesktop_os_release", return_value={"NAME": name}):
                    self.assertTrue(standalone.prepare(installer))
        self.assertEqual(self.manager.call_count, 14)
        self.assertEqual(self.modules.call_count, 14)
        self.notice.assert_not_called()
        self.build.assert_not_called()

    def test_open_dolphin_allowed_only_until_installation(self):
        self.open.return_value = True
        self.assertTrue(standalone.prepare(installer))
        with self.assertRaises(preflight.Blocked) as cm:
            preflight.session({}, installer.CONFIG)
        self.assertEqual(cm.exception.code, "open")
        self.tools.side_effect = lambda name: None if name == "ldd" else "tool"
        with self.assertRaisesRegex(RuntimeError, "ldd"):
            standalone.prepare(installer)

    def test_other_desktops_and_sandboxes_stop_before_loading_binaries(self):
        for env in ({"XDG_CURRENT_DESKTOP": "GNOME"}, {"KDE_SESSION_VERSION": "5"},
                    {"FLATPAK_ID": "test"}, {"SNAP": "test"}):
            with patch.dict(os.environ, env), self.assertRaises(preflight.Blocked):
                standalone.prepare(installer)
        self.manager.assert_not_called()
        self.build.assert_not_called()

    def test_foreign_cpu_is_not_executed(self):
        self.elf.side_effect = lambda path: "arm" if path == self.binary or self.build.called else "x86"
        self.assertTrue(standalone.prepare(installer))
        self.notice.assert_called_once()
        self.build.assert_called_once()
        self.manager.assert_called_once()
        self.modules.assert_called_once()

    def test_abi_mismatch_rechecked_after_build(self):
        self.manager.side_effect = [preflight.Blocked("build", "Qt", "Qt"), None]
        self.assertTrue(standalone.prepare(installer))
        self.assertEqual(self.manager.call_count, 2)
        self.build.assert_called_once()
        self.modules.assert_called_once()

    def test_no_retry_after_failed_module_checks(self):
        self.modules.side_effect = preflight.Blocked("build", "API", "API")
        with self.assertRaises(preflight.Blocked):
            standalone.prepare(installer)
        self.assertEqual(self.modules.call_count, 2)
        self.build.assert_called_once()

    def test_damaged_kit_never_compiled(self):
        self.modules.side_effect = preflight.Blocked("integrity", "broken", "endommagé")
        with self.assertRaises(preflight.Blocked):
            standalone.prepare(installer)
        self.build.assert_not_called()

    def test_cancel_or_missing_dependencies(self):
        self.manager.side_effect = preflight.Blocked("build", "Qt", "Qt")
        self.notice.return_value = False
        self.assertFalse(standalone.prepare(installer))
        self.tools.side_effect = lambda name: None if name == "cmake" else "tool"
        with patch.dict(os.environ, DOLPHIN_DESIGN_LANGUAGE="fr"), self.assertRaisesRegex(RuntimeError, "cmake"):
            standalone.prepare(installer)
        self.build.assert_not_called()
