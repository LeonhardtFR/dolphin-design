#!/usr/bin/env python3
"""Install, check, suspend, reactivate or remove Dolphin Design for the current user."""

import argparse
from contextlib import contextmanager
from errno import ENODATA, ENOTSUP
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
from resources import compatibility, appearance, preflight, library, releases, schedule
from resources.library import t

app = sys.modules[__name__]

VERSION = "2.13.5"
# Public theme keys are separate from the persistent KDE scheme and backup keys.
THEMES = {"onyx": "DolphinExplorer11", "graphite": "DolphinGraphiteV3",
          "slate": "DolphinArdoise", "porcelain": "DolphinPorcelaine"}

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
    "installer": ("Dolphin Design", "preferences-desktop-theme", "gui"),
    "desinstaller": ("Uninstall Dolphin Design", "edit-undo", "remove-gui"),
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


def step(value, en, fr):
    if os.getenv("DOLPHIN_MANAGER_PROGRESS"):
        print(f"DDSTEP {value} {t(en, fr)}", flush=True)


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
        if error.errno in (ENODATA, ENOTSUP):
            return None
        raise


def set_view(value):
    if value is not None:
        VIEW.mkdir(parents=True, exist_ok=True)
        os.setxattr(VIEW, VIEW_ATTR, value.encode("utf-8"))
    elif get_view() is not None:
        os.removexattr(VIEW, VIEW_ATTR)


def install_default_view():
    """The initial view hint is optional on filesystems without user xattrs."""
    value = (PAYLOAD / "global-view").read_text(encoding="utf-8")
    try:
        set_view(value)
    except OSError as error:
        if error.errno != ENOTSUP:
            raise
        return None
    return value


def mode_targets():
    # A rescue switch should remain cheap even when the kit is large.
    return {name: TARGETS[name] for name in ("config", "safe_mode")}


def appearance_targets():
    return dict(mode_targets(), design=library.locations(app)["design"])


def managed_targets(restoring=False):
    return dict(library.locations(app) if restoring else TARGETS, **schedule.targets(app))


def recover():
    if not JOURNAL.exists():
        return
    marker = JOURNAL / "pret.json"
    incomplete = t("The recovery journal is incomplete. Keep it and check the backup files before retrying.",
                   "Le journal de récupération est incomplet. Conserve-le et vérifie les copies avant de réessayer.")
    if JOURNAL.is_symlink() or marker.is_symlink() or (marker.exists() and not marker.is_file()):
        raise RuntimeError(incomplete)
    if marker.is_file():
        legacy = {key: p for key, p in library.locations(app).items() if key != "searches"}
        previous = read_json(marker)
        if (not isinstance(previous, dict) or "vue" not in previous
                or previous["vue"] is not None and not isinstance(previous["vue"], str)):
            raise RuntimeError(incomplete)
        if previous.get("destinations") not in (
                {key: str(path) for key, path in targets.items()}
                for targets in (TARGETS, V21_TARGETS, V1_TARGETS, LEGACY_TARGETS, mode_targets(), appearance_targets(), library.locations(app),
                                legacy, dict(legacy, **schedule.targets(app)),
                                schedule.targets(app), managed_targets(), managed_targets(True))):
            raise RuntimeError(tr("The same KDE profile is required to recover a previous transaction."))
        # Older journals only contain destinations and the original view.
        # In a new journal, absence is meaningful only if explicitly recorded.
        # Validate every snapshot before replacing even the first live file.
        if "signatures" in previous and previous["signatures"] != {
                name: signature(JOURNAL / name) for name in previous["destinations"]}:
            raise RuntimeError(incomplete)
        for name, target in reversed(list(managed_targets(True).items())):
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
            "destinations": {key: str(path) for key, path in targets.items()},
            "signatures": {key: signature(JOURNAL / key) for key in targets},
            "vue": get_view(),
        })
        (JOURNAL / "preparation.json").rename(JOURNAL / "pret.json")
        yield
    except BaseException:
        step(95, "Restoring the previous state", "Restauration de l’état précédent")
        recover()
        step(100, "Previous state restored", "État précédent restauré")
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


