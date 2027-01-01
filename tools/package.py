"""Build the signed native kit from a clean, built and tested checkout."""
import argparse
import base64
import gzip
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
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


def include_in_kit(name, version):
    # The manager only uses the current gallery. Historical screenshots
    # should stay in the repository, not in every download and backup.
    return (not name.startswith("docs/") or name in ("docs/guide.md", "docs/guide.fr.md") or
            re.fullmatch(r"docs/" + re.escape(version) + r"/(onyx|graphite|slate|porcelain)-(en|fr)\.png", name) is not None)


def entries(version):
    if git("status", "--porcelain"):
        raise SystemExit("Commit changes and check for untracked files first.")
    manifest = json.loads((ROOT / GENERATED[0]).read_text())
    for module in GENERATED[2:]:
        if digest(ROOT / module) != manifest["modules"][Path(module).name]:
            raise SystemExit("Rebuild the compatibility manifest.")
    tracked = git("ls-files", "-z").rstrip("\0").split("\0")
    for name in sorted(set(tracked).union(GENERATED)):
        if not include_in_kit(name, version):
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


def archive(target, prefix, *, sources=False):
    with target.open("xb") as file, gzip.GzipFile(filename="", mode="wb", fileobj=file, mtime=0) as gz, \
            tarfile.open(fileobj=gz, mode="w|") as tar:
        for path, name in entries(prefix.removeprefix("dolphin-design-")):
            if sources and name in GENERATED:
                continue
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


def desktop_installer(app):
    """A local KDE launcher with the exact signed .run as its only payload."""
    source = (ROOT / "tools/desktop.py").read_text(encoding="utf-8")
    if source.count("BUNDLE_SHA256") != 1 or any(ch in source for ch in ('"', "\\", "$", "%", chr(96))):
        raise ValueError("Check desktop Exec quoting before packaging.")
    # One quoted argument, with Desktop Entry string escapes. %k is a separate
    # argument so spaces or metacharacters in a download name remain literal.
    code = source.replace("BUNDLE_SHA256", digest(app)).replace("\n", r"\n")
    desktop = app.with_suffix(".desktop")
    desktop.write_text(
        "[Desktop Entry]\nType=Application\n"
        "Name=Install Dolphin Design\nName[fr]=Installer Dolphin Design\n"
        "Comment=Check compatibility and open the installer\n"
        "Comment[fr]=Vérifier la compatibilité et ouvrir l’installateur\n"
        "Icon=preferences-desktop-theme\nTerminal=false\nCategories=Settings;DesktopSettings;\n"
        'Exec=python3 -I -c "' + code + '" %k\n',
        encoding="utf-8",
    )
    # KConfig reads .desktop files while browsing. Avoid a multi-megabyte
    # config value and keep each ignored comment short, including its prefix.
    with app.open("rb") as src, desktop.open("ab") as out:
        while block := src.read(3 * 1000):
            out.write(b"# DD-Bundle:" + base64.b64encode(block) + b"\n")
    return desktop


def application(app, kit, sig):
    app.write_bytes(b"#!/usr/bin/python3 -I\n")
    with zipfile.ZipFile(app, "a") as z:
        for name, file in (("__main__.py", ROOT / "tools/standalone.py"), ("release.pub", PUBLIC),
                           ("kit.sig", sig), ("kit.tar.gz", kit)):
            z.writestr(zipfile.ZipInfo(name), file.read_bytes())
    app.chmod(0o755)


def kde_launcher(key, out, kit, prefix):
    """Add a portable front end without reissuing any already published assets."""
    if out.exists():
        raise SystemExit("Choose a new output directory.")
    sig = kit.with_name(kit.name + ".sig")
    subprocess.run(["openssl", "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", PUBLIC,
                    "-in", kit, "-sigfile", sig], check=True)
    with tarfile.open(kit, "r:gz") as src:
        for name in (*GENERATED, "build.sh", "src/dolphin-layout.cpp", "resources/preflight.py",
                     "tests/profile.py", "installer.py", "resources/release.pub"):
            item = src.getmember(prefix + "/" + name)
            if not item.isfile() or not item.size:
                raise ValueError(name)
            if name in ("installer.py", "resources/release.pub", "resources/preflight.py"):
                if src.extractfile(item).read() != (ROOT / name).read_bytes():
                    raise ValueError(name)
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        stage = Path(temp) / "artifacts"
        stage.mkdir()
        app = Path(temp) / (prefix + "-kde.run")
        application(app, kit, sig)
        desktop = desktop_installer(app)
        desktop = desktop.rename(stage / desktop.name)
        sign(desktop, key)
        sums = "".join(f"{digest(p)}  {p.name}\n" for p in sorted(stage.iterdir()))
        (stage / "SHA256SUMS-kde").write_text(sums, encoding="utf-8")
        stage.rename(out)


def package(key, out, *, kde_from=None):
    if key.is_symlink() or key.resolve().is_relative_to(ROOT) or key.stat().st_mode & 0o077:
        raise SystemExit("Keep the private key outside this checkout with mode 0600.")
    version = re.search(r'^VERSION = "([0-9a-z.-]+)"$', (ROOT / "installer.py").read_text(), re.M)[1]
    prefix = "dolphin-design-" + version
    if kde_from:
        return kde_launcher(key, out, kde_from, prefix)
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
        source = stage / (prefix + "-source.tar.gz")
        archive(source, prefix, sources=True)
        sign(source, key)
        shutil.copyfile(PUBLIC, stage / "release.pub")
        # Managers through 2.7.5 only discover exact names or linux-ARCH.
        # Only the build architecture receives native modules. Other aliases
        # are signed source archives and compile on the receiving computer.
        for arch in sorted({platform.machine(), "x86_64", "aarch64"}):
            alias = stage / (prefix + "-linux-" + arch + ".tar.gz")
            original = kit if arch == platform.machine() else source
            if alias != kit:
                for extension in ("", ".sig"):
                    shutil.copyfile(str(original) + extension, str(alias) + extension)
        app = stage / (stem + ".run")
        application(app, kit, sig)
        sign(app, key)
        desktop = desktop_installer(app)
        sign(desktop, key)
        # Keep older platform-specific download links working.
        for ext in ("", ".sig"):
            shutil.copyfile(str(desktop) + ext, stage / (prefix + "-kde.desktop" + ext))
        sums = "".join(f"{digest(p)}  {p.name}\n" for p in sorted(stage.iterdir()))
        (stage / "SHA256SUMS").write_text(sums)
        stage.rename(out)
        print(sums, end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--kde-from", type=Path, help="Reuse a previously signed native kit with sources")
    args = parser.parse_args()
    package(args.key, args.output, kde_from=args.kde_from)
