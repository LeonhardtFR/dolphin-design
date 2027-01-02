"""Offscreen interaction test in an empty session. No access to live Dolphin."""

from pathlib import Path
import os
import json
import sys
import shutil
import subprocess
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview


def locally_bound_items(module):
    # Independent of the renderer under test. Some distributions link
    # Dolphin's internal calls locally. A missing hook in our own code must
    # still fail on builds which expose the corresponding relocations.
    if not shutil.which("readelf"):
        return False
    runtime = preview.runtime
    libs = runtime.dependencies(runtime.executable(), module)
    private = next((path for name, path in libs.items() if name.startswith("libdolphinprivate.")), None)
    if not private:
        return False
    relocs = subprocess.check_output(["readelf", "-rW", private], timeout=10)
    return bool(relocs) and not any(symbol in relocs for symbol in
                                    (b"KItemListView14setStyleOption", b"KStandardItemListWidget8roleText",
                                     b"KStandardItemListWidget5paint"))


def main():
    module, driver = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="dolphin-design-qa-") as directory:
        home = Path(directory)
        env = preview.make_profile(home, onyx=False)
        env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=directory, DOLPHIN_DESIGN_QA=directory,
                   DOLPHIN_DESIGN_LANGUAGE="en", LC_ALL="C", LANGUAGE="en")
        env.pop("DOLPHIN_QA_NATIVE_ITEMS", None)
        if os.getenv("DOLPHIN_QA_WINDOW") in ("motion", "icons") and locally_bound_items(module):
            print("Local binding detected. Checking native file rendering.", flush=True)
            env["DOLPHIN_QA_NATIVE_ITEMS"] = "1"
        files = preview.samples(home)
        if os.getenv("DOLPHIN_QA_WINDOW") == "trash":
            trash = home / ".local/share/Trash"
            for name in ("files", "info"):
                (trash / name).mkdir(parents=True)
            (trash / "files/Demo.txt").write_text("Demo")
            (trash / "info/Demo.txt.trashinfo").write_text(
                f"[Trash Info]\nPath={home}/Demo.txt\nDeletionDate=2026-01-01T10:00:00\n")
            files = [home / "Documents", "trash:/"]
        elif os.getenv("DOLPHIN_QA_WINDOW") == "basket-keys":
            folder = home / "Documents"
            files = [folder]
            (folder / "Folder").mkdir()
            (folder / "Notes.txt").write_text("Sample")
            if os.getenv("DOLPHIN_QA_CUSTOM_CHORD"):
                (home / ".config/dolphin-design.json").write_text(json.dumps({
                    "format":"dolphin-design-2", "basketShortcut":"Ctrl+Shift+K",
                    "density":"auto", "padding":0, "accent":"", "tabs":True, "recents":True,
                    "search":True, "pdf":True, "images":True, "folderColors":True, "durations":True, "swipe":True, "animations":True}))
        elif os.getenv("DOLPHIN_QA_WINDOW") in ("motion", "drive-panel", "compatibility", "basket", "flow"):
            computer = home / ".local/share/dolphin/locations/Ce PC"
            computer.mkdir(parents=True)
            if os.getenv("DOLPHIN_QA_REDUCED"):
                (home / ".config/kdeglobals").write_text("[KDE]\nAnimationDurationFactor=0\n")
            if os.getenv("DOLPHIN_QA_WINDOW") == "flow":
                with (home / ".config/user-dirs.dirs").open("a") as out:
                    out.write('XDG_DOWNLOAD_DIR="$HOME/Documents"\n')
            if os.getenv("DOLPHIN_QA_DETAILS"):
                for letter, size in zip("ABC", (0, 1025, 1_500_000)):
                    with (home / "Documents" / f"Demo {letter}.txt").open("wb") as file:
                        file.truncate(size)
                # Only a folder with children gets Dolphin's expansion hit area.
                for folder in ("AppImages", "Applications"):
                    (home / "Documents" / folder / "Child").mkdir(parents=True)
            files = [computer, home / "Documents"]
            if os.getenv("DOLPHIN_QA_NAVIGATION"):
                downloads = home / "Downloads"
                downloads.mkdir()
                with (home / ".config/user-dirs.dirs").open("a") as out:
                    out.write('XDG_DOWNLOAD_DIR="$HOME/Downloads"\n')
                for i in range(1200):
                    (downloads / f"Sample {i}.txt").write_text("Example")
                (home / "Images/Graphite.png").unlink(missing_ok=True)
            if picker := os.getenv("DOLPHIN_QA_KDE_PICKER"):
                (home / "Folders/Project").mkdir(parents=True)
                (home / ".config/kservicemenurc").write_text(
                    f"[Show]\nsetfoldericonitemaction={picker}\n")
                files = [computer, home / "Folders"]
        else:
            for i in range(4):
                path = home / f"Album {i}"
                path.mkdir()
                files.insert(0, path)
        code = preview.start(home, module, env, files, driver=driver)
        if code or not (home / ".success").is_file():
            raise SystemExit(f"Interaction test failed (Dolphin status {code})")


if __name__ == "__main__":
    main()