def current_version(record):
    if (not isinstance(record, dict) or not isinstance(record.get("version", ""), str)
            or not isinstance(record.get("fichiers", {}), dict)
            or not isinstance(record.get("rollback", {}), dict)):
        raise ValueError(t("Unreadable installation record. No changes were made.",
                           "État de l’installation illisible. Aucune modification effectuée."))
    if record.get("version"):
        return record["version"]
    # Before 2.5 the installer did not record its version. Only label a known binary.
    layout = record.get("fichiers", {}).get("module") or {}
    if (isinstance(layout, dict) and isinstance(layout.get("layout.so"), dict)
            and layout["layout.so"].get("sha256") == "ead75f7d0f3bd0d3fe0c3f59c401485fc257cc3e9cc831eb11af3351f09191c2"):
        return "2.4.4"
    return tr("Previous release")


def keep_previous(saved, previous, changed):
    if current_version(previous) == VERSION:
        return
    if not set(ASSETS).issubset(previous["fichiers"]):
        # Older installations may predate individual palettes. Never claim a
        # complete rollback point for a partial legacy payload.
        previous.pop("rollback", None)
        return
    if set(ASSETS).intersection(changed) or any(not exists(TARGETS[key]) for key in ASSETS):
        raise RuntimeError(tr("Restore missing or edited design files before upgrading."))
    backup = saved / "previous"
    if exists(backup):
        shutil.rmtree(backup)
    backup.mkdir(mode=0o700)
    for key in ASSETS:
        copy(TARGETS[key], backup / key)
    expected = {key: previous["fichiers"][key] for key in ASSETS}
    if any(signature(backup / key) != expected[key] for key in ASSETS):
        raise RuntimeError(tr("Could not verify the previous version."))
    previous["rollback"] = {"version": current_version(previous), "files": expected}


def verify_installed(binary):
    # This must run inside the same transaction as the copy, before deleting the journal.
    module = TARGETS["module"]
    return runtime.validate(binary, module, read_json(module / "compatibility.json"), force=True)


def rollback():
    record = read_json(RECORD / "etat.json")
    saved = record.get("rollback")
    backup = RECORD / "previous"
    if not saved or backup.is_symlink() or any(signature(backup / k) != saved["files"].get(k) or not exists(backup / k)
                        for k in ASSETS):
        raise RuntimeError(tr("No verified previous version is available."))
    report = {}
    binary = preflight.session(report, CONFIG)
    module = backup / "module"
    preflight.modules(binary, module, read_json(module / "compatibility.json"), report["dolphin"])
    snapshot("restore")
    with transaction(managed_targets()):
        schedule.disable(app)
        changed = [key for key in edited_files(record) if key in ASSETS]
        archive = archive_conflicts(changed)
        for key in ASSETS:
            replace(TARGETS[key], backup / key)
            if signature(TARGETS[key]) != saved["files"][key]:
                raise RuntimeError(tr("Could not verify the previous version."))
        paths = verify_installed(binary)
        record["fichiers"].update(saved["files"])
        record["version"] = saved["version"]
        del record["rollback"]
        write_json(RECORD / "etat.json", record)
        shutil.rmtree(backup)
    runtime.remember(binary, TARGETS["module"], paths)
    return tr("Version %1 restored. Reopen Dolphin.").replace("%1", saved["version"]) + backup_notice(archive)


def validate_runtime(report=None):
    if report is None:
        report = {}
    binary = preflight.session(report, CONFIG)
    system_desktop()
    if TARGETS["config"].is_symlink():
        raise RuntimeError(tr("Settings file is a symlink. Profile unchanged."))
    manifest = PAYLOAD / "compatibility.json"
    if not manifest.is_file():
        raise preflight.Blocked("build", "Build the modules with ./build.sh first.",
                                "Compile les modules avec ./build.sh avant de continuer.")
    paths = preflight.modules(binary, PAYLOAD / "module", read_json(manifest), report["dolphin"], report=report)
    report["stage"] = "ready"
    return binary, paths


