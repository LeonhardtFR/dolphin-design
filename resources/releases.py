"""GitHub release discovery and verification with a project Ed25519 public key."""
import json
from pathlib import Path, PurePosixPath
import platform
import re
import subprocess
import sys
import tarfile
import tempfile
import urllib.error
import urllib.parse
import urllib.request

from .library import t
from .module import runtime

REPO = "LeonhardtFR/dolphin-design"
API = f"https://api.github.com/repos/{REPO}/releases?per_page=50"
ALLOWED = {"api.github.com", "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}
MAX_BYTES = 64 * 1024 * 1024
TAG = re.compile(r"v?(\d+)\.(\d+)\.(\d+)(?:-(alpha|beta|rc)[.-]?(\d+))?")


def rank(version):
    m = TAG.fullmatch(version)
    if not m:
        return ()
    a, b, c, stage, n = m.groups()
    return int(a), int(b), int(c), ("alpha", "beta", "rc", None).index(stage), int(n or 0)


class Redirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urllib.parse.urlsplit(newurl)
        if url.scheme != "https" or url.netloc not in ALLOWED:
            raise ValueError("Invalid release host")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def fetch(url, limit):
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "Dolphin-Design-Manager"})
        with urllib.request.build_opener(Redirect).open(req, timeout=15) as stream:
            data = stream.read(limit + 1)
            if len(data) > limit:
                raise ValueError("Release too large")
            return data
    except (OSError, urllib.error.URLError) as ex:
        raise RuntimeError(t("GitHub is unavailable. Try again later. Local backups still work.",
                             "GitHub est indisponible. Réessaie plus tard. Les sauvegardes locales restent accessibles.")) from ex


def latest(rows, channel, current):
    acceptable = []
    for row in rows:
        tag = row["tag_name"]
        score = rank(tag)
        if row.get("draft") or not score:
            continue
        if channel == "stable" and (row.get("prerelease") or score[3] < 3):
            continue
        acceptable.append((score, row))
    if not acceptable:
        return {"available": False}
    score, row = max(acceptable, key=lambda x: x[0])
    tag = row["tag_name"]
    ver = tag.removeprefix("v")
    local = rank(current)
    # A beta user may explicitly return to stable. Never implicitly downgrade a stable kit.
    if score <= local and not (channel == "stable" and local[3] < 3):
        return {"available": False}
    notes = (row.get("body") or "")[:16000]
    result = dict(available=True, version=ver, notes=notes, url=f"https://github.com/{REPO}/releases/tag/{tag}")
    try:
        os_info = platform.freedesktop_os_release()
    except OSError:
        os_info = {}
    dist = os_info.get("ID", "") + os_info.get("VERSION_ID", "")
    machine = platform.machine()
    names = [f"dolphin-design-{ver}-{dist}-{machine}.tar.gz",
             f"dolphin-design-{ver}-linux-{machine}.tar.gz"]
    for name in names:
        url = f"https://github.com/{REPO}/releases/download/{tag}/{name}"
        for asset in row.get("assets", []):
            digest = asset.get("digest") or ""
            if (asset["name"] == name and asset.get("browser_download_url") == url
                    and re.fullmatch("sha256:[0-9a-f]{64}", digest) and 0 < asset["size"] <= MAX_BYTES):
                signature = url + ".sig"
                if any(a.get("name") == name + ".sig" and a.get("browser_download_url") == signature
                       and a.get("size") == 64 for a in row.get("assets", [])):
                    return dict(result, digest=digest[7:], size=asset["size"], download=url, signature=signature)
    return result


def query(channel, current):
    return latest(json.loads(fetch(API, 4 * 1024 * 1024)), channel, current)


def unpack(archive, target, version):
    prefix = "dolphin-design-" + version
    try:
        tar = tarfile.open(archive, "r:gz")
    except tarfile.TarError as error:
        raise ValueError(t("Invalid kit.", "Archive non valide.")) from error
    with tar as src:
        seen = set()
        total = 0
        for member in src:
            path = PurePosixPath(member.name)
            total += member.size
            icon = PurePosixPath(prefix, "resources/DolphinColorIcons")
            if (len(seen) >= 5000 or total > 160 * 1024 * 1024 or path in seen
                    or not path.parts or path.parts[0] != prefix or ".." in path.parts
                    or not (member.isfile() or member.isdir() or member.issym() and path.is_relative_to(icon))
                    or member.mode & 0o7000):
                raise ValueError("Invalid kit entry")
            seen.add(path)
        if not hasattr(tarfile, "data_filter"):
            raise RuntimeError(t("Update Python before extracting this kit.", "Mets Python à jour avant l’extraction."))
        src.extractall(target, filter="data")
    kit = target / prefix
    script = kit / "installer.py"
    if not re.search(r'^VERSION = "' + re.escape(version) + r'"$', script.read_text(), re.M):
        raise ValueError("Release version mismatch")
    return script


def verify_signature(archive, signature):
    key = Path(__file__).with_name("release.pub")
    if len(signature) != 64 or not key.is_file() or key.is_symlink():
        raise ValueError(t("Missing signature or public key.", "Signature ou clé publique manquante."))
    sig = archive.with_suffix(".sig")
    sig.write_bytes(signature)
    verify = ["openssl", "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", str(key),
              "-sigfile", str(sig), "-in", str(archive)]
    try:
        subprocess.run(verify, capture_output=True, timeout=30, check=True)
    except FileNotFoundError as e:
        raise RuntimeError(t("OpenSSL 3 or later is required.", "OpenSSL 3 ou supérieur est requis.")) from e
    except subprocess.CalledProcessError as e:
        raise ValueError(t("Invalid release signature.", "Signature de la version non valide.")) from e


def update(i, channel, current, expected, *, scheduled=False):
    info = query(channel, current)
    if (not expected or info.get("digest") != expected or not info.get("signature")
            or (scheduled and rank(info["version"]) <= rank(current))):
        raise ValueError(t("Release changed. Check for updates again.", "Publication modifiée. Relance la vérification."))
    i.step(12, "Downloading the verified release", "Téléchargement de la version")
    with tempfile.TemporaryDirectory(prefix="dolphin-release-") as tmp:
        archive = Path(tmp) / "kit.tar.gz"
        archive.write_bytes(fetch(info["download"], info["size"]))
        if runtime.digest(archive) != expected or archive.stat().st_size != info["size"]:
            raise ValueError(t("Damaged archive. Nothing installed.", "Archive endommagée. Aucune installation."))
        verify_signature(archive, fetch(info["signature"], 64))
        i.step(24, "Checking the archive", "Vérification de l’archive")
        try:
            script = unpack(archive, Path(tmp), info["version"])
        except (tarfile.TarError, EOFError) as error:
            raise ValueError(t("Invalid kit.", "Archive non valide.")) from error
        # The new installer owns its own lock, preflight, journal and automatic rollback.
        command = [sys.executable, "-B", script, "install"]
        if scheduled:
            command += ["--scheduled-from", current, "--channel", channel]
        result = subprocess.run(command, cwd=script.parent)
        return result.returncode
