"""Entry point of the native Dolphin Design Python zip application."""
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
    elif shutil.which("notify-send"):
        subprocess.run(["notify-send", "Dolphin Design", message])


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
        # Report early failures here too, before the Qt manager can show a dialog.
        result = subprocess.call([sys.executable, "-B", kit / "installer.py", "gui"], cwd=kit,
                                 env=dict(os.environ, DOLPHIN_DESIGN_TERMINAL="1"))
        if result:
            raise RuntimeError(text(
                "The manager could not start. Check Qt 6 Widgets. For a local build, install CMake, a C++ compiler and Qt 6 development files.",
                "Le gestionnaire n’a pas démarré. Vérifie Qt 6 Widgets. Pour une compilation locale, il faut CMake, un compilateur C++ et les fichiers de développement Qt 6."))
        return 0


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
