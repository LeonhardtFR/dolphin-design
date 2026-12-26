#!/usr/bin/env python3
"""Install, check or remove Dolphin Design for the current user."""

import argparse
from contextlib import contextmanager
from errno import ENODATA
import fcntl
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from resources.module import runtime

ROOT = Path(__file__).resolve().parent
PAYLOAD = ROOT / "resources"
HOME = Path.home()
DATA = Path(os.environ.get("XDG_DATA_HOME") or HOME / ".local/share")
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME") or HOME / ".config")
STATE = Path(os.environ.get("XDG_STATE_HOME") or HOME / ".local/state") / "dolphin-design"
KIT = DATA / "dolphin-design-kit"
RECORD = STATE / "installation"
JOURNAL = STATE / "transaction"
VIEW = DATA / "dolphin/view_properties/global"
VIEW_ATTR = "user.kde.fm.viewproperties#1"
LAUNCHER = HOME / ".local/bin/dolphin"
APPLICATIONS = DATA / "applications"
# Keep the original backup keys, theme IDs and menu entry IDs for in-place upgrades.
CONTROLS = {
    "installer": ("Install Dolphin Design", "preferences-desktop-theme", "install"),
    "desinstaller": ("Uninstall Dolphin Design", "edit-undo", "uninstall"),
}
ASSETS = {
    "lanceur": (LAUNCHER, PAYLOAD / "dolphin"),
    "module": (DATA / "dolphin/appearance/design-installe", PAYLOAD / "module"),
    "icones": (DATA / "icons/DolphinColorIcons", PAYLOAD / "DolphinColorIcons"),
    "graphite": (DATA / "color-schemes/DolphinGraphiteV3.colors", PAYLOAD / "DolphinGraphiteV3.colors"),
    "ardoise": (DATA / "color-schemes/DolphinArdoise.colors", PAYLOAD / "DolphinSlate.colors"),
    "porcelaine": (DATA / "color-schemes/DolphinPorcelaine.colors", PAYLOAD / "DolphinPorcelain.colors"),
}
TARGETS = {name: destination for name, (destination, _) in ASSETS.items()}
TARGETS.update(
    config=CONFIG / "dolphinrc", sections=CONFIG / "dolphin-sections.ini", installation=RECORD,
    application=APPLICATIONS / "org.kde.dolphin.desktop", kit=KIT,
)
TARGETS.update({name: APPLICATIONS / f"dolphin-design-{name}.desktop" for name in CONTROLS})
LEGACY_TARGETS = TARGETS.copy()
PREFERENCES = {"favorites": "favoris", "drives": "lecteurs"}
TARGETS.update({name: CONFIG / f"dolphin-{name}.ini" for name in PREFERENCES})
MISSING = "__DOLPHIN_DESIGN_ABSENT_a4f9665d__"
SCHEMES = {"DolphinGraphite", "DolphinGraphiteV3", "DolphinArdoise", "DolphinPorcelaine"}


def exists(path):
    return path.exists() or path.is_symlink()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


FRENCH = read_json(PAYLOAD / "i18n/fr.json")


def tr(text):
    return FRENCH.get(text, text) if runtime.language() == "fr" else text


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def copy(source, destination):
    if source.is_dir() and not source.is_symlink():
        shutil.copytree(source, destination, symlinks=True)
    else:
        shutil.copy2(source, destination, follow_symlinks=False)


def replace(destination, source=None):
    if source is None and not exists(destination):
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".dolphin-design-", dir=destination.parent) as temp:
        stage = Path(temp)
        if source is not None:
            copy(source, stage / "new")
        if exists(destination):
            destination.rename(stage / "old")
        if source is not None:
            try:
                (stage / "new").rename(destination)
            except BaseException:
                if exists(stage / "old"):
                    (stage / "old").rename(destination)
                raise


def signature(path):
    if not exists(path):
        return None
    if path.is_symlink():
        return {"lien": os.readlink(path)}
    if path.is_file():
        return {"sha256": runtime.digest(path), "mode": stat.S_IMODE(path.stat().st_mode)}
    return {str(child.relative_to(path)): signature(child)
            for child in sorted(path.rglob("*")) if child.is_symlink() or child.is_file()}


def get_view():
    try:
        return os.getxattr(VIEW, VIEW_ATTR).decode("utf-8")
    except FileNotFoundError:
        return None
    except OSError as error:
        if error.errno == ENODATA:
            return None
        raise


def set_view(value):
    if value is not None:
        VIEW.mkdir(parents=True, exist_ok=True)
        os.setxattr(VIEW, VIEW_ATTR, value.encode("utf-8"))
    elif get_view() is not None:
        os.removexattr(VIEW, VIEW_ATTR)


def recover():
    if not JOURNAL.exists():
        return
    marker = JOURNAL / "pret.json"
    if marker.is_file():
        previous = read_json(marker)
        if previous["destinations"] not in (
                {key: str(path) for key, path in targets.items()} for targets in (TARGETS, LEGACY_TARGETS)):
            raise RuntimeError(tr("The same KDE profile is required to recover a previous transaction."))
        for name, target in reversed(list(TARGETS.items())):
            if name not in previous["destinations"]:
                continue
            snapshot = JOURNAL / name
            replace(target, snapshot if exists(snapshot) else None)
        set_view(previous["vue"])
    shutil.rmtree(JOURNAL)