def diagnose():
    report = dict(version=VERSION, stage="session", installed="", previous="", safe=SAFE_MODE.exists(),
                  pending=JOURNAL.exists(), build=False, language=runtime.language())
    try:
        if (RECORD / "etat.json").is_file():
            record = read_json(RECORD / "etat.json")
            if not isinstance(record, dict) or not isinstance(record.get("fichiers"), dict):
                raise preflight.Blocked("profile", "Unreadable installation record. No changes were made.",
                                        "État de l’installation illisible. Aucune modification effectuée.")
            report.update(installed=current_version(record), previous=record.get("rollback", {}).get("version", ""))
        validate_runtime(report)
        if report["installed"] and ROOT != KIT.resolve():
            report["replacement"] = signature(PAYLOAD / "module") != signature(KIT / "resources/module")
        if report["pending"]:
            raise preflight.Blocked("pending", "Recover the interrupted operation first.",
                                    "Récupère d’abord l’opération interrompue.")
    except runtime.ERRORS as e:
        report.update(error=str(e), code=getattr(e, "code", "error"))
        if report["code"] == "build":
            missing = preflight.compiler_tools()
            report["build"] = has_sources() and not missing
            if missing:
                report["error"] += "\n" + tr("Missing command") + " — " + ", ".join(missing)
            elif not report["build"]:
                report["error"] += "\n" + tr("Open the source kit to build locally.")
    report.update(preflight.platform_details())
    report.update(appearance.describe(app))
    report.update(preferences=library.settings(app), backups=library.listing(app),
                  theme="", damaged=[], active=False, origin=ROOT == KIT.resolve())
    report["scheduledCheck"] = schedule.summary(app, report["preferences"], report["installed"])
    if report["installed"]:
        report["olderKit"] = releases.rank(VERSION) < releases.rank(report["installed"])
        report["active"] = not report["safe"]
        try:
            report["theme"] = library.palette(app)
            report["damaged"] = [key for key in ASSETS if key in record["fichiers"]
                                 and signature(TARGETS[key]) != record["fichiers"][key]]
        except runtime.ERRORS as e:
            report.update(error=str(e), code="profile")
    compatibility.describe(app, report)
    return report


def manager(remove):
    program = PAYLOAD / "dolphin-design-manager"
    args = [sys.executable, str(ROOT / "installer.py"), runtime.language(), "remove" if remove else "normal"]
    if os.access(program, os.X_OK):
        try:
            result = subprocess.run([program, *args])
            if result.returncode not in (126, 127):
                return result.returncode
        except OSError:
            pass
    # A source checkout or foreign binary can bootstrap just the Qt Widgets UI.
    if (ROOT / "manager/CMakeLists.txt").is_file() and shutil.which("cmake"):
        with tempfile.TemporaryDirectory(prefix="dolphin-ui-") as build:
            subprocess.run(["cmake", "-S", ROOT / "manager", "-B", build], check=True)
            subprocess.run(["cmake", "--build", build], check=True)
            return subprocess.call([Path(build) / program.name, *args])
    raise RuntimeError(tr("The manager requires Qt 6 Widgets. Use a compatible kit or build from source."))


def has_sources():
    return (ROOT != KIT.resolve() and (ROOT / "build.sh").is_file()
            and (ROOT / "src/dolphin-layout.cpp").is_file() and (ROOT / "tests").is_dir())


def compile_kit():
    problem = preflight.build_problem()
    if problem:
        raise RuntimeError(problem)
    step(32, "Compiling and testing with local Qt and KDE libraries…",
         "Compilation et tests avec les bibliothèques Qt et KDE locales…")
    # Keep CTest away from the session bus and the real desktop/profile.
    with tempfile.TemporaryDirectory(prefix="dolphin-build-") as home:
        env = runtime.check_environment(home)
        env.pop("DOLPHIN_MANAGER_PROGRESS", None)
        env["DOLPHIN_DESIGN_TERMINAL"] = "1"
        result = subprocess.run(["bash", ROOT / "build.sh"], cwd=ROOT, env=env)
        if result.returncode:
            raise RuntimeError(t("Local build or tests failed. Check Qt 6.8+ (including PDF), KF6 KIO and Solid development packages.",
                                 "Échec de compilation ou des tests. Vérifie les paquets de développement Qt 6.8+ (dont PDF), KF6 KIO et Solid."))


