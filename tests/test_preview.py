"""The demo must leave newly added or replaced documents alone."""

from configparser import ConfigParser
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import installer
import preview


class PreviewTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name)
        preview.make_profile(self.home)
        preview.samples(self.home)
        self.before = preview.sample_files(self.home)

    def test_theme_artwork_needs_no_translation_catalogue(self):
        kit = self.home / ".local/share/dolphin-design-kit"
        self.assertFalse((kit / "installer.py").exists())
        for image in ("manager-icon", "module/fjord", "module/aurora", "module/dunes", "module/coast"):
            name = image + ".svg"
            self.assertEqual((kit / "resources" / name).read_bytes(), (preview.RES / name).read_bytes())

    def test_preference_writes_allow_cleanup(self):
        (self.home / ".config/dolphinrc").write_text("new settings")
        self.assertTrue(preview.samples_unchanged(self.home, self.before))

    def test_preview_offers_all_installed_palettes_and_keeps_default(self):
        schemes = self.home / ".local/share/color-schemes"
        assets = {dest.stem: source for dest, source in installer.ASSETS.values() if dest.suffix == ".colors"}
        self.assertEqual(set(assets), {"DolphinGraphiteV3", "DolphinArdoise", "DolphinPorcelaine",
                                       "DolphinExplorer11"})
        self.assertEqual(set(assets), {file.stem for file in schemes.glob("*.colors")})
        for name, source in assets.items():
            with self.subTest(scheme=name):
                path = schemes / f"{name}.colors"
                self.assertTrue(path.samefile(source))
                palette = ConfigParser(interpolation=None)
                palette.read(path, encoding="utf-8")
                self.assertEqual(palette["General"]["ColorScheme"], name)
                self.assertIn(name, installer.SCHEMES)
        settings = ConfigParser()
        settings.read(self.home / ".config/dolphinrc")
        self.assertEqual(settings["UiSettings"]["ColorScheme"], "DolphinExplorer11")

    def test_onyx_sample_and_legacy_flag(self):
        def inspect(home, module, env, folders):
            self.assertEqual(folders, [home / ".local/share/dolphin/locations/Ce PC", home / "Documents"])
            self.assertTrue(all(path.is_dir() for path in folders))
            self.assertEqual(env["XDG_CONFIG_HOME"], str(home / ".config"))
            self.assertIn("ColorScheme=DolphinExplorer11", (home / ".config/dolphinrc").read_text())
            return 0
        with patch.object(preview, "preview_kit", return_value=self.home), \
                patch.object(preview.runtime, "validate"), patch.object(preview.runtime, "executable"), \
                patch.object(preview, "start", side_effect=inspect) as launch:
            (self.home / "compatibility.json").write_text("{}")
            for args in ([], ["--onyx"], ["--explorer"]):
                with self.subTest(args=args):
                    self.assertEqual(preview.main(args), 0)
            self.assertEqual(launch.call_count, 3)

    def test_graphite_sample_is_opt_in(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            preview.make_profile(home, onyx=False)
            self.assertIn("ColorScheme=DolphinGraphiteV3", (home / ".config/dolphinrc").read_text())

    def test_new_document_keeps_profile(self):
        (self.home / "Documents/important.txt").write_text("keep me")
        self.assertFalse(preview.samples_unchanged(self.home, self.before))

    def test_replaced_document_keeps_profile(self):
        (self.home / "Documents/Demo A.txt").write_text("keep me")
        self.assertFalse(preview.samples_unchanged(self.home, self.before))

    def test_trash_keeps_profile(self):
        trash = self.home / ".local/share/Trash/files"
        trash.mkdir(parents=True)
        (trash / "from-outside").touch()
        self.assertFalse(preview.samples_unchanged(self.home, self.before))

    def test_preview_modules_do_not_have_to_be_in_installer(self):
        kit = self.home / "build/preview"
        (kit / "module").mkdir(parents=True)
        (kit / "compatibility.json").touch()
        for name in (*preview.runtime.MODULES, "style.qss"):
            (kit / "module" / name).touch()
        with patch.object(preview, "ROOT", self.home), patch.object(preview, "RES", self.home / "resources"):
            self.assertEqual(preview.preview_kit(), kit)