@contextmanager
def transaction():
    JOURNAL.mkdir(mode=0o700)
    try:
        for name, path in TARGETS.items():
            if exists(path):
                copy(path, JOURNAL / name)
        write_json(JOURNAL / "preparation.json", {
            "destinations": {key: str(path) for key, path in TARGETS.items()}, "vue": get_view()
        })
        (JOURNAL / "preparation.json").rename(JOURNAL / "pret.json")
        yield
    except BaseException:
        recover()
        raise
    else:
        (JOURNAL / "pret.json").unlink()
        shutil.rmtree(JOURNAL)


def config_args(command, file, groups, key):
    return [command, "--file", str(file),
            *(argument for group in groups for argument in ("--group", group)), "--key", key]


def read_setting(file, groups, key):
    if not file.exists():
        return None
    value = subprocess.check_output(
        config_args("kreadconfig6", file, groups, key) + ["--default", MISSING], text=True
    ).removesuffix("\n")
    return None if value == MISSING else value


def write_setting(file, groups, key, value):
    tail = ["--delete", ""] if value is None else [value]
    subprocess.run(config_args("kwriteconfig6", file, groups, key) + tail, check=True)


def edit_config(entries, restore=False):
    target = TARGETS["config"]
    if target.is_symlink():
        raise RuntimeError(tr("Settings file is a symlink. Profile unchanged.") + " " + str(target))
    with tempfile.TemporaryDirectory(prefix="settings-", dir=STATE) as folder:
        staged = Path(folder) / "dolphinrc"
        if target.is_file():
            shutil.copy2(target, staged)
        for groups, key, baseline, installed in entries:
            current = read_setting(staged, groups, key)
            if restore:
                managed = current == installed or (groups == ["UiSettings"] and current in SCHEMES)
                if managed and current != baseline:
                    write_setting(staged, groups, key, baseline)
            elif current != installed:
                write_setting(staged, groups, key, installed)
        if staged.exists() and (not target.exists() or target.read_bytes() != staged.read_bytes()):
            replace(target, staged)


def validate_runtime():
    manifest = PAYLOAD / "compatibility.json"
    if not manifest.is_file():
        raise RuntimeError(tr("Build the modules with ./build.sh first."))
    for tool in ("kreadconfig6", "kwriteconfig6", "ldd"):
        if not shutil.which(tool):
            raise RuntimeError(tr("Missing command") + " — " + tool)
    try:
        binary = runtime.executable()
        return binary, runtime.validate(binary, PAYLOAD / "module", read_json(manifest), force=True)
    except runtime.ERRORS as error:
        raise RuntimeError(tr("Compatibility check failed. Rebuild with ./build.sh.") + " " + str(error)) from error


def system_desktop():
    for folder in (os.getenv("XDG_DATA_DIRS") or "/usr/local/share:/usr/share").split(":"):
        file = Path(folder) / "applications/org.kde.dolphin.desktop"
        if file.is_absolute() and file.is_file():
            return file
    raise RuntimeError(tr("Dolphin desktop entry not found."))


def desktop_argument(path):
    value = str(path).replace("%", "%%")
    for character in ('\\', '"', '`', '$'):
        value = value.replace(character, '\\' + character)
    return '"' + value.replace('\\', '\\\\') + '"'


def set_desktop_launcher(stage):
    destination = TARGETS["application"]
    source = destination if destination.is_file() else system_desktop()
    lines = source.read_text(encoding="utf-8").splitlines()
    start = lines.index("[Desktop Entry]") + 1
    end = next((i for i in range(start, len(lines)) if lines[i].startswith("[")), len(lines))
    main = [line for line in lines[start:end] if not line.startswith(("Exec=", "DBusActivatable="))]
    main += [f"Exec={desktop_argument(LAUNCHER)} %u", "DBusActivatable=false"]
    stage.write_text("\n".join(lines[:start] + main + lines[end:]) + "\n", encoding="utf-8")
    replace(destination, stage)


def register_controls():
    if ROOT != KIT.resolve():
        with tempfile.TemporaryDirectory(prefix="kit-", dir=STATE) as folder:
            stage = Path(folder)
            copy(ROOT / "installer.py", stage / "installer.py")
            copy(PAYLOAD, stage / "resources")
            replace(KIT, stage)

    script = desktop_argument(KIT / "installer.py")
    with tempfile.TemporaryDirectory(prefix="launchers-", dir=STATE) as temp:
        for name, (title, icon, command) in CONTROLS.items():
            destination = TARGETS[name]
            path = Path(temp) / destination.name
            path.write_text("[Desktop Entry]\nType=Application\n"
                            f"Name={title}\nName[fr]={FRENCH[title]}\nIcon={icon}\nExec=python3 {script} {command}\n"
                            "Terminal=false\nCategories=Settings;DesktopSettings;\n", encoding="utf-8")
            path.chmod(0o755)
            replace(destination, path)


