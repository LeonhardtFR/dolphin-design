"""No presets, credentials or paths may leak through the manager's editor."""
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import installer
from resources import appearance


class AppearanceTests(unittest.TestCase):
    def setUp(self):
        folder = self.enterContext(tempfile.TemporaryDirectory())
        self.root = Path(folder)
        self.file = self.root / "dolphin-design.json"
        self.enterContext(patch.object(installer, "CONFIG", self.root))
        self.active = self.enterContext(patch.object(installer.preflight, "active_dolphin", return_value=False))

    def saved(self):
        return json.loads(self.file.read_bytes())

    def request(self, **kw):
        report = appearance.describe(installer)
        raw = json.dumps({"changes": kw, "revision": report["designRevision"]}).encode()
        return appearance.request(io.BytesIO(raw))

    def test_defaults_do_not_create_files(self):
        view = appearance.describe(installer)["design"]
        self.assertEqual((view["iconStyle"], view["transferPosition"], view["transferPinned"],
                          view["transferAutoFold"]), ("fluent", "bottom", True, False))
        self.assertEqual(view["transferTransparency"], 5)
        self.assertFalse(self.file.exists())

    def test_basket_shortcut_in_old_and_new_profiles(self):
        appearance.apply(installer, self.request(basketMode="auto"))
        previous = self.saved()
        self.assertEqual(previous.pop("basketShortcut"), "Shift+Space")
        previous["quickLook"] = False
        self.file.write_text(json.dumps(previous))
        view = appearance.describe(installer)["design"]
        self.assertEqual(view["basketShortcut"], "Shift+Space")
        self.assertNotIn("quickLook", view)
        self.assertEqual(self.saved(), previous)
        for chord in ("Alt+B", "Ctrl+Shift+K", "Pause", "F14", "Shift+Space"):
            appearance.apply(installer, self.request(basketShortcut=chord))
            self.assertEqual(self.saved(), previous | {"basketShortcut": chord})
        for bad in ("", "B", "Space", "Ctrl+C", "Alt+F4", "Ctrl+Z", "Delete", "F2",
                    "Ctrl+Shift+B, A", "Ctrl+É", "Ctrl+Shift+B\n", 12, None):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.request(basketShortcut=bad)

    def test_transfer_transparency_preserves_older_profiles(self):
        appearance.apply(installer, self.request(transferGraph=False, transferPinned=False))
        previous = self.saved()
        previous.pop("transferTransparency")
        self.file.write_text(json.dumps(previous))
        self.assertEqual(appearance.describe(installer)["design"]["transferTransparency"], 5)
        self.assertEqual(self.saved(), previous)
        for percent in (0, 12, 5):
            appearance.apply(installer, self.request(transferTransparency=percent))
            self.assertEqual(self.saved(), previous | {"transferTransparency": percent})

    def test_selection_settings_are_independent_and_optional(self):
        keys = ("quickActionColors", "selectionBubble", "clipboardFeedback", "removalFeedback")
        appearance.apply(installer, self.request(iconStyle="fluent"))
        saved = self.saved()
        for key in keys:
            saved.pop(key)
        self.file.write_text(json.dumps(saved))
        self.assertTrue(all(appearance.describe(installer)["design"][k] for k in keys))
        for key in keys:
            with self.assertRaises(ValueError):
                self.request(**{key: 1})
            appearance.apply(installer, self.request(**{key: False}))
            saved[key] = False
            self.assertEqual(self.saved(), saved)
        appearance.apply(installer, self.request(selectionBubble=True))
        self.assertEqual(self.saved(), saved | {"selectionBubble": True})

    def test_create_and_preserve_local_settings(self):
        appearance.apply(installer, self.request(iconStyle="minimal", startupLocation=str(self.root)))
        previous = self.saved() | {"profiles": [{"name": "local"}], "futureKey": {"hidden": [3]}}
        previous.pop("transferPinned")
        self.file.write_text(json.dumps(previous))
        report = appearance.describe(installer)
        self.assertNotIn(str(self.root), json.dumps(report))
        self.assertNotIn("profiles", report["design"])
        self.assertNotIn("futureKey", report["design"])
        self.assertEqual(report["design"]["startupLocation"], "folder")
        self.assertTrue(report["design"]["transferPinned"])
        appearance.apply(installer, self.request(radius=12, tools=["view", "sort"], fxFolder=False))
        self.assertEqual(self.saved(), previous | {"radius": 12, "tools": ["view", "sort"], "fxFolder": False})
        self.assertEqual(self.file.stat().st_mode & 0o777, 0o600)

    def test_invalid_changes(self):
        for edit in (dict(transferPosition="left"), dict(transferPinned=1), dict(radius=False), dict(radius=17),
                     dict(transferTransparency=-1), dict(transferTransparency=13), dict(transferTransparency=True),
                     dict(transferTransparency=1.5), dict(transferTransparency="5"),
                     dict(padding=-1), dict(tools=["cut", "cut"]), dict(tools=["other"]), dict(tools=[{}]),
                     dict(gridIconSize=77), dict(accent="blue"), dict(iconStyle="dark"), dict(profiles=[]),
                     dict(fxMenu="yes"), dict(updates="auto"), dict(format="other"), dict(startupLocation="file:///"),
                     dict(startupLocation="folder"), dict(startupLocation=str(self.root / "missing")), {}):
            with self.subTest(edit=edit), self.assertRaises(ValueError):
                self.request(**edit)
        for raw in (b"[]", b"!" * 20000, b'{"revision":"absent","changes":{"radius":1,"radius":2}}',
                    b'{"revision":1,"changes":{"radius":1}}', b'{"revision":"absent","changes":{"padding":NaN}}'):
            with self.assertRaises(ValueError):
                appearance.request(io.BytesIO(raw))
        self.assertFalse(self.file.exists())

    def test_stale_data_open_dolphin_and_lock(self):
        proposal = self.request(motionSpeed="fast")
        self.active.return_value = True
        with self.assertRaises(RuntimeError):
            appearance.apply(installer, proposal)
        self.active.return_value = False
        lock = self.file.with_name(self.file.name + ".lock")
        lock.touch()
        with self.assertRaises(RuntimeError):
            appearance.apply(installer, proposal)
        lock.unlink()
        self.assertFalse(self.file.exists())
        appearance.apply(installer, self.request(motionSpeed="soft"))
        saved = self.file.read_bytes()
        with self.assertRaises(RuntimeError):
            appearance.apply(installer, proposal)
        self.assertEqual(self.file.read_bytes(), saved)

    def test_corrupt_file_and_links(self):
        proposal = self.request(transferGraph=False)
        for raw in [b"{}", b"[]", b"{bad", b'{"format":"dolphin-design-2"}', b"x" * (appearance.LIMIT + 1)]:
            if raw == b"{}":
                self.file.write_bytes(raw)
                self.assertEqual(appearance.describe(installer)["design"]["startupLocation"], "computer")
                continue
            self.file.write_bytes(raw)
            self.assertIn("designError", appearance.describe(installer))
            with self.assertRaises(ValueError):
                appearance.apply(installer, proposal)
            self.assertEqual(self.file.read_bytes(), raw)
        self.file.unlink()
        self.file.symlink_to(self.root / "unrelated")
        with self.assertRaises(ValueError):
            appearance.apply(installer, proposal)
        self.assertFalse(self.file.exists())
        self.assertTrue(self.file.is_symlink())
