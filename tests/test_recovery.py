"""Profile recovery tests using synthetic files and no external processes."""
import errno
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import installer
from resources.module import runtime


class ViewTests(unittest.TestCase):
    def test_no_extended_attributes(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(installer, "VIEW", Path(tmp) / "view"):
            unsupported = OSError(errno.ENOTSUP, "unsupported")
            with patch.object(os, "getxattr", side_effect=unsupported):
                self.assertIsNone(installer.get_view())
            with patch.object(os, "setxattr", side_effect=unsupported):
                self.assertIsNone(installer.install_default_view())
            # Never mistake a permissions error for an unsupported filesystem.
            with patch.object(os, "setxattr", side_effect=PermissionError()):
                with self.assertRaises(PermissionError):
                    installer.install_default_view()


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="Dolphin recovery ")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.state = self.root / "state"
        self.record = self.state / "installation"
        self.journal = self.state / "transaction"
        self.record.mkdir(parents=True)
        self.paths = {key: self.root / key for key in installer.TARGETS}
        self.paths["installation"] = self.record
        self.marker = self.paths["safe_mode"]
        self.config = self.paths["config"]
        legacy = {key: self.paths[key] for key in installer.LEGACY_TARGETS}
        v1 = {key: self.paths[key] for key in installer.V1_TARGETS}
        v21 = {key: self.paths[key] for key in installer.V21_TARGETS}
        self.enterContext(patch.multiple(installer, STATE=self.state, RECORD=self.record,
                                         JOURNAL=self.journal, SAFE_MODE=self.marker, TARGETS=self.paths,
                                         LEGACY_TARGETS=legacy, V1_TARGETS=v1, V21_TARGETS=v21,
                                         LAUNCHER=self.paths["lanceur"]))
        self.enterContext(patch.dict(os.environ, {"DOLPHIN_DESIGN_LANGUAGE": "en"}))
        self.view = "design"
        self.enterContext(patch.object(installer, "get_view", side_effect=lambda: self.view))
        self.enterContext(patch.object(installer, "set_view", side_effect=lambda x: setattr(self, "view", x)))
        self.enterContext(patch.object(runtime, "executable", return_value=self.root / "binary"))
        self.check = self.enterContext(patch.object(runtime, "compatible"))
        self.enterContext(patch.object(installer.subprocess, "run", side_effect=AssertionError("unexpected process")))

        def read(path, groups, key):
            return installer.read_json(path).get(key)

        def write(path, groups, key, value):
            data = installer.read_json(path)
            data[key] = value
            installer.write_json(path, data)

        self.enterContext(patch.object(installer, "read_setting", side_effect=read))
        self.enterContext(patch.object(installer, "write_setting", side_effect=write))
        self.current = {"ColorScheme": "DolphinArdoise", "Theme": "DolphinColorIcons", "IconSize": "72"}
        self.previous = {"reglages": [[["UiSettings"], "ColorScheme", "BreezeDark", "DolphinGraphiteV3"],
                                      [["Icons"], "Theme", "Breeze", "DolphinColorIcons"],
                                      [["IconsMode"], "IconSize", "32", "48"]],
                         "vue": "original", "vue_installee": "design", "fichiers": {"safe": None}}
        installer.write_json(self.config, self.current)
        installer.write_json(self.record / "etat.json", self.previous)

    def test_unreadable_record_is_reported_without_changes(self):
        with patch.object(installer.preflight, "platform_details", return_value={}), \
                patch.object(installer, "validate_runtime", side_effect=AssertionError("unexpected probe")):
            for record in ([], 1, None, {}, {"version": "2.9.3", "fichiers": []},
                           dict(self.previous, rollback=[]), dict(self.previous, version=42)):
                with self.subTest(record=record):
                    installer.write_json(self.record / "etat.json", record)
                    result = installer.diagnose()
                    self.assertTrue(result["error"])
                    self.assertFalse(result["active"])
                    self.assertEqual(installer.read_json(self.record / "etat.json"), record)

    def test_explicit_sizes_and_session_preferences_stay_native(self):
        keys = {item[1] for item in installer.initial_settings()}
        self.assertIn("ColorScheme", keys)
        self.assertIn("Theme", keys)
        self.assertTrue(keys.isdisjoint({"IconSize", "HomeUrl", "RememberOpenedTabs",
                                         "ModifiedStartupSettings", "ConfirmClosingMultipleTabs"}))

    def test_v1_migration_respects_later_edits(self):
        self.previous["reglages"].extend([[["General"], "HomeUrl", "/old", "/home/demo"],
                                           [["General"], "RememberOpenedTabs", "true", "false"]])
        installer.write_json(self.config, {"HomeUrl": "/edited", "RememberOpenedTabs": "false"})
        installer.release_old_settings(self.previous)
        self.assertEqual(installer.read_json(self.config), {"HomeUrl": "/edited", "RememberOpenedTabs": "true"})
        self.assertNotIn("General", str(self.previous["reglages"]))

    def test_recover_both_prior_journal_formats_before_safe_mode(self):
        for targets in (installer.LEGACY_TARGETS, installer.V1_TARGETS):
            with self.subTest(count=len(targets)):
                self.journal.mkdir()
                installer.write_json(self.journal / "pret.json", {
                    "destinations": {key: str(path) for key, path in targets.items()}, "vue": "original"})
                snapshot = self.journal / "installation"
                snapshot.mkdir()
                installer.write_json(snapshot / "etat.json", dict(self.previous, fichiers={}))
                (self.journal / "config").write_text("previous profile")
                installer.recover()
                self.assertFalse(self.journal.exists())
                self.assertEqual(self.config.read_text(), "previous profile")
                self.assertEqual(self.view, "original")
                with self.assertRaisesRegex(RuntimeError, "Update Dolphin Design"):
                    installer.change_mode(True)
                self.assertFalse(self.marker.exists())

    def test_v21_journal_leaves_new_palette_untouched(self):
        palette = self.paths["explorer11"]
        palette.write_text("custom palette")
        self.assertEqual(set(self.paths) - set(installer.V21_TARGETS), {"explorer11"})
        with self.assertRaisesRegex(RuntimeError, "interrupted"):
            with installer.transaction(installer.V21_TARGETS):
                self.config.write_text("incomplete")
                self.marker.write_text("incomplete")
                raise RuntimeError("interrupted")
        self.assertEqual(installer.read_json(self.config), self.current)
        self.assertFalse(self.marker.exists())
        self.assertEqual(palette.read_text(), "custom palette")

    def test_current_journal_restores_preexisting_explorer_palette(self):
        self.assertIn("explorer11", installer.MANAGED_FILES)
        palette = self.paths["explorer11"]
        palette.write_text("original")
        with self.assertRaisesRegex(RuntimeError, "interrupted"):
            with installer.transaction():
                palette.write_text("incomplete")
                raise RuntimeError("interrupted")
        self.assertEqual(palette.read_text(), "original")

    def test_incomplete_journal_never_deletes_the_current_profile(self):
        palette = self.paths["explorer11"]
        palette.write_text("before")
        with self.assertRaisesRegex(RuntimeError, "incomplete"):
            with installer.transaction():
                self.config.write_text("still here")
                palette.write_text("after")
                (self.journal / "config").unlink()
                raise RuntimeError("interrupted")
        self.assertEqual(self.config.read_text(), "still here")
        self.assertEqual(palette.read_text(), "after")
        self.assertTrue((self.journal / "pret.json").is_file())
        (self.journal / "config").write_text("truncated")
        with self.assertRaisesRegex(RuntimeError, "incomplete"):
            installer.recover()
        self.assertEqual(self.config.read_text(), "still here")
        installer.write_json(self.journal / "config", self.current)
        installer.recover()
        self.assertEqual(installer.read_json(self.config), self.current)
        self.assertEqual(palette.read_text(), "before")

    def test_missing_view_metadata_stops_before_writing(self):
        self.journal.mkdir()
        installer.write_json(self.journal / "pret.json", {
            "destinations": {k: str(v) for k, v in self.paths.items()}})
        with self.assertRaisesRegex(RuntimeError, "incomplete"):
            installer.recover()
        self.assertEqual(installer.read_json(self.config), self.current)
        self.assertTrue(self.record.is_dir())

    def test_explorer_choice_survives_safe_mode_and_respects_native_edits(self):
        chosen = dict(self.current, ColorScheme="DolphinExplorer11")
        installer.write_json(self.config, chosen)
        installer.change_mode(True)
        native = installer.read_json(self.config)
        self.assertEqual(native["ColorScheme"], "BreezeDark")
        installer.change_mode(False)
        self.assertEqual(installer.read_json(self.config), chosen)
        installer.change_mode(True)
        installer.write_json(self.config, dict(native, ColorScheme="MyCustomScheme"))
        installer.change_mode(False)
        self.assertEqual(installer.read_json(self.config), dict(chosen, ColorScheme="MyCustomScheme"))

    def test_safe_mode_round_trip_and_native_changes(self):
        installer.change_mode(True)
        installer.change_mode(True)
        self.check.assert_not_called()
        self.assertEqual(self.view, "original")
        self.assertTrue(self.marker.exists())
        native = installer.read_json(self.config)
        self.assertEqual(native, {"ColorScheme": "BreezeDark", "Theme": "Breeze", "IconSize": "72"})
        native["Theme"] = "New icons"
        installer.write_json(self.config, native)
        installer.change_mode(False)
        self.check.assert_called_once_with(self.root / "binary", self.paths["module"], force=True)
        self.assertFalse(self.marker.exists())
        self.assertEqual(self.view, "design")
        self.assertEqual(installer.read_json(self.config), dict(self.current, Theme="New icons"))

    def test_failed_check_keeps_profile_in_safe_mode(self):
        installer.change_mode(True)
        original = self.config.read_bytes()
        self.check.side_effect = RuntimeError("unsupported")
        with self.assertRaisesRegex(RuntimeError, "unsupported"):
            installer.change_mode(False)
        self.assertTrue(self.marker.exists())
        self.assertEqual(self.config.read_bytes(), original)
        self.assertEqual(self.view, "original")

    def test_stale_or_corrupt_marker_never_changes_settings(self):
        installer.change_mode(True)
        native = self.config.read_bytes()
        valid = installer.read_json(self.marker)
        for entries in (None, [[["General"], "HomeUrl", None, "/unexpected"]],
                        [[["Icons"], "Theme", "Breeze", "unrecognized"]],
                        [[["Icons"], "Theme", "other baseline", "DolphinColorIcons"]],
                        valid["settings"] * 2):
            with self.subTest(settings=entries):
                installer.write_json(self.marker, {"settings": entries, "view": True})
                marker = self.marker.read_bytes()
                with self.assertRaises(ValueError):
                    installer.change_mode(False)
                self.assertEqual(self.marker.read_bytes(), marker)
                self.assertEqual(self.config.read_bytes(), native)
                self.assertEqual(self.view, "original")
                self.check.assert_not_called()

    def test_failed_mode_change_rolls_back(self):
        with patch.object(installer, "write_setting", side_effect=OSError("interrupted")):
            with self.assertRaises(OSError):
                installer.change_mode(True)
        self.assertFalse(self.marker.exists())
        self.assertFalse(self.journal.exists())
        self.assertEqual(installer.read_json(self.config), self.current)
        self.assertEqual(self.view, "design")

    def test_modes_noop_when_uninstalled(self):
        (self.record / "etat.json").unlink()
        for safe in (True, False):
            self.assertIn("inactive", installer.change_mode(safe))
        self.check.assert_not_called()
        self.assertFalse(self.marker.exists())
        self.assertEqual(installer.read_json(self.config), self.current)

    def test_desktop_repair_keeps_icon_and_actions_and_archives_both_versions(self):
        shortcut = self.paths["application"]
        original = self.record / "originaux/application"
        original.parent.mkdir()
        original.write_text("[Desktop Entry]\nName=Files\nIcon=old\nExec=custom %U\nDBusActivatable=true\n"
                            "[Desktop Action NewWindow]\nExec=dolphin --new-window\n")
        installer.copy(original, shortcut)
        installer.set_desktop_launcher()
        signature = installer.signature(shortcut)
        shortcut.write_text(shortcut.read_text().replace("Icon=old", "Icon=new"))
        changed = installer.edited_files({"fichiers": {"application": signature}})
        self.assertEqual(changed, ["application"])
        archive = installer.archive_conflicts(changed)
        before = shortcut.read_bytes()
        installer.restore_edited_desktop(original)
        self.assertEqual(installer.desktop_fields(shortcut), {"Exec": "custom %U", "DBusActivatable": "true"})
        self.assertIn("Icon=new", shortcut.read_text())
        self.assertIn("Exec=dolphin --new-window", shortcut.read_text())
        self.assertEqual((archive / "edits/application").read_bytes(), before)
        self.assertEqual((archive / "installation/originaux/application").read_bytes(), original.read_bytes())

    def test_desktop_repair_without_preexisting_shortcut(self):
        system = self.root / "system.desktop"
        system.write_text("[Desktop Entry]\nIcon=folder\nExec=dolphin %u\n")
        with patch.object(installer, "system_desktop", return_value=system):
            installer.set_desktop_launcher()
            local = self.paths["application"]
            local.write_text(local.read_text().replace("Icon=folder", "Icon=files"))
            installer.restore_edited_desktop(self.root / "missing")
            self.assertEqual(installer.desktop_fields(local), {"Exec": "dolphin %u"})
            self.assertIn("Icon=files", local.read_text())

    def test_custom_desktop_command_is_preserved(self):
        original = self.root / "original"
        original.write_text("[Desktop Entry]\nExec=dolphin %u\n")
        local = self.paths["application"]
        local.write_text("[Desktop Entry]\nExec=my-command %f\nDBusActivatable=false\n")
        installer.restore_edited_desktop(original)
        self.assertEqual(installer.desktop_fields(local), {"Exec": "my-command %f"})
