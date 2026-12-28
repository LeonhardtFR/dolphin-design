#!/usr/bin/env python3
"""Install, check, suspend, reactivate or remove Dolphin Design for the current user."""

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
SAFE_MODE = CONFIG / "dolphin-design-safe-mode"
APPLICATIONS = DATA / "applications"
# Keep the original backup keys, theme IDs and menu entry IDs for in-place upgrades.
CONTROLS = {
    "installer": ("Install Dolphin Design", "preferences-desktop-theme", "install"),
    "desinstaller": ("Uninstall Dolphin Design", "edit-undo", "uninstall"),
}
MODE_CONTROLS = {
    "safe": ("Dolphin — Safe Mode", "preferences-system-windows", "safe"),
    "enable": ("Re-enable Dolphin Design", "preferences-desktop-theme", "enable"),
}
ASSETS = {
    "lanceur": (LAUNCHER, PAYLOAD / "dolphin"),
    "module": (DATA / "dolphin/appearance/design-installe", PAYLOAD / "module"),
    "icones": (DATA / "icons/DolphinColorIcons", PAYLOAD / "DolphinColorIcons"),
    "graphite": (DATA / "color-schemes/DolphinGraphiteV3.colors", PAYLOAD / "DolphinGraphiteV3.colors"),
    "ardoise": (DATA / "color-schemes/DolphinArdoise.colors", PAYLOAD / "DolphinSlate.colors"),
    "porcelaine": (DATA / "color-schemes/DolphinPorcelaine.colors", PAYLOAD / "DolphinPorcelain.colors"),
    "explorer11": (DATA / "color-schemes/DolphinExplorer11.colors", PAYLOAD / "DolphinExplorer11.colors"),
}
TARGETS = {name: destination for name, (destination, _) in ASSETS.items()}
TARGETS.update(
    config=CONFIG / "dolphinrc", sections=CONFIG / "dolphin-sections.ini", installation=RECORD,
    application=APPLICATIONS / "org.kde.dolphin.desktop", kit=KIT,
)
TARGETS.update({name: APPLICATIONS / f"dolphin-design-{name}.desktop" for name in CONTROLS})
PREFERENCES = {"favorites": "favoris", "drives": "lecteurs"}
TARGETS.update({name: CONFIG / f"dolphin-{name}.ini" for name in PREFERENCES})
TARGETS.update({name: APPLICATIONS / f"dolphin-design-{name}.desktop" for name in MODE_CONTROLS})
TARGETS["safe_mode"] = SAFE_MODE
# An older journal only owns the exact targets recorded by that version.
V21_TARGETS = {k: v for k, v in TARGETS.items() if k != "explorer11"}
V1_TARGETS = {k: v for k, v in V21_TARGETS.items() if k not in MODE_CONTROLS and k != "safe_mode"}
LEGACY_TARGETS = {k: v for k, v in V1_TARGETS.items() if k not in PREFERENCES}
MANAGED_FILES = (*ASSETS, "application", *MODE_CONTROLS)
MISSING = "__DOLPHIN_DESIGN_ABSENT_a4f9665d__"
SCHEMES = {"DolphinGraphite"} | {dest.stem for dest, _ in ASSETS.values() if dest.suffix == ".colors"}
THEME_KEYS = {("UiSettings", "ColorScheme"), ("Icons", "Theme")}
RETIRED_KEYS = {("PreviewSettings", "Plugins"), ("General", "HomeUrl"),
                ("General", "ModifiedStartupSettings"), ("General", "RememberOpenedTabs"),
                ("General", "ConfirmClosingMultipleTabs")}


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


def mode_targets():
    # A rescue switch should remain cheap even when the kit is large.
    return {name: TARGETS[name] for name in ("config", "safe_mode")}


def recover():
    if not JOURNAL.exists():
        return
    marker = JOURNAL / "pret.json"
    if marker.is_file():
        previous = read_json(marker)
        if previous["destinations"] not in (
                {key: str(path) for key, path in targets.items()}
                for targets in (TARGETS, V21_TARGETS, V1_TARGETS, LEGACY_TARGETS, mode_targets())):
            raise RuntimeError(tr("The same KDE profile is required to recover a previous transaction."))
        for name, target in reversed(list(TARGETS.items())):
            if name not in previous["destinations"]:
                continue
            snapshot = JOURNAL / name
            replace(target, snapshot if exists(snapshot) else None)
        set_view(previous["vue"])
    shutil.rmtree(JOURNAL)