def prepare_install():
    # Also reached by older managers through their signed linux-ARCH download.
    # Never attempt to rebuild damaged modules, an installed kit or a blocked session.
    try:
        result = validate_runtime()
        if has_sources():
            preflight.manager_probe(PAYLOAD / "dolphin-design-manager")
        return result
    except preflight.Blocked as error:
        if error.code != "build" or not has_sources():
            raise
    compile_kit()
    step(36, "Checking the local build", "Vérification de la compilation locale")
    result = validate_runtime()
    preflight.manager_probe(PAYLOAD / "dolphin-design-manager")
    return result


def build_local():
    report = diagnose()
    if not report["build"]:
        raise RuntimeError(report.get("error") or tr("No local build required."))
    if ROOT == KIT.resolve():
        raise RuntimeError(tr("Open the source kit to build locally."))
    compile_kit()
    validate_runtime()
    preflight.manager_probe(PAYLOAD / "dolphin-design-manager")
    return tr("Local build passed. You can now install the design.")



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
            compatibility.retain(app, stage)
            # Install only the eight localized theme images, not the entire documentation.
            gallery = Path("docs") / VERSION
            for key in THEMES:
                for lang in ("fr", "en"):
                    image = gallery / f"{key}-{lang}.png"
                    if (ROOT / image).is_file() and not (ROOT / image).is_symlink():
                        (stage / gallery).mkdir(parents=True, exist_ok=True)
                        copy(ROOT / image, stage / image)
            replace(KIT, stage)

    script = desktop_argument(KIT / "installer.py")
    with tempfile.TemporaryDirectory(prefix="launchers-", dir=STATE) as temp:
        for name, (title, icon, command) in (CONTROLS | MODE_CONTROLS).items():
            destination = TARGETS[name]
            path = Path(temp) / destination.name
            visibility = "" if name == "installer" else "NoDisplay=true\n"
            if name == "installer":
                icon = str(KIT / "resources/manager-icon.svg")
            path.write_text("[Desktop Entry]\nType=Application\n"
                            f"Name={title}\nName[fr]={FRENCH[title]}\nIcon={icon}\nExec=python3 {script} {command}\n"
                            f"Terminal=false\n{visibility}Categories=Settings;DesktopSettings;\n", encoding="utf-8")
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


def snapshot(reason, label="", pinned=False):
    if (RECORD / "etat.json").is_file():
        record = read_json(RECORD / "etat.json")
        if set(ASSETS).issubset(record["fichiers"]):
            step(40, "Saving current version", "Sauvegarde de la version actuelle")
            return library.capture(app, reason, label, pinned)
    if reason == "manual":
        raise RuntimeError(t("Install the design first.", "Installe d’abord le design."))


