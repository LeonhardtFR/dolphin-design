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
        self.assertEqual(settings["UiSettings"]["ColorScheme"], "DolphinGraphiteV3")

    def test_explorer_sample_is_opt_in(self):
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
            self.assertEqual(preview.main(["--explorer"]), 0)
            launch.assert_called_once()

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