@contextmanager
def transaction(targets=None):
    if targets is None:
        targets = TARGETS
    JOURNAL.mkdir(mode=0o700)
    try:
        for name, path in targets.items():
            if exists(path):
                copy(path, JOURNAL / name)
        write_json(JOURNAL / "preparation.json", {
            "destinations": {key: str(path) for key, path in targets.items()}, "vue": get_view()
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


def initial_settings():
    # Only the palette and icon theme must change to activate the design.
    # Let explicit sizes, spacing and toolbar choices take precedence over defaults.
    settings = []
    for entry in read_json(PAYLOAD / "profile.json")["settings"]:
        groups, key = entry["groups"], entry["key"]
        original = read_setting(TARGETS["config"], groups, key)
        if original is None or (*groups, key) in THEME_KEYS:
            settings.append([groups, key, original, entry["value"]])
    return settings


def release_old_settings(previous):
    retired = [item for item in previous["reglages"] if (*item[0], item[1]) in RETIRED_KEYS]
    if retired:
        edit_config(retired, restore=True)
        previous["reglages"] = [item for item in previous["reglages"] if item not in retired]


def managed_setting(groups, key, current, installed):
    return current == installed or (groups == ["UiSettings"] and key == "ColorScheme" and current in SCHEMES)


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
                if managed_setting(groups, key, current, installed) and current != baseline:
                    write_setting(staged, groups, key, baseline)
            elif current == baseline and current != installed:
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


def desktop_parts(source):
    lines = source.read_text(encoding="utf-8").splitlines()
    start = lines.index("[Desktop Entry]") + 1
    end = next((i for i in range(start, len(lines)) if lines[i].startswith("[")), len(lines))
    return lines[:start], lines[start:end], lines[end:]


def desktop_fields(source):
    return {key.strip(): value.strip() for line in desktop_parts(source)[1]
            for key, _, value in [line.partition("=")] if key.strip() in ("Exec", "DBusActivatable")}


def write_desktop(source, fields):
    destination = TARGETS["application"]
    before, main, after = desktop_parts(source)
    main = [line for line in main if line.partition("=")[0].strip() not in fields]
    main.extend(f"{key}={value}" for key, value in fields.items() if value is not None)
    with tempfile.TemporaryDirectory(prefix="desktop-", dir=STATE) as folder:
        stage = Path(folder) / destination.name
        stage.write_text("\n".join(before + main + after) + "\n", encoding="utf-8")
        shutil.copymode(source, stage)
        replace(destination, stage)


def set_desktop_launcher():
    destination = TARGETS["application"]
    source = destination if destination.is_file() else system_desktop()
    write_desktop(source, {"Exec": f"{desktop_argument(LAUNCHER)} %u", "DBusActivatable": "false"})


def restore_edited_desktop(original):
    # KDE edits Name/Icon in the same file. Undo only our launch command and
    # DBus override. Desktop actions and independent custom commands stay intact.
    destination = TARGETS["application"]
    if not destination.is_file() or destination.is_symlink():
        return
    current = desktop_fields(destination)
    baseline = desktop_fields(original if original.is_file() else system_desktop())
    fields = {}
    command = current.get("Exec", "")
    for launcher in (desktop_argument(LAUNCHER), str(LAUNCHER)):
        if command == launcher or command.startswith(launcher + " "):
            arguments = command[len(launcher):].strip()
            if arguments == "%u":
                fields["Exec"] = baseline.get("Exec") or "/usr/bin/dolphin %u"
            else:
                fields["Exec"] = ("/usr/bin/dolphin " + arguments).rstrip()
            break
    if current.get("DBusActivatable", "").lower() == "false":
        fields["DBusActivatable"] = baseline.get("DBusActivatable")
    if fields:
        write_desktop(destination, fields)


def register_controls():
    if ROOT != KIT.resolve():
        with tempfile.TemporaryDirectory(prefix="kit-", dir=STATE) as folder:
            stage = Path(folder)
            copy(ROOT / "installer.py", stage / "installer.py")
            copy(PAYLOAD, stage / "resources")
            replace(KIT, stage)

    script = desktop_argument(KIT / "installer.py")
    with tempfile.TemporaryDirectory(prefix="launchers-", dir=STATE) as temp:
        for name, (title, icon, command) in (CONTROLS | MODE_CONTROLS).items():
            destination = TARGETS[name]
            path = Path(temp) / destination.name
            path.write_text("[Desktop Entry]\nType=Application\n"
                            f"Name={title}\nName[fr]={FRENCH[title]}\nIcon={icon}\nExec=python3 {script} {command}\n"
                            "Terminal=false\nCategories=Settings;DesktopSettings;\n", encoding="utf-8")
            path.chmod(0o755)
            replace(destination, path)


def edited_files(previous):
    changed = []
    for name in MANAGED_FILES:
        if name in previous["fichiers"] and exists(TARGETS[name]):
            if signature(TARGETS[name]) != previous["fichiers"][name]:
                changed.append(name)
    return changed


def archive_conflicts(changed):
    if not changed:
        return None
    # Keep both the prior installation record (including pre-design originals)
    # and local edits after the transaction journal is discarded.
    backups = STATE / "backups"
    backups.mkdir(mode=0o700, exist_ok=True)
    archive = Path(tempfile.mkdtemp(prefix="dolphin-", dir=backups))
    copy(RECORD, archive / "installation")
    edits = archive / "edits"
    edits.mkdir(mode=0o700)
    for name in changed:
        copy(TARGETS[name], edits / name)
    return archive


def backup_notice(archive):
    if not archive:
        return ""
    return "\n" + tr("Local edits and previous backups saved in") + " " + str(archive)


def install():
    binary, paths = validate_runtime()
    current_state = RECORD / "etat.json"
    upgrading = current_state.is_file()
    changed = []
    with transaction(), tempfile.TemporaryDirectory(prefix="installation-", dir=STATE) as temp:
        stage = Path(temp)
        saved = stage / "installation"
        if upgrading:
            copy(RECORD, saved)
            previous = read_json(saved / "etat.json")
            changed = edited_files(previous)
            release_old_settings(previous)
        else:
            saved.mkdir(mode=0o700)
            (saved / "originaux").mkdir(mode=0o700)
            previous = {"reglages": initial_settings(), "vue": get_view(), "vue_installee": None, "fichiers": {}}
        # Only back up each original when first taking ownership, including
        # new shortcuts introduced after this profile was first installed.
        for name in MANAGED_FILES:
            if name not in previous["fichiers"] and exists(TARGETS[name]):
                copy(TARGETS[name], saved / "originaux" / name)
        archive = archive_conflicts([name for name in changed if name != "application"])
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
        if not upgrading:
            edit_config(previous["reglages"])
            if previous["vue"] is None:
                previous["vue_installee"] = (PAYLOAD / "global-view").read_text(encoding="utf-8")
                set_view(previous["vue_installee"])
        if not exists(TARGETS["sections"]):
            replace(TARGETS["sections"], PAYLOAD / "dolphin-sections.ini")
        replace(LAUNCHER, ASSETS["lanceur"][1])
        # Do not silently adopt a user's changes as the new factory desktop
        # entry. Its old signature must survive the upgrade for removal.
        if "application" not in changed:
            set_desktop_launcher()
        register_controls()
        for name in MANAGED_FILES:
            if name != "application" or name not in changed:
                previous["fichiers"][name] = signature(TARGETS[name])
        write_json(saved / "etat.json", previous)
        replace(RECORD, saved)
    runtime.remember(binary, TARGETS["module"], paths)
    if SAFE_MODE.exists():
        return tr("Design updated. Safe mode remains on.") + backup_notice(archive)
    return tr("Design installed. Restart Dolphin to apply it.") + backup_notice(archive)


def restore_view(previous):
    if previous["vue_installee"] is not None and get_view() == previous["vue_installee"]:
        set_view(previous["vue"])
        return True
    return False


def uninstall():
    if not (RECORD / "etat.json").is_file():
        return tr("Dolphin Design is inactive in this profile.")
    previous = read_json(RECORD / "etat.json")
    with transaction():
        changed = edited_files(previous)
        archive = archive_conflicts(changed)
        for name in MANAGED_FILES:
            if name not in previous["fichiers"]:
                continue
            original = RECORD / "originaux" / name
            if name in changed:
                if name == "application":
                    restore_edited_desktop(original)
                    continue
                if name not in ("lanceur", "module"):
                    continue
                # Edited executable files are in the archive. Leaving both
                # active would allow a removed design to keep starting.
            replace(TARGETS[name], original if exists(original) else None)
        if not SAFE_MODE.exists():
            edit_config(previous["reglages"], restore=True)
            restore_view(previous)
        SAFE_MODE.unlink(missing_ok=True)
        replace(RECORD)
    return tr("Design removed. Restart Dolphin to use your previous settings.") + backup_notice(archive)


def suspend_settings(previous):
    # Remember the actual active palette, which may have changed since install.
    # Only suspend settings we still own, leaving user changes intact.
    suspended = []
    for groups, key, baseline, installed in previous["reglages"]:
        current = read_setting(TARGETS["config"], groups, key)
        if managed_setting(groups, key, current, installed):
            suspended.append([groups, key, baseline, current])
    return suspended


def checked_mode_settings(previous):
    # A marker can survive an upgrade. It may only restore keys and values
    # managed by this installation, with the original baseline still intact.
    mode = read_json(SAFE_MODE)
    if (not isinstance(mode, dict) or type(mode.get("view")) is not bool
            or (mode["view"] and previous["vue_installee"] is None)
            or not isinstance(mode.get("settings"), list)):
        raise ValueError(f"Invalid safe mode configuration ({SAFE_MODE})")
    remaining = {(*groups, key): (original, installed)
                 for groups, key, original, installed in previous["reglages"]}
    for entry in mode["settings"]:
        if not isinstance(entry, list) or len(entry) != 4 or not isinstance(entry[0], list):
            raise ValueError(f"Invalid safe mode setting ({SAFE_MODE})")
        groups, key, original, active = entry
        allowed = remaining.pop((*groups, key), None)
        if (allowed is None or original != allowed[0]
                or not managed_setting(groups, key, active, allowed[1])):
            raise ValueError(f"Incompatible safe mode setting ({SAFE_MODE})")
    return mode


def change_mode(safe):
    if not (RECORD / "etat.json").is_file():
        return tr("Dolphin Design is inactive in this profile.")
    previous = read_json(RECORD / "etat.json")
    if "safe" not in previous["fichiers"]:
        raise RuntimeError(tr("Update Dolphin Design before using safe mode."))
    if safe:
        if not SAFE_MODE.exists():
            with transaction(mode_targets()):
                suspended = suspend_settings(previous)
                with tempfile.TemporaryDirectory(prefix="mode-", dir=STATE) as temp:
                    marker = Path(temp) / "mode.json"
                    write_json(marker, {"settings": suspended, "view": restore_view(previous)})
                    replace(SAFE_MODE, marker)
                edit_config(suspended, restore=True)
        return tr("Safe mode is on. Close all Dolphin windows and reopen Dolphin to use the native interface.")
    # Keep the bypass in effect until both validation and restoration succeed.
    mode = checked_mode_settings(previous) if SAFE_MODE.exists() else None
    runtime.compatible(runtime.executable(), TARGETS["module"], force=True)
    if mode is not None:
        with transaction(mode_targets()):
            edit_config(mode["settings"])
            if mode["view"] and get_view() == previous["vue"]:
                set_view(previous["vue_installee"])
            SAFE_MODE.unlink()
    return tr("Dolphin Design is enabled. Close all Dolphin windows and reopen Dolphin.")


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
    parser.add_argument("action", choices=("install", "uninstall", "check", "safe", "enable"))
    args = parser.parse_args()
    if os.geteuid() == 0:
        notify(tr("Run the installer as your regular user, without sudo."), error=True)
        return 1
    try:
        if args.action == "check":
            runtime.compatible(runtime.executable(), TARGETS["module"], force=True)
            notify(tr("Dolphin startup check passed."))
            return 0
        if args.action in MODE_CONTROLS and not JOURNAL.exists() and not (RECORD / "etat.json").is_file():
            notify(tr("Dolphin Design is inactive in this profile."))
            return 0
        STATE.mkdir(parents=True, exist_ok=True, mode=0o700)
        with (STATE / "verrou").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            recover()
            if args.action in MODE_CONTROLS:
                message = change_mode(args.action == "safe")
            else:
                message = install() if args.action == "install" else uninstall()
    except runtime.ERRORS as error:
        notify(str(error), error=True)
        return 1
    notify(message)
    return 0


if __name__ == "__main__":
    sys.exit(main())
