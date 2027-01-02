"""Install and customize from the actual manager, in a disposable profile only."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main(build, test, manager):
    if os.geteuid() == 0:
        return 77
    with tempfile.TemporaryDirectory(prefix="manager-editor-qa-") as directory:
        root = Path(directory)
        home = root / "Home"
        for path in (".config", ".local/share", ".local/state", ".cache"):
            (home / path).mkdir(parents=True)
        env = dict(os.environ, HOME=str(home), XDG_CONFIG_HOME=str(home / ".config"),
                   XDG_DATA_HOME=str(home / ".local/share"), XDG_STATE_HOME=str(home / ".local/state"),
                   XDG_RUNTIME_DIR=directory, XDG_CACHE_HOME=str(home / ".cache"),
                   XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6", KDE_FULL_SESSION="true",
                   XDG_SESSION_TYPE="wayland", QT_QPA_PLATFORM="offscreen", LC_ALL="C.UTF-8",
                   DOLPHIN_MANAGER_EDITOR_QA=directory, DOLPHIN_DESIGN_TERMINAL="1",
                   DBUS_SESSION_BUS_ADDRESS=f"unix:path={directory}/absent")
        kit = root / "Kit"
        res = kit / "resources"
        shutil.copytree("resources", res, symlinks=True,
                        ignore=shutil.ignore_patterns("*.so", "__pycache__", "compatibility.json", "dolphin-design-manager"))
        for name in ("layout.so", "folder-icons.so"):
            shutil.copy2(build / name, res / "module")
        shutil.copy2(manager, res / "dolphin-design-manager")
        shutil.copy2("installer.py", kit)
        if Path("docs/2.13.5").is_dir():
            shutil.copytree("docs/2.13.5", kit / "docs/2.13.5")
        subprocess.run([sys.executable, "-B", res / "module/runtime.py", "--manifest", res],
                       check=True, env=env, timeout=30)
        for lang in ("fr", "en"):
            env["DOLPHIN_DESIGN_LANGUAGE"] = lang
            target = kit if lang == "fr" else home / ".local/share/dolphin-design-kit"
            subprocess.run([test, sys.executable, target / "installer.py", lang, "normal"],
                           cwd=home, env=env, check=True, timeout=40)
            state = json.loads((home / ".config/dolphin-design.json").read_text())
            assert state["startupLocation"] == "home"
            assert state["basketShortcut"] == ("Alt+B" if lang == "fr" else "Shift+Space")
            assert state["iconStyle"] == ("minimal" if lang == "fr" else "fluent")
            assert state["transferPinned"] is True and state["transferPosition"] == "bottom"
            assert state["transferAutoFold"] is True and state["fxFolder"] is False
            assert state["selectionBubble"] is True and state["clipboardFeedback"] is False
            assert state["removalFeedback"] is False
            assert state["quickActionColors"] is (lang == "fr")
            assert state["tools"][:2] == ["cut", "new"]
            assert state["padding"] == 4 and state["density"] == "compact"
            report = json.loads(subprocess.check_output([sys.executable, "-B", target / "installer.py", "diagnose"],
                                                        env=env, timeout=15))
            assert report["theme"] == ("onyx" if lang == "fr" else "slate")
            assert report["preferences"]["updates"] == "manual" and not report["damaged"]
            gallery = home / ".local/share/dolphin-design-kit/docs" / report["version"]
            if (kit / "docs" / report["version"]).is_dir():
                assert {p.name for p in gallery.iterdir()} == {
                    f"{theme}-{language}.png" for theme in ("graphite", "slate", "porcelain", "onyx")
                    for language in ("fr", "en")}
                assert all(p.read_bytes() == (kit / "docs" / report["version"] / p.name).read_bytes()
                           for p in gallery.iterdir())
        return 0


if __name__ == "__main__":
    sys.exit(main(*map(Path, sys.argv[1:])))
