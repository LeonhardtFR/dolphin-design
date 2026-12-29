"""Verify the bundled kit, adapt it to the local Plasma session and open the manager."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile


def text(en, fr):
    lang = (os.getenv("DOLPHIN_DESIGN_LANGUAGE") or os.getenv("LANGUAGE")
            or os.getenv("LC_ALL") or os.getenv("LANG", ""))
    return fr if lang.lower().startswith("fr") else en


def report(message):
    print(message, file=sys.stderr)
    if sys.argv[1:] or not os.geteuid():
        return
    if shutil.which("kdialog"):
        subprocess.run(["kdialog", "--title", "Dolphin Design", "--error", message])
    elif shutil.which("zenity"):
        subprocess.run(["zenity", "--error", "--title=Dolphin Design", "--text", message])
    elif shutil.which("notify-send"):
        subprocess.run(["notify-send", "Dolphin Design", message])


def build_notice():
    message = text(
        "This computer needs a local build. Compile and test the bundled sources before opening "
        "the installer? This takes a few minutes. No system packages will be installed.",
        "Cet ordinateur nécessite une compilation locale. Compiler et tester les sources incluses "
        "avant d’ouvrir le gestionnaire ? Compte quelques minutes. Aucun paquet système ne sera installé.")
    if shutil.which("kdialog"):
        answer = subprocess.run(["kdialog", "--title", "Dolphin Design", "--yesno", message])
    elif shutil.which("zenity"):
        answer = subprocess.run(["zenity", "--question", "--title=Dolphin Design", "--text", message])
    else:
        # A local build only uses the temporary kit. The manager still asks before installing.
        answer = None
    if answer is not None and answer.returncode:
        if answer.returncode != 1:
            raise RuntimeError(text("Cannot display the build dialog.", "Impossible d’afficher la demande de compilation."))
        return False
    progress = text("Building and testing… The manager will open when the checks pass.",
                    "Compilation et tests en cours… Le gestionnaire s’ouvrira après les contrôles.")
    print(progress, flush=True)
    if shutil.which("kdialog") or shutil.which("notify-send"):
        try:
            if shutil.which("kdialog"):
                subprocess.Popen(["kdialog", "--title", "Dolphin Design", "--passivepopup", progress, "8"],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            else:
                subprocess.run(["notify-send", "Dolphin Design", progress], timeout=6)
        except (OSError, subprocess.TimeoutExpired):
            pass
    return True


def compatible(i, binary, series):
    """Probe only this kit, never a foreign executable or the user's live session."""
    program = i.PAYLOAD / "dolphin-design-manager"
    if not program.is_file():
        raise RuntimeError(text("Incomplete kit. Download the installer again.",
                                "Kit incomplet. Télécharge à nouveau le lanceur."))
    if i.preflight.elf(binary) != i.preflight.elf(program):
        raise i.preflight.Blocked("build", "Different CPU architecture.", "Architecture différente.")
    i.preflight.manager_probe(program)
    i.preflight.modules(binary, i.PAYLOAD / "module", i.read_json(i.PAYLOAD / "compatibility.json"), series)


def prepare(i):
    # Opening this file in Dolphin normally leaves a window open. The manager
    # will wait for it to close before installation. Keep every other blocker.
    info = {}
    try:
        binary = i.preflight.session(info, i.CONFIG)
    except i.preflight.Blocked as error:
        if error.code != "open":
            raise
        binary = i.runtime.executable()
        missing = [c for c in ("kreadconfig6", "kwriteconfig6", "ldd") if not shutil.which(c)]
        if missing:
            raise RuntimeError(text("Missing tools: ", "Outils manquants : ") + ", ".join(missing)) from error
    try:
        compatible(i, binary, info["dolphin"])
        return True
    except i.preflight.Blocked as error:
        if error.code != "build" or not i.has_sources():
            raise
    problem = i.preflight.build_problem()
    if problem:
        raise RuntimeError(problem + "\n" + text(
            "A local build also needs Qt 6.8+ (including PDF), KF6 KIO and Solid development files.",
            "La compilation nécessite aussi les fichiers de développement Qt 6.8+ (dont PDF), KF6 KIO et Solid."))
    if not build_notice():
        return False
    i.compile_kit()
    # Do not retry indefinitely if the new modules still fail their startup check.
    compatible(i, binary, info["dolphin"])
    return True


def launch(kit):
    # Import the preflight code only after checking the project signature.
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(kit))
    import installer
    if Path(installer.__file__).resolve() != kit.resolve() / "installer.py":
        raise RuntimeError(text("Unexpected installer location.", "Emplacement du gestionnaire inattendu."))
    if not prepare(installer):
        return 0
    result = subprocess.call([sys.executable, "-B", kit / "installer.py", "gui"], cwd=kit,
                             env=dict(os.environ, DOLPHIN_DESIGN_TERMINAL="1"))
    if result:
        raise RuntimeError(text(
            "The manager could not start. Check Qt 6 Widgets and the Wayland or X11 platform plugin.",
            "Le gestionnaire n’a pas démarré. Vérifie Qt 6 Widgets et le module de plateforme Wayland ou X11."))
    return 0


def main():
    if os.geteuid() == 0:
        raise ValueError("Run Dolphin Design without sudo.")
    if sys.argv[1:] not in ([], ["--check"]):
        raise ValueError("Expected no arguments or --check.")
    if sys.version_info < (3, 11) or not hasattr(tarfile, "data_filter"):
        raise RuntimeError(text("Update Python to 3.11 or later with tarfile.data_filter.",
                                "Mets Python à jour vers une version 3.11 ou supérieure avec tarfile.data_filter."))
    if not shutil.which("openssl"):
        raise RuntimeError(text("OpenSSL 3 or later is required to verify the kit.",
                                "OpenSSL 3 ou supérieur est nécessaire pour vérifier le kit."))
    cache = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dolphin-design-", dir=cache) as tmp:
        folder = Path(tmp)
        with zipfile.ZipFile(sys.argv[0]) as bundle:
            for name in ("release.pub", "kit.tar.gz", "kit.sig"):
                with bundle.open(name) as src, (folder / name).open("xb") as dst:
                    shutil.copyfileobj(src, dst)
        subprocess.run(["openssl", "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", "release.pub",
                        "-sigfile", "kit.sig", "-in", "kit.tar.gz"], cwd=folder, check=True, timeout=30)
        with tarfile.open(folder / "kit.tar.gz", "r:gz") as src:
            src.extractall(folder / "kit", filter="data")
        kit, = (folder / "kit").iterdir()
        if (kit / "resources/release.pub").read_bytes() != (folder / "release.pub").read_bytes():
            raise ValueError("Public key mismatch.")
        if sys.argv[1:]:
            return 0
        try:
            return launch(kit)
        except (OSError, KeyError, ValueError, subprocess.SubprocessError) as error:
            raise RuntimeError(text("Compatibility check failed. Check Qt, KDE and the local build tools.",
                                    "Échec des contrôles. Vérifie Qt, KDE et les outils de compilation.")) from error


if __name__ == "__main__":
    try:
        sys.exit(main())
    except RuntimeError as error:
        report(str(error))
        sys.exit(1)
    except (OSError, ValueError, KeyError, EOFError, tarfile.TarError, zipfile.BadZipFile, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        report(text("Verification failed. Check the download and OpenSSL 3.",
                    "Échec de la vérification. Vérifie le fichier téléchargé et OpenSSL 3."))
        sys.exit(1)