def install(theme=None, restore_id=None, repair=False, options=None, design=None):
    scheduled = options and options.scheduled_from
    if scheduled:
        schedule.permit(app, scheduled, options.channel)
    step(30, "Checking compatibility and starting Dolphin in isolation",
         "Compatibilité et démarrage isolé de Dolphin")
    restored = None
    if restore_id:
        folder, restored = library.checked(app, restore_id)
        report = {}
        binary = preflight.session(report, CONFIG)
        module = folder / "module"
        preflight.modules(binary, module, read_json(module / "compatibility.json"), report["dolphin"])
        theme = restored["theme"]
    else:
        binary, paths = validate_runtime() if repair else prepare_install()
    current_state = RECORD / "etat.json"
    upgrading = current_state.is_file()
    changed = []
    if upgrading:
        old = read_json(current_state)
        if repair and current_version(old) != VERSION:
            raise RuntimeError(t("Repair requires the matching kit.", "Utilise le kit de la version installée."))
        damaged = [k for k in ASSETS if k in old["fichiers"] and signature(TARGETS[k]) != old["fichiers"][k]]
        if damaged and not repair and not restore_id:
            raise RuntimeError(tr("Restore missing or edited design files before upgrading."))
        if not damaged:
            key = snapshot("restore" if restored else "repair" if repair else "upgrade")
            if key or scheduled:
                library.checked(app, key)
    elif repair:
        raise RuntimeError(t("No installation found.", "Aucune installation détectée."))
    step(52, "Preparing the transaction", "Préparation de la transaction")
    if scheduled:
        schedule.permit(app, scheduled, options.channel)
    with transaction(managed_targets(bool(restored or design))), tempfile.TemporaryDirectory(prefix="installation-", dir=STATE) as temp:
        stage = Path(temp)
        saved = stage / "installation"
        if upgrading:
            copy(RECORD, saved)
            previous = read_json(saved / "etat.json")
            changed = edited_files(previous)
            if not restored:
                keep_previous(saved, previous, changed)
            release_old_settings(previous)
        else:
            saved.mkdir(mode=0o700)
            (saved / "originaux").mkdir(mode=0o700)
            previous = {"reglages": initial_settings(), "vue": get_view(), "vue_installee": None, "fichiers": {}}
            if theme:
                for entry in previous["reglages"]:
                    if (*entry[0], entry[1]) == ("UiSettings", "ColorScheme"):
                        entry[3] = THEMES[theme]
        previous["version"] = restored["version"] if restored else VERSION
        # Only back up each original when first taking ownership, including
        # new shortcuts introduced after this profile was first installed.
        for name in MANAGED_FILES:
            if name not in previous["fichiers"] and exists(TARGETS[name]):
                copy(TARGETS[name], saved / "originaux" / name)
        archive = archive_conflicts([name for name in changed if name != "application"])
        step(65, "Installing design files", "Installation des fichiers du design")
        if not restored:
            copy(ASSETS["module"][1], stage / "module")
            copy(PAYLOAD / "compatibility.json", stage / "module/compatibility.json")
            copy(PAYLOAD / "i18n/fr.json", stage / "module/fr.json")
        for name, old in PREFERENCES.items():
            source = CONFIG / f"dolphin-{old}.ini"
            if not exists(TARGETS[name]) and source.is_file() and not source.is_symlink():
                replace(TARGETS[name], source)
        for name, (destination, source) in ASSETS.items():
            if name != "lanceur":
                payload = stage / "module" if name == "module" else source
                replace(destination, folder / name if restored else payload)
        if not upgrading:
            edit_config(previous["reglages"])
            if previous["vue"] is None:
                previous["vue_installee"] = install_default_view()
        if not exists(TARGETS["sections"]):
            replace(TARGETS["sections"], PAYLOAD / "dolphin-sections.ini")
        replace(LAUNCHER, folder / "lanceur" if restored else ASSETS["lanceur"][1])
        # Do not silently adopt a user's changes as the new factory desktop
        # entry. Its old signature must survive the upgrade for removal.
        if "application" not in changed:
            set_desktop_launcher()
        register_controls()
        previous["repairKit"] = compatibility.fingerprint(app, KIT)
        previous["repairInstaller"] = runtime.digest(KIT / "installer.py")
        for name in MANAGED_FILES:
            if name != "application" or name not in changed:
                previous["fichiers"][name] = signature(TARGETS[name])
        write_json(saved / "etat.json", previous)
        replace(RECORD, saved)
        if restored:
            if any(signature(TARGETS[k]) != restored["files"][k] for k in ASSETS):
                raise ValueError(tr("Could not verify the previous version."))
            library.restore_preferences(app, folder, restored)
            schedule.disable(app)
        elif not repair:
            if design:
                appearance.apply(app, design)
            if upgrading and theme:
                library.set_palette(app, theme)
            values = library.settings(app)
            if options and not scheduled:
                for key in ("channel", "updates", "frequency"):
                    if getattr(options, key) is not None:
                        values[key] = getattr(options, key)
            schedule.configure(app, values)
        step(86, "Testing the installed design", "Test du design installé")
        paths = verify_installed(binary)
    runtime.remember(binary, TARGETS["module"], paths)
    try:
        runtime.update_health(runtime.generation(binary, TARGETS["module"]), reset=True)
    except runtime.ERRORS:
        pass  # The verified installation is already committed.
    if restored:
        return tr("Version %1 restored. Reopen Dolphin.").replace("%1", restored["version"]) + backup_notice(archive)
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
    with transaction(managed_targets()):
        schedule.disable(app)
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


