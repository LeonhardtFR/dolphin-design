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
    os.environ.update(XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6", KDE_FULL_SESSION="true",
                      XDG_SESSION_TYPE="wayland", HOME=str(home), XDG_CONFIG_HOME=str(config), XDG_RUNTIME_DIR=str(root),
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
    report = json.loads(run(sys.executable, script, "diagnose"))
    assert report["stage"] == "ready" and not report["installed"]
    assert "installé" in run(sys.executable, script, "install", "--theme", "slate", DOLPHIN_DESIGN_LANGUAGE="fr")
    assert "ColorScheme=DolphinArdoise" in (config / "dolphinrc").read_text()
    state = home / "state/dolphin-design/installation/etat.json"
    data = json.loads(state.read_text())
    assert data["version"] == "2.12.0"
    # Model a previous installation without having to distribute a second binary.
    data["version"] = "2.4.4"
    state.write_text(json.dumps(data))
    original = state.read_bytes(), (config / "dolphinrc").read_bytes()
    fault = ("import sys;sys.path.insert(0,sys.argv[1]);import installer as i;"
             "i.verify_installed=lambda _:(_ for _ in ()).throw(RuntimeError('test fault'));"
             "sys.argv=['installer.py','install'];sys.exit(i.main())")
    failed = subprocess.run([sys.executable, "-B", "-c", fault, kit], capture_output=True, timeout=30)
    assert failed.returncode and b"test fault" in failed.stderr
    assert (state.read_bytes(), (config / "dolphinrc").read_bytes()) == original
    assert not (home / "state/dolphin-design/transaction").exists()
    run(sys.executable, script, "install")
    assert json.loads(run(sys.executable, script, "diagnose"))["previous"] == "2.4.4"
    backup = state.parent / "previous/module/layout.so"
    contents = backup.read_bytes()
    backup.write_bytes(b"damaged")
    assert subprocess.run([sys.executable, script, "rollback"], capture_output=True, timeout=30).returncode
    assert json.loads(state.read_text())["version"] == "2.12.0"
    backup.write_bytes(contents)
    run(sys.executable, script, "rollback")
    assert json.loads(state.read_text())["version"] == "2.4.4"
    assert (config / "dolphinrc").read_bytes() == original[1]
    run(sys.executable, script, "install")
    for old, new in (("favoris", "favorites"), ("lecteurs", "drives")):
        assert (config / f"dolphin-{old}.ini").read_bytes() == (config / f"dolphin-{new}.ini").read_bytes()
    assert "favoris=true" in sections.read_text()
    applications = home / "data/applications"
    desktop = applications / "org.kde.dolphin.desktop"
    assert [p.name for p in applications.glob("dolphin-design-*.desktop")
            if "NoDisplay=true" not in p.read_text()] == ["dolphin-design-installer.desktop"]
    for action in ("safe", "enable"):
        assert f'installer.py" {action}' in (applications / f"dolphin-design-{action}.desktop").read_text()
    for setting in ("IconSize=68", "HomeUrl=/original", "RememberOpenedTabs=true", "ConfirmClosingMultipleTabs=true"):
        assert setting in (config / "dolphinrc").read_text()
    desktop.write_text(desktop.read_text().replace("[Desktop Entry]", "[Desktop Entry]\nX-Custom=keep", 1))
    marker = config / "dolphin-design-safe-mode"
    run(sys.executable, script, "safe", XDG_CURRENT_DESKTOP="GNOME")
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
    assert "ColorScheme=DolphinArdoise" in (config / "dolphinrc").read_text()
    assert "Theme=DolphinColorIcons" in (config / "dolphinrc").read_text()
    wrapper = home / ".local/bin/dolphin"
    # Force the launcher to revalidate the simulated update outside the installer.
    (home / "cache/dolphin-design/runtime.json").unlink(missing_ok=True)
    assert "DOLPHIN_DESIGN_OK" in run(wrapper, "--new-window", home, DOLPHIN_DESIGN_PROBE="1")
    # The installed manager can restore from a named point, even after uninstalling.
    control = [sys.executable, "-B", home / "data/dolphin-design-kit/installer.py"]
    def op(*args):
        return run(*control, *args)
    def reject(*args):
        failed = subprocess.run([*control, *args], capture_output=True, timeout=30)
        assert failed.returncode, args
    def status():
        return json.loads(op("diagnose"))
    op("preferences", "--retention", "1", "--channel", "beta", "--reduced", "yes", "--follow", "no")
    assert status()["preferences"] == dict(retention=1, channel="beta", reduced=True, follow=False,
                                             updates="manual", frequency="weekly")
    auto = config / "autostart/dolphin-design-updates.desktop"
    assert not auto.exists()
    if shutil.which("notify-send") or shutil.which("kdialog"):
        op("preferences", "--updates", "notify", "--frequency", "daily")
        assert "OnlyShowIn=KDE;" in auto.read_text() and status()["preferences"]["frequency"] == "daily"
        if shutil.which("openssl"):
            op("preferences", "--updates", "auto", "--frequency", "weekly")
            assert status()["preferences"]["updates"] == "auto"
        op("preferences", "--updates", "manual")
        assert not auto.exists()
    design = config / "dolphin-design.json"
    design.write_text('{"density":"compact"}')
    op("backup", "--name", "My design", "--pinned")
    point = status()["backups"][0]
    assert point["pinned"] and point["name"] == "My design" and point["theme"] == "slate"
    key = point["id"]
    op("verify-backup", "--id", key)
    op("theme", "--theme", "onyx")
    assert status()["theme"] == "onyx"
    op("theme", "--theme", "explorer")  # CLI alias from earlier installations
    assert status()["theme"] == "onyx"
    design.write_text('{"density":"auto"}')
    bad = home / "state/dolphin-design/snapshots" / key / "design"
    original_bytes = bad.read_bytes()
    bad.write_text("invalid")
    reject("restore", "--id", key)
    assert status()["theme"] == "onyx"
    bad.write_bytes(original_bytes)
    op("restore", "--id", key)
    assert status()["theme"] == "slate" and design.read_bytes() == original_bytes
    assert len(status()["backups"]) == 2
    op("safe")
    op("theme", "--theme", "porcelain")
    assert "BreezeDark" in (config / "dolphinrc").read_text()
    op("enable")
    assert status()["theme"] == "porcelain"
    module = home / "data/dolphin/appearance/design-installe/layout.so"
    module.write_bytes(b"damaged")
    assert "module" in status()["damaged"]
    reject("install")
    op("repair")
    assert not status()["damaged"] and module.read_bytes() == (payload / "module/layout.so").read_bytes()
    assert "removed" in run(sys.executable, home / "data/dolphin-design-kit/installer.py",
                            "uninstall", DOLPHIN_DESIGN_LANGUAGE="en", XDG_CURRENT_DESKTOP="GNOME")
    assert not wrapper.exists()
    assert "X-Custom=keep" in desktop.read_text() and str(wrapper) not in desktop.read_text()
    assert any((home / "state/dolphin-design/backups").glob("*/edits/application"))
    assert not (applications / "dolphin-design-safe.desktop").exists()
    assert not (applications / "dolphin-design-enable.desktop").exists()
    assert "ColorScheme=BreezeDark" in (config / "dolphinrc").read_text()
    op("restore", "--id", key)
    assert wrapper.is_file() and status()["theme"] == "slate"
    workspaces = home / "state/dolphin-design/workspaces.json"
    workspaces.write_text('{"Demo":{}}')
    op("uninstall")
    assert workspaces.is_file()
    reject("purge", "--confirm", "no")
    assert workspaces.is_file()
    assert (home / "data/dolphin-design-kit").is_dir()
    op("purge", "--confirm", "SUPPRIMER")
    assert not workspaces.exists()
    assert not (home / "data/dolphin-design-kit").exists()
    assert not (home / "state/dolphin-design/snapshots").exists()
    assert "HomeUrl=/original" in (config / "dolphinrc").read_text()
    assert "BreezeDark" in (config / "dolphinrc").read_text()
    assert not design.exists()
    return 0


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        sys.exit(main(Path(tmp), Path(sys.argv[1])))
