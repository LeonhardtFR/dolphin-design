#!/usr/bin/env python3
"""Installer ou retirer la personnalisation Dolphin dans le profil courant."""

import argparse
from contextlib import contextmanager
from errno import ENODATA
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
PAYLOAD = ROOT / "sauvegarde"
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
CONTROLS = {
    "installer": ("Installer le design de Dolphin", "preferences-desktop-theme", "install"),
    "desinstaller": ("Désinstaller le design de Dolphin", "edit-undo", "uninstall"),
}
ASSETS = {
    "lanceur": (LAUNCHER, PAYLOAD / "dolphin"),
    "module": (DATA / "dolphin/appearance/design-installe", PAYLOAD / "module"),
    "icones": (DATA / "icons/DolphinColorIcons", PAYLOAD / "DolphinColorIcons"),
    "graphite": (DATA / "color-schemes/DolphinGraphiteV3.colors", PAYLOAD / "DolphinGraphiteV3.colors"),
    "ardoise": (DATA / "color-schemes/DolphinArdoise.colors", PAYLOAD / "DolphinArdoise.colors"),
    "porcelaine": (DATA / "color-schemes/DolphinPorcelaine.colors", PAYLOAD / "DolphinPorcelaine.colors"),
}
TARGETS = {name: destination for name, (destination, _) in ASSETS.items()}
TARGETS.update(
    config=CONFIG / "dolphinrc", sections=CONFIG / "dolphin-sections.ini", installation=RECORD,
    application=APPLICATIONS / "org.kde.dolphin.desktop", kit=KIT,
)
TARGETS.update({name: APPLICATIONS / f"dolphin-design-{name}.desktop" for name in CONTROLS})
MISSING = "__DOLPHIN_DESIGN_ABSENT_a4f9665d__"
SCHEMES = {"DolphinGraphite", "DolphinGraphiteV3", "DolphinArdoise", "DolphinPorcelaine"}


def exists(path):
    return path.exists() or path.is_symlink()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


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
            copy(source, stage / "nouveau")
        if exists(destination):
            destination.rename(stage / "ancien")
        if source is not None:
            try:
                (stage / "nouveau").rename(destination)
            except BaseException:
                if exists(stage / "ancien"):
                    (stage / "ancien").rename(destination)
                raise


