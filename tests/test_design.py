"""Portable regression tests. No access to the user's live Dolphin profile."""
from configparser import ConfigParser
import json
import os
from pathlib import Path
import re
import tempfile
import unittest
from unittest.mock import patch

import installer
from resources.module import runtime


class PaletteTests(unittest.TestCase):
    @staticmethod
    def luminance(rgb):
        def linear(channel):
            c = int(channel) / 255
            return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

        r, g, b = map(linear, rgb.split(","))
        return 0.2126 * r + 0.7152 * g + 0.0722 * b

    def test_text_contrast(self):
        for theme in sorted(installer.PAYLOAD.glob("Dolphin*.colors")):
            palette = ConfigParser(interpolation=None)
            palette.read(theme, encoding="utf-8")
            for surface in ("View", "Window", "Selection", "Button", "Header", "Tooltip"):
                colors = palette["Colors:" + surface]
                background = self.luminance(colors["BackgroundNormal"])
                for role in ("Normal", "Inactive", "Link"):
                    with self.subTest(theme=theme, surface=surface, role=role):
                        foreground = self.luminance(colors["Foreground" + role])
                        dark, light = sorted((background, foreground))
                        self.assertGreaterEqual((light + 0.05) / (dark + 0.05), 4.5)


class TranslationTests(unittest.TestCase):
    def test_onyx_default(self):
        self.assertEqual(next(iter(installer.THEMES)), "onyx")
        palette = installer.THEMES["onyx"]
        self.assertEqual(palette, "DolphinExplorer11")
        profile = json.loads((installer.PAYLOAD / "profile.json").read_text())
        self.assertIn({"groups": ["UiSettings"], "key": "ColorScheme", "value": palette}, profile["settings"])
        values = ConfigParser(interpolation=None)
        values.read(installer.PAYLOAD / (palette + ".colors"))
        for key in ("Name", "Name[fr]"):
            self.assertEqual(values["General"][key], "Dolphin — Onyx")
        for language in ("en", "fr"):
            with patch.dict(os.environ, {"DOLPHIN_DESIGN_LANGUAGE": language}):
                self.assertEqual(installer.tr("Onyx"), "Onyx")

    def test_language_priority(self):
        for env, expected in [
            ({"LANG": "fr_FR.UTF-8"}, "fr"),
            ({"LANGUAGE": "fr_CA:fr", "LANG": "en_US"}, "fr"),
            ({"DOLPHIN_DESIGN_LANGUAGE": "en", "LANGUAGE": "fr"}, "en"),
            ({"LC_MESSAGES": "fr_BE.UTF-8"}, "fr"),
            ({"LANG": "es_ES"}, "en"),
        ]:
            with self.subTest(env=env), patch.dict(os.environ, env, clear=True):
                self.assertEqual(installer.tr("View"), "Affichage" if expected == "fr" else "View")

    def test_catalog(self):
        for source, translation in installer.FRENCH.items():
            self.assertTrue(translation.strip())
            self.assertCountEqual(re.findall(r"%\d", source), re.findall(r"%\d", translation))
        for path in (installer.ROOT / "src").glob("*"):
            for key in re.findall(r'label\("([^"]+)"', path.read_text()):
                if re.search("[a-zA-Z]", key):
                    self.assertIn(key, installer.FRENCH)
        for key in re.findall(r'tr\("([^"]+)"', Path(installer.__file__).read_text()):
            self.assertIn(key, installer.FRENCH)

    def test_launchers(self):
        for action in ("install", "uninstall"):
            text = (installer.ROOT / f"{action}.desktop").read_text()
            self.assertIn("Name[fr]=", text)
            self.assertIn("installer.py", text)
            self.assertIn("%k gui" if action=="install" else "%k remove-gui", text)

    def test_overlay_preserves_parent(self):
        env = runtime.overlay({"LD_PRELOAD": "parent.so"}, Path("module"), ["layout.so", "folder-icons.so"])
        self.assertEqual(env["LD_PRELOAD"], "layout.so:folder-icons.so:parent.so")
        self.assertEqual(env["DOLPHIN_INHERITED_PRELOAD"], "parent.so")
        self.assertEqual(env["DOLPHIN_LAYOUT_PARENT_PRELOAD"], "parent.so")


class UpdateTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="test folder ")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.enterContext(patch.dict(os.environ, {"LD_LIBRARY_PATH": "", "XDG_CONFIG_HOME": str(self.root),
                                                 "QT_PLUGIN_PATH": str(self.root / "plugins"),
                                                 "QT_STYLE_OVERRIDE": "", "UNION_STYLE_NAME": ""}))
        self.binary = self.root / "dolphin"
        self.lib = self.root / "libQt6Core.so.6"
        for name in (*runtime.MODULES, "style.qss", "runtime.py", "fr.json", self.binary, self.lib):
            (self.root / name).write_bytes(b"version 1")
        self.enterContext(patch.object(runtime, "CACHE", self.root / "cache.json"))
        self.series = self.enterContext(patch.object(runtime, "series", return_value="26.12"))
        self.libs = self.enterContext(patch.object(runtime, "dependencies", return_value={
            "dolphin": self.binary, self.lib.name: self.lib}))
        self.probe = self.enterContext(patch.object(runtime, "probe"))
        with patch.object(runtime, "executable", return_value=self.binary):
            installer.write_json(self.root / "compatibility.json", runtime.manifest(self.root))
        self.check()
        self.probe.assert_called_once()
        self.probe.reset_mock()
        self.libs.reset_mock()

    def check(self):
        runtime.compatible(self.binary, self.root)

    def test_unchanged_uses_cache(self):
        self.check()
        self.libs.assert_not_called()
        self.probe.assert_not_called()

    def test_same_content_after_package_reinstall(self):
        self.lib.unlink()
        self.lib.write_bytes(b"version 1")
        self.check()
        self.libs.assert_called_once()
        self.probe.assert_not_called()

    def test_union_switch_probes_once_per_style(self):
        with patch.dict(os.environ, {"QT_STYLE_OVERRIDE": "Union"}):
            self.check()
            self.check()
            self.probe.assert_called_once()
            os.environ["UNION_STYLE_NAME"] = "breeze"
            self.check()
            self.assertEqual(self.probe.call_count, 2)

    def test_union_from_kde_settings(self):
        settings = self.root / "kdeglobals"
        settings.write_text("[KDE]\nwidgetStyle=Union\n")
        with patch.object(runtime.shutil, "which", return_value="kreadconfig6"), \
                patch.object(runtime.subprocess, "check_output", return_value="Union\n"):
            self.check()
            self.check()
            self.probe.assert_called_once()
            with patch.dict(os.environ, {"QT_STYLE_OVERRIDE": "Breeze"}):
                self.assertFalse(runtime.union_requested())

    def test_patch_update_checked_once(self):
        self.binary.write_bytes(b"version 2")
        self.check()
        self.check()
        self.probe.assert_called_once()

    def test_widget_style_update_probed_even_if_qt_unchanged(self):
        plugin = self.root / "plugins/styles/UnionWidgetsStyle.so"
        plugin.parent.mkdir(parents=True)
        plugin.write_bytes(b"version 1")
        self.check()
        self.check()
        plugin.write_bytes(b"updated version")
        self.check()
        self.check()
        self.assertEqual(self.probe.call_count, 2)

    def test_failed_forced_check_invalidates_old_success(self):
        self.probe.side_effect = RuntimeError("failed")
        with self.assertRaises(RuntimeError):
            runtime.compatible(self.binary, self.root, force=True)
        self.assertFalse(runtime.CACHE.exists())
        with self.assertRaises(RuntimeError):
            self.check()
        self.assertEqual(self.probe.call_count, 2)

    def test_failed_probe_is_not_cached_as_success(self):
        self.lib.write_bytes(b"changed")
        self.probe.side_effect = RuntimeError("failed")
        for _ in range(2):
            with self.assertRaises(RuntimeError):
                self.check()
        self.assertEqual(self.probe.call_count, 2)

    def test_other_release_series(self):
        self.binary.write_bytes(b"major update")
        self.series.return_value = "27.04"
        with self.assertRaisesRegex(RuntimeError, "series"):
            self.check()
        self.probe.assert_not_called()

    def test_changed_module_is_never_probed(self):
        (self.root / "layout.so").write_bytes(b"invalid")
        with self.assertRaisesRegex(RuntimeError, "checksum"):
            self.check()
        self.probe.assert_not_called()

    def test_invalid_cache_recovered(self):
        runtime.CACHE.write_text("invalid")
        self.check()
        self.assertIn(str(self.binary), json.loads(runtime.CACHE.read_text()))

    def test_fallback_keeps_arguments(self):
        args = ["--new-window", "folder with spaces"]
        with patch.object(runtime, "executable", return_value=self.binary), \
                patch.object(runtime, "compatible", side_effect=RuntimeError("unsupported")), \
                patch.object(os, "execv") as native, patch.object(os, "execve") as overlay:
            runtime.launch(args)
            native.assert_called_once_with(self.binary, [self.binary, *args])
            overlay.assert_not_called()


if __name__ == "__main__":
    unittest.main()
