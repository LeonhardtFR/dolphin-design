"""Run the launcher against synthetic Dolphin and ldd processes. No GUI or installation."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from resources.module import runtime


# Exercise the real validation, subprocess and exec paths. Replace only the
# system executable lookup and the transfer of test payloads to the ELF loader.
DRIVER = r"""
import os, sys
from pathlib import Path
sys.path.insert(0, os.environ["TEST_MODULE"])
import runtime

runtime.executable = lambda: Path(os.environ["TEST_ROOT"]) / "bin/dolphin"
overlay = runtime.overlay

def simulated_overlay(env, module, files):
    overlay(env, module, files)
    env["TEST_MODULES"] = env.pop("LD_PRELOAD")
    return env

runtime.overlay = simulated_overlay
runtime.launch(sys.argv[1:])
"""

FAKE_DOLPHIN = r"""
import json, os, sys
from pathlib import Path
root = Path(os.environ["TEST_ROOT"])
probe = os.getenv("DOLPHIN_DESIGN_PROBE") == "1"
version = sys.argv[1:] == ["--version"]
event = "version" if version else "probe" if probe else "launch"
data = {key: os.getenv(key) for key in ("HOME", "XDG_CONFIG_HOME", "DBUS_SESSION_BUS_ADDRESS",
        "QT_QPA_PLATFORM", "DOLPHIN_LAYOUT_PARENT_PRELOAD", "DOLPHIN_INHERITED_PRELOAD",
        "DOLPHIN_DESIGN_TRANSLATIONS", "LD_PRELOAD", "TEST_MODULES")}
data.update(event=event, args=sys.argv[1:])
with (root / "trace").open("a") as out:
    print(json.dumps(data), file=out)
if version or probe:
    # Imitate a Qt startup that writes settings even when only checking a version.
    config = Path(os.environ["XDG_CONFIG_HOME"])
    config.mkdir(parents=True, exist_ok=True)
    (config / "dolphinrc").write_text("startup write")
if version:
    print(os.environ["TEST_VERSION"])
elif probe:
    mode = os.getenv("TEST_PROBE", "ok")
    if mode == "fail":
        sys.exit(1)
    if mode == "missing":
        sys.exit(0)
    if mode == "partial":
        print("ERROR: ld.so: object 'folder-icons.so' cannot be preloaded", file=sys.stderr)
    if mode == "replaced":
        (root / "libQt6Core.so.6").write_text("package update in progress")
    print("DOLPHIN_DESIGN_OK")
    if mode == "limited":
        print("DOLPHIN_DESIGN_LIMIT=preview")
elif os.getenv("TEST_DIE") and os.getenv("TEST_MODULES"):
    sys.exit(127)
"""

FAKE_LDD = r"""
import os
from pathlib import Path
root = Path(os.environ["TEST_ROOT"])
for name in ("Qt6Core", "Qt6Gui", "Qt6Widgets", "Qt6Pdf", "Qt6PdfWidgets", "KF6KIOCore", "KF6KIOFileWidgets"):
    lib = root / ("lib" + name + ".so.6")
    if lib.exists():
        print(f"{lib.name} => {lib} (0x123)")
    else:
        print(f"{lib.name} => not found")