def install():
    binary, paths = validate_runtime()
    current_state = RECORD / "etat.json"
    view = (PAYLOAD / "global-view").read_text(encoding="utf-8")
    with transaction(), tempfile.TemporaryDirectory(prefix="installation-", dir=STATE) as temp:
        stage = Path(temp)
        saved = stage / "installation"
        if current_state.is_file():
            copy(RECORD, saved)
            previous = read_json(saved / "etat.json")
            # Earlier kits overrode the native thumbnail plugin list. Give
            # ownership back to Dolphin, retaining any later user edits.
            legacy_previews = [entry for entry in previous["reglages"]
                               if entry[:2] == [["PreviewSettings"], "Plugins"]]
            if legacy_previews:
                edit_config(legacy_previews, restore=True)
                previous["reglages"] = [entry for entry in previous["reglages"]
                                        if entry not in legacy_previews]
        else:
            original_keys = []
            config = TARGETS["config"]
            for entry in read_json(PAYLOAD / "profile.json")["settings"]:
                groups, key = entry["groups"], entry["key"]
                original = read_setting(config, groups, key)
                value = str(HOME) if entry["value"] == "{home}" else entry["value"]
                original_keys.append([groups, key, original, value])
            saved.mkdir(mode=0o700)
            originals = saved / "originaux"
            originals.mkdir(mode=0o700)
            for name, (destination, _) in ASSETS.items():
                if exists(destination):
                    copy(destination, originals / name)
            if exists(TARGETS["application"]):
                copy(TARGETS["application"], originals / "application")
            previous = {"reglages": original_keys, "vue": get_view()}
        copy(ASSETS["module"][1], stage / "module")
        copy(PAYLOAD / "compatibility.json", stage / "module/compatibility.json")
        copy(PAYLOAD / "i18n/fr.json", stage / "module/fr.json")
        for name, old in PREFERENCES.items():
            source = CONFIG / f"dolphin-{old}.ini"
            if not exists(TARGETS[name]) and source.is_file() and not source.is_symlink():
                replace(TARGETS[name], source)
        for name, (destination, source) in ASSETS.items():
            if name != "lanceur":
                replace(destination, stage / "module" if name == "module" else source)
        if not current_state.is_file():
            edit_config(original_keys)
            set_view(view)
            previous["vue_installee"] = view
        if not exists(TARGETS["sections"]):
            replace(TARGETS["sections"], PAYLOAD / "dolphin-sections.ini")
        replace(LAUNCHER, ASSETS["lanceur"][1])
        set_desktop_launcher(stage / "dolphin.desktop")
        previous["fichiers"] = {name: signature(TARGETS[name]) for name in (*ASSETS, "application")}
        write_json(saved / "etat.json", previous)
        replace(RECORD, saved)
        register_controls()
    runtime.remember(binary, TARGETS["module"], paths)
    return tr("Design installed. Restart Dolphin to apply it.")


def uninstall():
    if not (RECORD / "etat.json").is_file():
        return tr("Dolphin Design is inactive in this profile.")
    previous = read_json(RECORD / "etat.json")
    kept = []
    with transaction():
        for name in (*ASSETS, "application"):
            destination = TARGETS[name]
            current = signature(destination)
            if current is not None and current != previous["fichiers"][name]:
                kept.append(destination.name)
                continue
            original = RECORD / "originaux" / name
            replace(destination, original if exists(original) else None)
        edit_config(previous["reglages"], restore=True)
        view = get_view()
        if view == previous["vue_installee"]:
            set_view(previous["vue"])
        replace(RECORD)
    message = tr("Design removed. Restart Dolphin to use your previous settings.")
    if kept:
        message += "\n" + tr("Edited files kept") + " — " + ", ".join(kept)
    return message


def notify(message, error=False):
    print(message, file=sys.stderr if error else sys.stdout, flush=True)
    if os.getenv("DOLPHIN_DESIGN_TERMINAL") or not (os.getenv("WAYLAND_DISPLAY") or os.getenv("DISPLAY")):
        return
    dialog = shutil.which("kdialog")
    if dialog:
        args = ["--error", message] if error else ["--passivepopup", message, "7"]
        with open(os.devnull, "wb") as silent:
            subprocess.run([dialog, "--title", tr("Dolphin Design"), *args], stdout=silent, stderr=silent)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("install", "uninstall", "check"))
    args = parser.parse_args()
    if os.geteuid() == 0:
        notify(tr("Run the installer as your regular user, without sudo."), error=True)
        return 1
    try:
        if args.action == "check":
            runtime.compatible(runtime.executable(), TARGETS["module"], force=True)
            notify(tr("Dolphin startup check passed."))
            return 0
        STATE.mkdir(parents=True, exist_ok=True, mode=0o700)
        with (STATE / "verrou").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            recover()
            message = install() if args.action == "install" else uninstall()
    except runtime.ERRORS as error:
        notify(str(error), error=True)
        return 1
    notify(message)
    return 0


if __name__ == "__main__":
    sys.exit(main())
