"""Install into a disposable KDE profile, exercise the wrapper and restore the profile."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(*args, **env):
    return subprocess.check_output(args, env={**os.environ, **env}, text=True, timeout=30)


def main(root, build):
    if not __debug__:
        raise RuntimeError("Run profile tests with Python assertions enabled.")
    if os.geteuid() == 0:
        return 77
    project = Path.cwd()
    home = root / "test profile"
    config = home / "config"
    config.mkdir(parents=True)
    os.environ.update(HOME=str(home), XDG_CONFIG_HOME=str(config), XDG_RUNTIME_DIR=str(root),
                      XDG_CACHE_HOME=str(home / "cache"), XDG_DATA_HOME=str(home / "data"),
                      XDG_STATE_HOME=str(home / "state"), DOLPHIN_DESIGN_TERMINAL="1",
                      QT_QPA_PLATFORM="offscreen", DBUS_SESSION_BUS_ADDRESS=f"unix:path={root}/absent")
    kit = root / "kit"
    payload = kit / "resources"
    shutil.copytree(project / "resources", payload, symlinks=True,
                    ignore=shutil.ignore_patterns("*.so", "__pycache__", "compatibility.json"))
    for name in ("layout.so", "folder-icons.so"):
        shutil.copy2(build / name, payload / "module")
    script = shutil.copy2(project / "installer.py", kit)
    run(sys.executable, payload / "module/runtime.py", "--manifest", payload)
    # Simulate a different package revision within the same Dolphin release.
    manifest = payload / "compatibility.json"
    data = json.loads(manifest.read_text())
    data["libraries"]["dolphin"] = "0" * 64
    manifest.write_text(json.dumps(data))
    (config / "dolphinrc").write_text("[UiSettings]\nColorScheme=BreezeDark\n[IconsMode]\nMaximumTextLines=4\n"
                                      "IconSize=68\n[General]\nHomeUrl=/original\nRememberOpenedTabs=true\n"
                                      "ConfirmClosingMultipleTabs=true\n[Icons]\nTheme=breeze\n"
                                      "[PreviewSettings]\nPlugins=gsthumbnail,imagethumbnail\n")
    (config / "dolphin-favoris.ini").write_text("[General]\npaths=demo\n")
    (config / "dolphin-lecteurs.ini").write_text("[Ouverture]\n")
    sections = config / "dolphin-sections.ini"
    sections.write_text("[Replie]\nfavoris=true\n")
    assert "installé" in run(sys.executable, script, "install", DOLPHIN_DESIGN_LANGUAGE="fr")
    for old, new in (("favoris", "favorites"), ("lecteurs", "drives")):
        assert (config / f"dolphin-{old}.ini").read_bytes() == (config / f"dolphin-{new}.ini").read_bytes()
    assert "favoris=true" in sections.read_text()
    applications = home / "data/applications"
    desktop = applications / "org.kde.dolphin.desktop"
    for action in ("safe", "enable"):
        assert f'installer.py" {action}' in (applications / f"dolphin-design-{action}.desktop").read_text()
    for setting in ("IconSize=68", "HomeUrl=/original", "RememberOpenedTabs=true", "ConfirmClosingMultipleTabs=true"):
        assert setting in (config / "dolphinrc").read_text()
    desktop.write_text(desktop.read_text().replace("[Desktop Entry]", "[Desktop Entry]\nX-Custom=keep", 1))
    marker = config / "dolphin-design-safe-mode"
    run(sys.executable, script, "safe")
    assert marker.is_file()
    assert "ColorScheme=BreezeDark" in (config / "dolphinrc").read_text()
    assert "Theme=breeze" in (config / "dolphinrc").read_text()
    # An upgrade must not undo changes made in Dolphin between installations.
    preferences = "[Sidebar]\nexpanded=false\n[Replie]\nfavoris=true\n"
    sections.write_text(preferences)
    drives = config / "dolphin-drives.ini"
    groups = "[CollapsedGroups]\ninternal=true\nnetwork=false\nusb=true\n"
    drives.write_text(groups)
    assert "MaximumTextLines=4" in (config / "dolphinrc").read_text()
    assert "Plugins=gsthumbnail,imagethumbnail" in (config / "dolphinrc").read_text()
    before = (config / "dolphinrc").read_bytes()
    run(sys.executable, script, "install")
    assert marker.is_file()
    assert before == (config / "dolphinrc").read_bytes()
    assert sections.read_text() == preferences and drives.read_text() == groups
    run(sys.executable, script, "enable")
    assert not marker.exists()
    assert "ColorScheme=DolphinGraphiteV3" in (config / "dolphinrc").read_text()
    assert "Theme=DolphinColorIcons" in (config / "dolphinrc").read_text()
    wrapper = home / ".local/bin/dolphin"
    # Force the launcher to revalidate the simulated update outside the installer.
    (home / "cache/dolphin-design/runtime.json").unlink(missing_ok=True)
    assert "DOLPHIN_DESIGN_OK" in run(wrapper, "--new-window", home, DOLPHIN_DESIGN_PROBE="1")
    assert "removed" in run(sys.executable, home / "data/dolphin-design-kit/installer.py",
                            "uninstall", DOLPHIN_DESIGN_LANGUAGE="en")
    assert not wrapper.exists()
    assert "X-Custom=keep" in desktop.read_text() and str(wrapper) not in desktop.read_text()
    assert any((home / "state/dolphin-design/backups").glob("*/edits/application"))
    assert not (applications / "dolphin-design-safe.desktop").exists()
    assert not (applications / "dolphin-design-enable.desktop").exists()
    assert "ColorScheme=BreezeDark" in (config / "dolphinrc").read_text()
    return 0


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        sys.exit(main(Path(tmp), Path(sys.argv[1])))