def digest(path):
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def signature(path):
    if not exists(path):
        return None
    if path.is_symlink():
        return {"lien": os.readlink(path)}
    if path.is_file():
        return {"sha256": digest(path), "mode": stat.S_IMODE(path.stat().st_mode)}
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
        if previous["destinations"] != {key: str(path) for key, path in TARGETS.items()}:
            raise RuntimeError("Il faut réutiliser le même profil KDE pour terminer l’opération précédente.")
        for name, target in reversed(list(TARGETS.items())):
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
    return [f"/usr/bin/{command}", "--file", str(file),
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
        raise RuntimeError(f"Le fichier de réglages est un lien symbolique. Profil préservé. {target}")
    with tempfile.TemporaryDirectory(prefix="reglages-", dir=STATE) as folder:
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
    if not (PAYLOAD / "compatibilite.json").is_file():
        raise RuntimeError("Compilez les modules avec ./build.sh — Build the modules with ./build.sh.")
    manifest = read_json(PAYLOAD / "compatibilite.json")
    for library, expected in manifest.items():
        path = Path(library)
        if not path.is_file() or digest(path) != expected:
            raise RuntimeError("Cette version de Dolphin ou de ses bibliothèques diffère de la version sauvegardée. "
                               "Il faut recompiler le module avant de l’installer.")
    for tool in ("kreadconfig6", "kwriteconfig6"):
        if not Path(f"/usr/bin/{tool}").is_file():
            raise RuntimeError(f"L’installation KDE ne fournit pas {tool}.")


def fingerprints(module):
    paths = list(read_json(PAYLOAD / "compatibilite.json"))
    for name, files in (
        ("layout.abi", paths),
        ("folder-icons.abi", [paths[0], "/usr/lib64/libKF6KIOCore.so.6", "/usr/lib64/libQt6Core.so.6"]),
    ):
        (module / name).write_bytes(subprocess.check_output(
            ["/usr/bin/stat", "-Lc", "%d:%i:%s:%Y", *files]
        ))


def desktop_argument(path):
    value = str(path).replace("%", "%%")
    for character in ('\\', '"', '`', '$'):
        value = value.replace(character, '\\' + character)
    return '"' + value.replace('\\', '\\\\') + '"'


def set_desktop_launcher(stage):
    destination = TARGETS["application"]
    source = destination if destination.is_file() else Path("/usr/share/applications/org.kde.dolphin.desktop")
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
            copy(ROOT / "gerer.py", stage / "gerer.py")
            copy(PAYLOAD, stage / "sauvegarde")
            replace(KIT, stage)

    script = desktop_argument(KIT / "gerer.py")
    with tempfile.TemporaryDirectory(prefix="lanceurs-", dir=STATE) as temp:
        for name, (title, icon, command) in CONTROLS.items():
            destination = TARGETS[name]
            path = Path(temp) / destination.name
            path.write_text("[Desktop Entry]\nType=Application\n"
                            f"Name={title}\nIcon={icon}\nExec=/usr/bin/python3 {script} {command}\n"
                            "Terminal=false\nCategories=Settings;DesktopSettings;\n", encoding="utf-8")
            path.chmod(0o755)
            replace(destination, path)


def install():
    validate_runtime()
    profile = read_json(PAYLOAD / "profil.json")
    current_state = RECORD / "etat.json"
    original_keys = []
    config = TARGETS["config"]
    for entry in profile["reglages"]:
        groups, key = entry["groupes"], entry["cle"]
        original = read_setting(config, groups, key)
        value = str(HOME) if entry["valeur"] == "{dossier personnel}" else entry["valeur"]
        original_keys.append([groups, key, original, value])
    view = (PAYLOAD / "vue-globale").read_text(encoding="utf-8")
    with transaction(), tempfile.TemporaryDirectory(prefix="installation-", dir=STATE) as temp:
        stage = Path(temp)
        saved = stage / "installation"
        if current_state.is_file():
            copy(RECORD, saved)
            previous = read_json(saved / "etat.json")
            original_keys = previous["reglages"]
        else:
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
        fingerprints(stage / "module")
        previous["vue_installee"] = view
        for name, (destination, source) in ASSETS.items():
            if name != "lanceur":
                replace(destination, stage / "module" if name == "module" else source)
        edit_config(original_keys)
        set_view(view)
        if not exists(TARGETS["sections"]):
            replace(TARGETS["sections"], PAYLOAD / "dolphin-sections.ini")
        replace(LAUNCHER, ASSETS["lanceur"][1])
        set_desktop_launcher(stage / "dolphin.desktop")
        previous["fichiers"] = {name: signature(TARGETS[name]) for name in (*ASSETS, "application")}
        write_json(saved / "etat.json", previous)
        replace(RECORD, saved)
        register_controls()
    return "Design installé. Il sera chargé au prochain lancement de Dolphin."


def uninstall():
    if not (RECORD / "etat.json").is_file():
        return "Le design n’est pas actif dans ce profil."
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
    message = "Design désinstallé. Dolphin utilisera sa configuration précédente au prochain lancement."
    if kept:
        message += "\nFichiers modifiés depuis l’installation et conservés dans le profil : " + ", ".join(kept)
    return message


def notify(message, error=False):
    print(message, file=sys.stderr if error else sys.stdout, flush=True)
    if os.getenv("DOLPHIN_DESIGN_TERMINAL") or not (os.getenv("WAYLAND_DISPLAY") or os.getenv("DISPLAY")):
        return
    dialog = shutil.which("kdialog")
    if dialog:
        args = ["--error", message] if error else ["--passivepopup", message, "7"]
        with open(os.devnull, "wb") as silent:
            subprocess.run([dialog, "--title", "Design de Dolphin", *args], stdout=silent, stderr=silent)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("install", "uninstall"))
    args = parser.parse_args()
    if os.geteuid() == 0:
        notify("Le design s’installe depuis la session de l’utilisateur, sans sudo.", error=True)
        return 1
    try:
        STATE.mkdir(parents=True, exist_ok=True, mode=0o700)
        with (STATE / "verrou").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            recover()
            message = install() if args.action == "install" else uninstall()
    except (OSError, RuntimeError, subprocess.SubprocessError, ValueError) as error:
        notify(str(error), error=True)
        return 1
    notify(message)
    return 0


if __name__ == "__main__":
    sys.exit(main())