def audit():
    step(15, "Checking session and kit", "Contrôle de la session et du kit")
    result = diagnose()
    if not result.get("error") and result["installed"] and not result["damaged"]:
        step(75, "Testing installed modules", "Test des modules installés")
        try:
            verify_installed(runtime.executable())
        except runtime.ERRORS as e:
            result.update(error=str(e), code="probe", active=False)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", nargs="?", default="gui",
                        choices=("gui", "remove-gui", "diagnose", "build", "install", "uninstall",
                                 "check", "safe", "enable", "rollback", "recover", "audit", "repair", "rebuild", "auto-repair",
                                 "preferences", "backup", "pin", "unpin", "delete", "restore", "theme",
                                 "watch", "scheduled", "releases", "update", "purge", "close-dolphin", "verify-backup",
                                 "customize", "busy"))
    parser.add_argument("--id")
    parser.add_argument("--name", default="")
    parser.add_argument("--pinned", action="store_true")
    parser.add_argument("--retention", type=int, choices=(1, 3, 5))
    parser.add_argument("--updates", choices=("manual", "notify", "auto"))
    parser.add_argument("--frequency", choices=("daily", "weekly"))
    parser.add_argument("--scheduled-from", help=argparse.SUPPRESS)
    parser.add_argument("--channel", choices=("stable", "beta"))
    parser.add_argument("--follow", choices=("yes", "no"))
    parser.add_argument("--reduced", choices=("yes", "no"))
    parser.add_argument("--confirm")
    parser.add_argument("--repair-record", help=argparse.SUPPRESS)
    parser.add_argument("--theme", type=library.theme_key, choices=THEMES)
    parser.add_argument("--design-stdin", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    action = args.action
    if args.scheduled_from and (action != "install" or not args.channel or args.updates or args.frequency or args.theme):
        parser.error("invalid scheduled installation")
    if (args.updates or args.frequency) and action not in ("preferences", "install"):
        parser.error("--updates and --frequency require install or preferences")
    if args.theme and action not in ("theme", "install", "customize"):
        parser.error("--theme requires install, customize or theme")
    if args.design_stdin and (args.scheduled_from or action not in ("install", "customize")):
        parser.error("invalid design request")
    if action == "customize" and not args.design_stdin:
        parser.error("customize requires --design-stdin")
    if os.geteuid() == 0:
        notify(tr("Run the installer as your regular user, without sudo."), error=True)
        return 1
    try:
        if action in ("rebuild", "auto-repair"):
            compatibility.rebuild(app, action == "auto-repair")
            return 0
        if action == "busy":
            print("open" if preflight.active_dolphin(CONFIG) else "closed")
            return 0
        if action in ("watch", "scheduled"):
            os.environ["DOLPHIN_DESIGN_TERMINAL"] = "1"
            if action == "watch":
                return schedule.watch(app)
            schedule.check(app)
            return 0
        if action in ("gui", "remove-gui"):
            return manager(action == "remove-gui")
        if action in ("diagnose", "audit"):
            print(json.dumps(audit() if action == "audit" else diagnose(), ensure_ascii=False))
            return 0
        if action in ("releases", "update"):
            current = current_version(read_json(RECORD / "etat.json")) if (RECORD / "etat.json").is_file() else VERSION
            channel = args.channel or library.settings(app)["channel"]
            if action == "update":
                preflight.session({}, CONFIG)
                return releases.update(app, channel, current, args.confirm)
            print(json.dumps(releases.query(channel, current)))
            return 0
        if action == "close-dolphin":
            preflight.request_close(CONFIG)
            return 0
        if action == "build":
            notify(build_local())
            return 0
        if action == "check":
            runtime.compatible(runtime.executable(), TARGETS["module"], force=True)
            notify(tr("Dolphin startup check passed."))
            return 0
        # Reject unsupported sessions before creating any state. Recovery, safe mode
        # and removal remain accessible if a KDE upgrade breaks the environment.
        design = appearance.request(sys.stdin.buffer) if args.design_stdin else None
        if action in ("install", "enable", "rollback", "restore", "repair", "theme", "customize"):
            step(6, "Checking the session", "Contrôle de la session")
            preflight.session({}, CONFIG)
        if action in ("uninstall", "purge", "safe", "backup") and preflight.active_dolphin(CONFIG):
            raise RuntimeError(t("Close Dolphin first.", "Ferme d’abord Dolphin."))
        if action in MODE_CONTROLS and not JOURNAL.exists() and not (RECORD / "etat.json").is_file():
            notify(tr("Dolphin Design is inactive in this profile."))
            return 0
        STATE.mkdir(parents=True, exist_ok=True, mode=0o700)
        with (STATE / "verrou").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            if args.repair_record:
                if action != "repair":
                    raise RuntimeError("Invalid repair command")
                compatibility.require_unchanged(app, args.repair_record)
            recover()
            if action == "recover":
                message = tr("Recovery complete.")
            elif action == "rollback":
                message = rollback()
            elif action in MODE_CONTROLS:
                message = change_mode(action == "safe")
            elif action in ("install", "restore", "repair"):
                if action == "restore" and not args.id:
                    raise ValueError("Missing backup ID")
                message = install(args.theme, args.id if action == "restore" else None, action == "repair", args, design)
            elif action == "customize":
                if not (RECORD / "etat.json").is_file():
                    raise RuntimeError(t("Install the design first.", "Installe d’abord le design."))
                with transaction(appearance_targets()):
                    appearance.apply(app, design)
                    if args.theme:
                        library.set_palette(app, args.theme)
                message = t("Customization applied.", "Personnalisation appliquée.")
            elif action == "theme":
                with transaction(mode_targets()):
                    library.set_palette(app, args.theme)
                message = t("Theme applied.", "Thème appliqué.")
            elif action == "backup":
                snapshot("manual", args.name, args.pinned)
                message = t("Backup created.", "Sauvegarde créée.")
            elif action == "preferences":
                with transaction(schedule.targets(app)):
                    library.configure(app, args)
                message = t("Preferences saved.", "Préférences enregistrées.")
            elif action == "verify-backup":
                library.checked(app, args.id)
                message = t("Backup verified.", "Sauvegarde vérifiée.")
            elif action in ("pin", "unpin"):
                library.pin(app, args.id, action == "pin")
                message = t("Backup policy updated.", "Conservation mise à jour.")
            elif action == "delete":
                shutil.rmtree(library.folder(app, args.id))
                message = t("Backup deleted.", "Sauvegarde supprimée.")
            elif action == "purge":
                library.purge(app, args.confirm)
                message = t("Manager and design data removed.", "Gestionnaire et données du design supprimés.")
            elif action == "uninstall":
                message = uninstall()
            if action in ("preferences", "backup", "install", "repair", "restore", "rollback"):
                try:
                    library.prune(app)
                except OSError:
                    message += "\n" + t("Older copies retained. Check permissions.",
                                        "Anciennes copies conservées. Vérifie les permissions.")
        if action in ("install", "preferences", "enable") and not args.scheduled_from:
            try:
                schedule.start(app)
            except OSError:
                message += "\n" + t("Checks will start at next sign-in.", "Vérifications à la prochaine connexion.")
    except runtime.ERRORS as error:
        notify(str(error), error=True)
        return 1
    notify(message)
    return 0


if __name__ == "__main__":
    sys.exit(main())
