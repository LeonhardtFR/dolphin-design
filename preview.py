#!/usr/bin/env python3
"""Try the built modules against sample files, with no installation or profile reuse."""

from pathlib import Path
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from contextlib import ExitStack

sys.dont_write_bytecode = True
from resources.module import runtime

ROOT = Path(__file__).resolve().parent
RES = ROOT / "resources"


def make_profile(home, *, onyx=True):
    # All settings and data are private to this process. Leave XDG_RUNTIME_DIR
    # intact for the caller's Wayland socket, but never attach to their session bus.
    env = dict(os.environ, HOME=str(home), DBUS_SESSION_BUS_ADDRESS=f"unix:path={home}/absent",
               DOLPHIN_DESIGN_TERMINAL="1")
    for key in ("SESSION_MANAGER", "DOLPHIN_DESIGN_PROBE", "KDE_SESSION_UID"):
        env.pop(key, None)
    for key, rel in [("XDG_CONFIG_HOME", ".config"), ("XDG_DATA_HOME", ".local/share"),
                     ("XDG_STATE_HOME", ".local/state"), ("XDG_CACHE_HOME", ".cache")]:
        (home / rel).mkdir(parents=True)
        env[key] = str(home / rel)
    data = home / ".local/share"
    (data / "icons").mkdir()
    (data / "icons/DolphinColorIcons").symlink_to(RES / "DolphinColorIcons", target_is_directory=True)
    # Make the same artwork available even without a translation catalogue.
    artwork = data / "dolphin-design-kit/resources"
    (artwork / "module").mkdir(parents=True)
    shutil.copyfile(RES / "manager-icon.svg", artwork / "manager-icon.svg")
    for image in (RES / "module").glob("*.svg"):
        shutil.copyfile(image, artwork / "module" / image.name)
    (data / "color-schemes").mkdir()
    for source, target in (("GraphiteV3", "GraphiteV3"), ("Slate", "Ardoise"), ("Porcelain", "Porcelaine"),
                           ("Explorer11", "Explorer11")):
        (data / f"color-schemes/Dolphin{target}.colors").symlink_to(RES / f"Dolphin{source}.colors")
    scheme = "DolphinExplorer11" if onyx else "DolphinGraphiteV3"
    (home / ".config/dolphinrc").write_text(
        "[General]\nRememberOpenedTabs=false\nConfirmClosingMultipleTabs=false\n"
        f"[UiSettings]\nColorScheme={scheme}\n[Icons]\nTheme=DolphinColorIcons\n"
        "[IconsMode]\nIconSize=48\nPreviewSize=48\n[DetailsMode]\nIconSize=32\n")
    return env


def samples(home):
    fr = runtime.language() == "fr"
    folders = ["Documents", "Images", "Archives", "Projets" if fr else "Projects",
               "Musique" if fr else "Music", "Vidéos" if fr else "Videos"]
    for folder in folders:
        (home / folder).mkdir()
    title = "Bienvenue" if fr else "Welcome"
    text = ("Aperçu de Dolphin Design 2.12.1\n\nCe profil est temporaire. Ne déplacez pas de vrais fichiers ici.\n"
            "Espace ouvre un aperçu. Clic droit sur un onglet pour créer un groupe ou l’épingler.\n"
            "Choisissez votre thème dans Design → Apparence.\n"
            "Ouvrez Affichage pour choisir une couleur de dossier ou configurer le design.\n"
            if fr else "Dolphin Design 2.12.1 preview\n\nTemporary profile. Do not move real files here.\n"
            "Press Space to preview a file. Right-click a tab to pin it or create a group.\n"
            "Choose a theme under Design → Appearance.\n"
            "Use View to color a folder or configure the design.\n")
    (home / f"{title}.txt").write_text(text)
    for name in ("A", "B", "C"):
        (home / "Documents" / f"Demo {name}.txt").write_text(text)
    if (ROOT / "docs/graphite.png").exists():
        shutil.copyfile(ROOT / "docs/graphite.png", home / "Images/Graphite.png")
    (home / ".config/user-dirs.dirs").write_text("".join(
        f'XDG_{key}_DIR="$HOME/{folders[i]}"\n'
        for key, i in [("DOCUMENTS", 0), ("PICTURES", 1), ("MUSIC", 4), ("VIDEOS", 5)]))
    colors = {str(home / folders[2]): "#a484ec", str(home / folders[3]): "#35b8ac"}
    (home / ".config/dolphin-folder-colors.json").write_text(json.dumps(colors))
    return [home / "Documents", home / "Images", home]


