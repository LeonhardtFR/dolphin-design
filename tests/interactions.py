"""Offscreen interaction test in an empty session. No access to live Dolphin."""

from pathlib import Path
import os
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview


def main():
    module, driver = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="dolphin-design-qa-") as directory:
        home = Path(directory)
        env = preview.make_profile(home)
        env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=directory, DOLPHIN_DESIGN_QA=directory,
                   DOLPHIN_DESIGN_LANGUAGE="en", LC_ALL="C", LANGUAGE="en")
        files = preview.samples(home)
        if os.getenv("DOLPHIN_QA_WINDOW") == "trash":
            trash = home / ".local/share/Trash"
            for name in ("files", "info"):
                (trash / name).mkdir(parents=True)
            (trash / "files/Demo.txt").write_text("Demo")
            (trash / "info/Demo.txt.trashinfo").write_text(
                f"[Trash Info]\nPath={home}/Demo.txt\nDeletionDate=2026-01-01T10:00:00\n")
            files = [home / "Documents", "trash:/"]
        elif os.getenv("DOLPHIN_QA_WINDOW") in ("motion", "drive-panel"):
            computer = home / ".local/share/dolphin/locations/Ce PC"
            computer.mkdir(parents=True)
            if os.getenv("DOLPHIN_QA_REDUCED"):
                (home / ".config/kdeglobals").write_text("[KDE]\nAnimationDurationFactor=0\n")
            if os.getenv("DOLPHIN_QA_DETAILS"):
                for letter, size in zip("ABC", (0, 1025, 1_500_000)):
                    with (home / "Documents" / f"Demo {letter}.txt").open("wb") as file:
                        file.truncate(size)
                # Only a folder with children gets Dolphin's expansion hit area.
                for folder in ("AppImages", "Applications"):
                    (home / "Documents" / folder / "Child").mkdir(parents=True)
            files = [computer, home / "Documents"]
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