"""


class UpgradeTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(prefix="Dolphin upgrade ")
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.module = self.root / "design modules"
        self.module.mkdir()
        shutil.copyfile(runtime.__file__, self.module / "runtime.py")
        for name in (*runtime.MODULES, "style.qss", "fr.json"):
            (self.module / name).write_bytes(b"synthetic module")
        tools = self.root / "bin"
        tools.mkdir()
        self.binary = tools / "dolphin"
        for path, code in ((self.binary, FAKE_DOLPHIN), (tools / "ldd", FAKE_LDD)):
            path.write_text(f"#!{sys.executable} -I\n" + code)
            path.chmod(0o700)
        libraries = {"dolphin": runtime.digest(self.binary)}
        for name in ("Qt6Core", "Qt6Gui", "Qt6Widgets", "Qt6Pdf", "Qt6PdfWidgets", "KF6KIOCore", "KF6KIOFileWidgets"):
            path = self.root / f"lib{name}.so.6"
            path.write_text("test library")
            libraries[path.name] = runtime.digest(path)
        self.manifest = self.module / "compatibility.json"
        self.manifest.write_text(json.dumps({"series": "26.12", "libraries": libraries,
            "modules": {name: runtime.digest(self.module / name) for name in runtime.MODULES}}))
        self.config = self.root / "settings"
        self.config.mkdir()
        self.cache = self.root / "cache/dolphin-design/runtime.json"
        self.trace = self.root / "trace"
        self.profile = {"dolphinrc": "[General]\nHomeUrl=/original\nRememberOpenedTabs=true\n",
                        "dolphin-design.json": '{"density":"compact"}', "dolphin-favorites.ini": "favorites"}
        for name, value in self.profile.items():
            (self.config / name).write_text(value)
        self.env = {"HOME": str(self.root), "XDG_CONFIG_HOME": str(self.config),
                    "XDG_CACHE_HOME": str(self.root / "cache"), "TEST_MODULE": str(self.module),
                    "TEST_ROOT": str(self.root), "TEST_VERSION": "dolphin 26.12.0",
                    "DBUS_SESSION_BUS_ADDRESS": "unix:path=/no-test-session",
                    "PATH": str(tools), "DOLPHIN_DESIGN_LANGUAGE": "fr"}
        self.args = ["--new-window", "/folder with spaces", "smb://test.invalid/files", "--select", "é.txt"]

    def launch(self, *, native=False, expected_args=None, **variables):
        self.trace.write_text("")
        result = subprocess.run([sys.executable, "-I", "-B", "-c", DRIVER, *self.args],
                                env=self.env | variables, cwd=self.root, timeout=20,
                                text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        events = [json.loads(line) for line in self.trace.read_text().splitlines()]
        self.assertTrue(events, result.stderr)
        final = events[-1]
        self.assertEqual(final["event"], "launch")
        self.assertEqual(final["HOME"], str(self.root))
        self.assertEqual(final["DBUS_SESSION_BUS_ADDRESS"], self.env["DBUS_SESSION_BUS_ADDRESS"])
        self.assertEqual(final["XDG_CONFIG_HOME"], str(self.config))
        self.assertIsNone(final["QT_QPA_PLATFORM"])
        for event in events[:-1]:
            self.assertEqual(event["QT_QPA_PLATFORM"], "offscreen")
            self.assertNotEqual(event["DBUS_SESSION_BUS_ADDRESS"], self.env["DBUS_SESSION_BUS_ADDRESS"])
            self.assertNotEqual(event["HOME"], str(self.root))
            self.assertFalse(Path(event["HOME"]).exists())
        if native:
            self.assertEqual(final["args"], self.args)
            for key in ("DOLPHIN_LAYOUT_PARENT_PRELOAD", "DOLPHIN_INHERITED_PRELOAD",
                        "DOLPHIN_DESIGN_TRANSLATIONS", "TEST_MODULES", "LD_PRELOAD"):
                self.assertIsNone(final[key], key)
        else:
            expected = self.args if expected_args is None else expected_args
            self.assertEqual(final["args"], ["-stylesheet", str(self.module / "style.qss"), *expected],
                             result.stderr)
            self.assertEqual(len(final["TEST_MODULES"].split(":")), 2)
        for name, value in self.profile.items():
            self.assertEqual((self.config / name).read_text(), value)
        return [event["event"] for event in events]

    def test_crashes_do_not_replay_arguments_and_next_launch_is_native(self):
        for _ in range(2):
            self.trace.write_text("")
            child = subprocess.run([sys.executable, "-I", "-B", "-c", DRIVER, *self.args],
                                   env=self.env | {"TEST_DIE": "1"}, cwd=self.root, timeout=20)
            self.assertEqual(child.returncode, 127)
            self.assertEqual(sum(json.loads(line)["event"] == "launch"
                                 for line in self.trace.read_text().splitlines()), 1)
        self.assertEqual(self.launch(native=True), ["launch"])
        saved = self.root / ".local/state/dolphin-design/startup.json"
        self.assertNotIn("smb:", saved.read_text())
        self.binary.write_text(self.binary.read_text() + "\n# new package")
        self.assertEqual(self.launch(), ["version", "probe", "launch"])

    def test_optional_feature_does_not_disable_entire_layout(self):
        self.assertEqual(self.launch(TEST_PROBE="limited"), ["version", "probe", "launch"])

    def test_default_and_manager_open_this_pc(self):
        for args in ([], ["--new-window"]):
            for data in ("", str(self.root / "Custom data")):
                with self.subTest(args=args, data=data):
                    self.args = args
                    location = Path(data or self.root / ".local/share") / "dolphin/locations/Ce PC"
                    self.launch(expected_args=[*args, str(location)], XDG_DATA_HOME=data)
                    self.assertTrue(location.is_dir())

    def set_location(self, location):
        text = json.dumps({"startupLocation": location}, ensure_ascii=False)
        self.profile["dolphin-design.json"] = text
        (self.config / "dolphin-design.json").write_text(text)

    def test_startup_preferences(self):
        folder = self.root / "Projets partagés #1"
        folder.mkdir()
        for args in ([], ["--new-window"]):
            self.args = args
            for value, destination in (("home", [str(self.root)]), ("dolphin", []), (str(folder), [str(folder)])):
                with self.subTest(args=args, value=value):
                    self.set_location(value)
                    self.launch(expected_args=[*args, *destination])
        self.assertFalse((self.root / ".local/share/dolphin/locations").exists())

    def test_missing_folder_and_invalid_choices_fall_back_to_this_pc(self):
        self.args = []
        folder = self.root / "Removable"
        computer = self.root / ".local/share/dolphin/locations/Ce PC"
        for value in ("computer", None, [], {}, "unknown", "trash:/", "relative", "/bad\0path",
                      str(self.binary), str(folder)):
            with self.subTest(value=value):
                self.set_location(value)
                self.launch(expected_args=[str(computer)])
        self.assertFalse(folder.exists())
        folder.mkdir()
        self.launch(expected_args=[str(folder)])

    def test_explicit_destinations_and_other_modes_are_unchanged(self):
        self.set_location("home")
        for args in ([str(self.root)], ["--new-window", "Documents"], ["smb://test.invalid/share"],
                     ["trash:/"], ["--select", "file"], ["--daemon"], ["-session", "previous"]):
            with self.subTest(args=args):
                self.args = args
                self.launch()
        self.assertFalse((self.root / ".local/share/dolphin/locations").exists())

    def test_native_fallback_does_not_open_this_pc(self):
        self.set_location("home")
        self.args = []
        self.launch(native=True, TEST_PROBE="fail")
        (self.config / "dolphin-design-safe-mode").touch()
        self.args = ["--new-window"]
        self.launch(native=True)
        self.assertFalse((self.root / ".local/share/dolphin/locations").exists())

    def test_unavailable_this_pc_keeps_the_normal_launch(self):
        self.args = []
        location = self.root / ".local/share/dolphin/locations/Ce PC"
        location.parent.mkdir(parents=True)
        location.write_text("unchanged")
        self.launch()
        self.assertEqual(location.read_text(), "unchanged")
        location.unlink()
        location.symlink_to(self.root)
        self.launch()
        self.launch(XDG_DATA_HOME="relative")
        self.assertFalse((self.root / "relative").exists())

    def test_patch_series_change_and_rollback(self):
        self.assertEqual(self.launch(), ["version", "probe", "launch"])
        self.assertEqual(self.launch(), ["launch"])
        self.binary.write_text(self.binary.read_text() + "\n# patch upgrade")
        self.assertEqual(self.launch(TEST_VERSION="Dolphin 26.12.1"), ["version", "probe", "launch"])
        self.binary.write_text(self.binary.read_text() + "\n# new series")
        events = self.launch(native=True, TEST_VERSION="Qt 26.12.1\ndolphin 27.04.0")
        self.assertEqual(events, ["version", "launch"])
        self.assertFalse(self.cache.exists())
        self.assertEqual(self.launch(), ["version", "probe", "launch"])

    def test_missing_dependency_and_partial_loader_failure(self):
        library = self.root / "libQt6Pdf.so.6"
        library.unlink()
        self.assertEqual(self.launch(native=True), ["version", "launch"])
        library.write_text("test library")
        for reason in ("partial", "missing", "fail", "replaced"):
            with self.subTest(reason=reason):
                self.assertEqual(self.launch(native=True, TEST_PROBE=reason), ["version", "probe", "launch"])
                self.assertFalse(self.cache.exists())
        self.assertEqual(self.launch(), ["version", "probe", "launch"])

    def test_unknown_version_and_incomplete_manifest(self):
        self.assertEqual(self.launch(native=True, TEST_VERSION="Qt 26.12.0"), ["version", "launch"])
        data = json.loads(self.manifest.read_text())
        del data["libraries"]
        self.manifest.write_text(json.dumps(data))
        self.assertEqual(self.launch(native=True), ["launch"])
        self.manifest.write_text("{")
        self.assertEqual(self.launch(native=True), ["launch"])

    def test_modified_module_never_probed(self):
        self.launch()
        (self.module / "layout.so").write_text("broken")
        self.assertEqual(self.launch(native=True), ["launch"])
        self.assertFalse(self.cache.exists())

    def test_safe_mode_precedes_cached_success_and_version_checks(self):
        self.launch()
        marker = self.config / "dolphin-design-safe-mode"
        marker.write_text("saved preferences")
        self.assertEqual(self.launch(native=True), ["launch"])
        self.assertEqual(marker.read_text(), "saved preferences")


if __name__ == "__main__":
    unittest.main()
