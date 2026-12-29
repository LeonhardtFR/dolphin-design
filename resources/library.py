"""Versioned, account-local restore points. The caller holds the installer lock for writes."""
import os
import re
import shutil
import tempfile
import time
import uuid
from pathlib import Path

from .module import runtime


def t(en, fr):
    return fr if runtime.language() == "fr" else en


def locations(i):
    return dict(i.TARGETS, design=i.CONFIG / "dolphin-design.json",
                colors=i.CONFIG / "dolphin-folder-colors.json")


PREFS = ("design", "colors", "sections", "favorites", "drives")
DEFAULTS = dict(retention=3, follow=True, reduced=False, channel="stable", updates="manual", frequency="weekly")


def settings(i):
    path = i.STATE / "manager.json"
    values = DEFAULTS.copy()
    if path.is_file():
        try:
            source = i.read_json(path)
        except ValueError:
            return values
        if not isinstance(source, dict):
            return values
        for k, options in (("retention", (1, 3, 5)), ("channel", ("stable", "beta")),
                           ("updates", ("manual", "notify", "auto")), ("frequency", ("daily", "weekly")),
                           ("follow", (True, False)), ("reduced", (True, False))):
            if type(source.get(k)) is type(options[0]) and source[k] in options:
                values[k] = source[k]
    return values


def atomic(i, path, value):
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        f = Path(tmp) / "new"
        i.write_json(f, value)
        f.chmod(0o600)
        os.replace(f, path)


def configure(i, args):
    values = settings(i)
    for k in DEFAULTS:
        v = getattr(args, k)
        if v is not None:
            values[k] = v == "yes" if k in ("follow", "reduced") else v
    i.schedule.configure(i, values)


def palette(i):
    if i.SAFE_MODE.exists():
        entries = i.checked_mode_settings(i.read_json(i.RECORD / "etat.json"))["settings"]
        current = next((v for g, k, _, v in entries if g == ["UiSettings"] and k == "ColorScheme"), None)
    else:
        current = i.read_setting(i.TARGETS["config"], ["UiSettings"], "ColorScheme")
    return next((k for k, name in i.THEMES.items() if name == current), "")


def set_palette(i, key):
    if key not in i.THEMES or not (i.RECORD / "etat.json").is_file():
        raise ValueError(t("Choose a theme after installation.", "Choisis un thème après l’installation."))
    value = i.THEMES[key]
    if i.SAFE_MODE.exists():
        mode = i.checked_mode_settings(i.read_json(i.RECORD / "etat.json"))
        for entry in mode["settings"]:
            if entry[:2] == [["UiSettings"], "ColorScheme"]:
                entry[3] = value
                atomic(i, i.SAFE_MODE, mode)
                return
        raise RuntimeError(t("Enable the design first.", "Réactive d’abord le design."))
    current = i.read_setting(i.TARGETS["config"], ["UiSettings"], "ColorScheme")
    i.edit_config([[["UiSettings"], "ColorScheme", current, value]])
    if palette(i) != key:
        raise RuntimeError(t("Theme change failed.", "Échec du changement de thème."))


def root(i):
    path = i.STATE / "snapshots"
    if path.is_symlink() or i.STATE.is_symlink():
        raise ValueError(t("Unsafe backup directory.", "Dossier de sauvegarde non valide."))
    return path


def folder(i, key):
    if not re.fullmatch("[0-9a-f]{32}", key or ""):
        raise ValueError("Invalid snapshot ID")
    p = root(i) / key
    if p.is_symlink() or not p.is_dir() or (p / "index.json").is_symlink():
        raise ValueError(t("Invalid backup.", "Sauvegarde non valide."))
    return p


def listing(i):
    base = root(i)
    result = []
    if not base.exists():
        return result
    for p in base.iterdir():
        if not re.fullmatch("[0-9a-f]{32}", p.name):
            continue
        try:
            meta = i.read_json(folder(i, p.name) / "index.json")
            if (not isinstance(meta, dict) or type(meta.get("created")) is not int
                    or any(key in meta for key in ("pinned", "id"))):
                raise ValueError("Invalid metadata")
            result.append(dict(id=p.name, pinned=(p / "pin").exists(), **meta))
        except runtime.ERRORS:
            result.append(dict(id=p.name, pinned=True, invalid=True, created=0, size=0))
    return sorted(result, key=lambda x: x["created"], reverse=True)


