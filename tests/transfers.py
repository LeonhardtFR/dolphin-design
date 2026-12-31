"""Exercise the actual KIO jobs and indicator in isolated Dolphin windows."""

from pathlib import Path
import json
import os
import sys
import tempfile
import zipfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview
from resources.appearance import DEFAULTS


def exercise(module, driver, theme, language, reduced, option=None):
    print("Transfer test", theme, language, "reduced" if reduced else "animated", flush=True)
    with tempfile.TemporaryDirectory(prefix="dolphin-transfers-qa-") as directory:
        home = Path(directory)
        env = preview.make_profile(home, onyx=False)
        env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=directory, DOLPHIN_TRANSFERS_QA=directory,
                   DOLPHIN_DESIGN_LANGUAGE=language, LANGUAGE=language, LC_ALL="C.UTF-8")
        config = home / ".config/dolphinrc"
        config.write_text(config.read_text().replace("DolphinGraphiteV3", theme))
        if option:
            env["DOLPHIN_TRANSFERS_PREFERENCE"] = option
            data = dict(DEFAULTS, format="dolphin-design-2",
                        transferPosition=option if option in ("top", "hidden") else "bottom",
                        transferTransparency={"top": 0, "unpinned": 12}.get(option, 5),
                        transferPinned=option != "unpinned", transferAutoFold=option == "fold")
            (home / ".config/dolphin-design.json").write_text(json.dumps(data))
        if reduced:
            (home / ".config/kdeglobals").write_text("[KDE]\nAnimationDurationFactor=0\n")
        source, target = home / "Source", home / "Destination"
        (source / "Album" / "Nested").mkdir(parents=True)
        target.mkdir()
        (source / "Album" / "Nested" / "Photo.txt").write_bytes(b"Nested payload")
        (source / "Paste.txt").write_bytes(b"Clipboard payload")
        (source / "Copy.txt").write_bytes(b"Copy payload")
        (source / "Move.txt").write_bytes(b"Move payload")
        (source / "Cancel.txt").write_bytes(b"Cancel payload")
        if option == "archive":
            with zipfile.ZipFile(source / "Sample.zip", "w", zipfile.ZIP_DEFLATED) as archive:
                archive.writestr("Entry.txt", b"Archive payload")
        # runtime.overlay chooses the translation file in this process,
        # before preview starts Dolphin with its own isolated environment.
        with patch.dict(os.environ, DOLPHIN_DESIGN_LANGUAGE=language):
            status = preview.start(home, module, env, [target], driver=driver)
        if status or not (home / ".success").is_file():
            raise SystemExit(f"Transfer test failed for {theme} (Dolphin status {status})")
        if option:
            name = "Sample.zip" if option == "archive" else "Copy.txt"
            assert (target / name).read_bytes() == (source / name).read_bytes()
            return
        for path in ("Paste.txt", "Copy.txt", "Album/Nested/Photo.txt"):
            assert (source / path).read_bytes() == (target / path).read_bytes()
        assert (target / "Move.txt").read_bytes() == b"Move payload"
        assert not (source / "Move.txt").exists()
        assert (source / "Cancel.txt").read_bytes() == b"Cancel payload"
        assert not (target / "Cancel.txt").exists()


if __name__ == "__main__":
    module, driver = map(Path, sys.argv[1:])
    for theme, language, reduced in [("DolphinExplorer11", "fr", False), ("DolphinGraphiteV3", "en", False),
                                      ("DolphinArdoise", "fr", True), ("DolphinPorcelaine", "en", True)]:
        exercise(module, driver, theme, language, reduced)

    for mode in ("top", "hidden", "unpinned", "fold", "archive"):
        exercise(module, driver, "DolphinExplorer11", "fr", True, mode)
