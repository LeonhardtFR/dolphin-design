"""Entry point of the native Dolphin Design Python zip application."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile


def main():
    if os.geteuid() == 0:
        raise ValueError("Run Dolphin Design without sudo.")
    if sys.argv[1:] not in ([], ["--check"]):
        raise ValueError("Expected no arguments or --check.")
    if sys.version_info < (3, 11) or not hasattr(tarfile, "data_filter"):
        raise ValueError("Update Python 3.11+ to a version with tarfile.data_filter.")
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
        return subprocess.call([sys.executable, "-B", kit / "installer.py", "gui"], cwd=kit)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, tarfile.TarError, zipfile.BadZipFile, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        if len(sys.argv) == 1 and shutil.which("kdialog") and os.geteuid():
            fr = (os.getenv("LANGUAGE") or os.getenv("LANG", "")).startswith("fr")
            message = ("Échec de la vérification. Vérifie le fichier, Python et OpenSSL 3." if fr else
                       "Verification failed. Check the file, Python and OpenSSL 3.")
            subprocess.run(["kdialog", "--title", "Dolphin Design", "--error", message])
        sys.exit(1)