def prune(i):
    count = 0
    limit = settings(i)["retention"]
    for item in listing(i):
        if not item["pinned"]:
            count += 1
            if count > limit:
                shutil.rmtree(folder(i, item["id"]))


def pin(i, key, enable):
    mark = folder(i, key) / "pin"
    if enable:
        if not i.exists(mark):
            mark.touch(mode=0o600, exist_ok=False)
    else:
        mark.unlink(missing_ok=True)
        prune(i)


def checked(i, key):
    path = folder(i, key)
    index = i.read_json(path / "index.json")
    f = path / "manifest.json"
    if f.is_symlink() or runtime.digest(f) != index["digest"]:
        raise ValueError(t("Damaged backup index.", "Index de sauvegarde endommagé."))
    data = i.read_json(f)
    if (data["version"] != index["version"] or data["theme"] != index["theme"]
            or set(data["files"]) != set(i.ASSETS) | set(PREFS)
            or any(not data["files"][k] for k in i.ASSETS)
            or any(i.signature(path / k) != sig or (path / k).is_symlink()
                   for k, sig in data["files"].items())):
        raise ValueError(t("Backup verification failed.", "La sauvegarde est endommagée."))
    return path, data


def capture(i, reason, label="", pinned=False):
    """Archive only design assets and design preferences, never dolphinrc or user documents."""
    record = i.read_json(i.RECORD / "etat.json")
    expected = record["fichiers"]
    targets = locations(i)
    base = root(i)
    base.mkdir(mode=0o700, exist_ok=True)
    key = uuid.uuid4().hex
    with tempfile.TemporaryDirectory(dir=base) as tmp:
        p = Path(tmp) / "copy"
        p.mkdir(mode=0o700)
        files = {}
        for k in [*i.ASSETS, *PREFS]:
            src = targets[k]
            if src.is_symlink() or (k in PREFS and src.exists() and not src.is_file()):
                raise ValueError(t("Unexpected preference or asset link.", "Lien de profil inattendu."))
            if i.exists(src):
                i.copy(src, p / k)
            files[k] = i.signature(p / k)
            if k in i.ASSETS and (not files[k] or files[k] != expected.get(k)):
                raise ValueError(t("Repair the design before creating a backup.",
                                   "Répare le design avant de créer une sauvegarde."))
        version = i.current_version(record)
        theme = palette(i)
        i.write_json(p / "manifest.json", dict(files=files, theme=theme, version=version))
        size = sum(f.stat().st_size for f in p.rglob("*") if not f.is_symlink() and f.is_file())
        i.write_json(p / "index.json", dict(name=label.strip()[:64], reason=reason, created=time.time_ns(),
                    size=size, version=version, theme=theme, digest=runtime.digest(p / "manifest.json")))
        if pinned:
            (p / "pin").touch(mode=0o600)
        p.rename(base / key)
    return key


def restore_preferences(i, path, data):
    for k in PREFS:
        dst = locations(i)[k]
        src = path / k
        if dst.is_symlink() or (dst.exists() and not dst.is_file()):
            raise ValueError("Invalid preference destination")
        i.replace(dst, src if src.exists() else None)
    if data["theme"]:
        set_palette(i, data["theme"])


def purge(i, token):
    if token != "SUPPRIMER":
        raise ValueError(t("Type SUPPRIMER to confirm.", "Saisis SUPPRIMER pour confirmer."))
    if (i.KIT.is_symlink() or not (i.KIT / "installer.py").is_file()
            or not (i.KIT / "resources/manager-icon.svg").is_file()):
        raise RuntimeError(t("Cannot identify the installed kit.", "Kit installé non identifié."))
    snapshots = root(i)
    if (i.RECORD / "etat.json").exists():
        i.uninstall()
    else:
        i.schedule.disable(i)
    # Do not touch the user's dolphinrc, places, conflict archives or generic Dolphin data.
    for k in PREFS:
        f = locations(i)[k]
        if f.is_file() and not f.is_symlink():
            f.unlink()
    for f in [*(i.TARGETS[k] for k in i.CONTROLS), i.STATE / "manager.json", i.STATE / "update-state.json",
              i.STATE / "tabs.ini", runtime.CACHE]:
        if not f.is_dir():
            f.unlink(missing_ok=True)
    for directory in (snapshots, i.KIT):
        if directory.is_dir() and not directory.is_symlink():
            shutil.rmtree(directory)