def start(home, module, env, folders, *, driver=None):
    binary = runtime.executable()
    with ExitStack() as stack:
        paths = [module / name for name in runtime.MODULES]
        if driver:
            paths.append(driver)
        fds = tuple(stack.enter_context(path.open("rb")).fileno() for path in paths)
        runtime.overlay(env, RES / "i18n", [f"/proc/self/fd/{fd}" for fd in fds])
        return subprocess.run([binary, "-stylesheet", RES / "module/style.qss", "--new-window", *folders],
                              env=env, cwd=home, pass_fds=fds, timeout=50 if driver else None).returncode


def preview_kit():
    # Keep a preview-only build separate from the installer's resources.
    for root in (RES, ROOT / "build/preview-2.12.1", ROOT / "build/preview"):
        if (root / "compatibility.json").is_file() and all(
                (root / "module" / name).is_file() for name in (*runtime.MODULES, "style.qss")):
            return root
    sys.exit("Build first with ./build.sh or use the compiled kit.")


def sample_files(home):
    # Detect files brought in during a demo, including replacements and links.
    # Do not follow symlinks or inspect the contents of the user's files.
    found = {}
    def visit(folder):
        for path in folder.iterdir():
            if folder == home and path.name in (".config", ".cache", ".local"):
                continue
            stat = path.lstat()
            if not path.is_symlink() and path.is_dir():
                found[path] = (stat.st_dev, stat.st_ino)
                visit(path)
            else:
                found[path] = (stat.st_dev, stat.st_ino, stat.st_size, stat.st_mtime_ns)
    visit(home)
    return found


def samples_unchanged(home, initial):
    try:
        if (home / ".local/share/Trash/files").is_dir() and any((home / ".local/share/Trash/files").iterdir()):
            return False
        return all(initial.get(path) == stamp for path, stamp in sample_files(home).items())
    except (OSError, RecursionError):
        return False


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    themes = parser.add_mutually_exclusive_group()
    themes.add_argument("--onyx", dest="onyx", action="store_true", help="Preview Onyx (default)")
    themes.add_argument("--graphite", dest="onyx", action="store_false", help="Preview Graphite")
    themes.add_argument("--explorer", dest="onyx", action="store_true", help=argparse.SUPPRESS)
    parser.set_defaults(onyx=True)
    args = parser.parse_args(argv)
    root = preview_kit()
    module = root / "module"
    try:
        runtime.validate(runtime.executable(), module, json.loads((root / "compatibility.json").read_text()), force=True)
    except runtime.ERRORS as exc:
        sys.exit(f"Incompatible build: {exc}")
    home = Path(tempfile.mkdtemp(prefix="dolphin-design-preview-"))
    fr = runtime.language() == "fr"
    initial = None
    try:
        env = make_profile(home, onyx=args.onyx)
        folders = samples(home)
        if args.onyx:
            computer = home / ".local/share/dolphin/locations/Ce PC"
            computer.mkdir(parents=True, exist_ok=True)
            folders = [computer, home / "Documents"]
        initial = sample_files(home)
        print("Profil temporaire. N’y déplacez aucun vrai fichier." if fr else
              "Temporary profile. Keep real files out of this folder.", home, flush=True)
        return start(home, module, env, folders)
    finally:
        if initial is None or samples_unchanged(home, initial):
            shutil.rmtree(home)
        else:
            print("Fichiers nouveaux ou modifiés. Dossier temporaire conservé dans" if fr else
                  "New or changed files. Temporary folder kept at", home, file=sys.stderr)


if __name__ == "__main__":
    sys.exit(main())
