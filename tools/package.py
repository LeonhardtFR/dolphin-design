"""Build the signed native kit from a clean, built and tested checkout."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import tarfile
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PUBLIC = ROOT / "resources/release.pub"
GENERATED = ("resources/compatibility.json", "resources/dolphin-design-manager",
             "resources/module/folder-icons.so", "resources/module/layout.so")


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT).decode()


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def entries():
    if git("status", "--porcelain"):
        raise SystemExit("Commit changes and check for untracked files first.")
    manifest = json.loads((ROOT / GENERATED[0]).read_text())
    for module in GENERATED[2:]:
        if digest(ROOT / module) != manifest["modules"][Path(module).name]:
            raise SystemExit("Rebuild the compatibility manifest.")
    tracked = git("ls-files", "-z").rstrip("\0").split("\0")
    for name in sorted(set(tracked).union(GENERATED)):
        # Only the galleries used by this release are distributed.
        if name.startswith("docs/2.5/"):
            continue
        path = ROOT / name
        if not path.resolve().is_relative_to(ROOT) or not path.is_file() or path.suffix in (".key", ".pem"):
            raise SystemExit(f"Unexpected file: {name}")
        if path.is_symlink() and (not name.startswith("resources/DolphinColorIcons/") or os.path.isabs(os.readlink(path))):
            raise SystemExit(f"Unexpected link: {name}")
        data = path.read_bytes()
        if any(s in data for s in (os.fsencode(Path.home()), os.fsencode(ROOT), b"-----BEGIN " + b"PRIVATE KEY-----")):
            raise SystemExit(f"Check contents of {name}")
        yield path, name


def archive(target, prefix):
    with target.open("xb") as file, gzip.GzipFile(filename="", mode="wb", fileobj=file, mtime=0) as gz, \
            tarfile.open(fileobj=gz, mode="w|") as tar:
        for path, name in entries():
            entry = tar.gettarinfo(path, arcname=prefix + "/" + name)
            entry.mtime = entry.uid = entry.gid = 0
            entry.uname = entry.gname = ""
            if entry.issym():
                entry.mode = 0o777
                tar.addfile(entry)
            elif entry.isfile():
                entry.mode = 0o755 if entry.mode & 0o111 else 0o644
                with path.open("rb") as stream:
                    tar.addfile(entry, stream)
            else:
                raise ValueError(name)


def sign(file, key):
    sig = file.with_name(file.name + ".sig")
    subprocess.run(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", file, "-out", sig], check=True)
    subprocess.run(["openssl", "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", PUBLIC,
                    "-in", file, "-sigfile", sig], check=True)
    return sig


def package(key, out):
    if key.resolve().is_relative_to(ROOT) or key.stat().st_mode & 0o077:
        raise SystemExit("Keep the private key outside this checkout with mode 0600.")
    version = re.search(r'^VERSION = "([0-9a-z.-]+)"$', (ROOT / "installer.py").read_text(), re.M)[1]
    prefix = "dolphin-design-" + version
    dist = platform.freedesktop_os_release()
    target = dist["ID"] + dist.get("VERSION_ID", "") + "-" + platform.machine()
    if not re.fullmatch(r"[a-zA-Z0-9._-]+", target):
        raise SystemExit("Invalid system ID.")
    stem = prefix + "-" + target
    if out.exists():
        raise SystemExit("Choose a new output directory.")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        stage = Path(temp) / "artifacts"
        stage.mkdir()
        kit = stage / (stem + ".tar.gz")
        archive(kit, prefix)
        sig = sign(kit, key)
        app = stage / (stem + ".run")
        app.write_bytes(b"#!/usr/bin/python3 -I\n")
        with zipfile.ZipFile(app, "a") as z:
            for name, file in (("__main__.py", ROOT / "tools/standalone.py"), ("release.pub", PUBLIC),
                               ("kit.sig", sig), ("kit.tar.gz", kit)):
                z.writestr(zipfile.ZipInfo(name), file.read_bytes())
        app.chmod(0o755)
        sign(app, key)
        sums = "".join(f"{digest(p)}  {p.name}\n" for p in sorted(stage.iterdir()))
        (stage / "SHA256SUMS").write_text(sums)
        stage.rename(out)
        print(sums, end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    package(args.key, args.output)
