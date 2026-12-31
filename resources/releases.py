"""GitHub release discovery and verification with a project Ed25519 public key."""
import http.client
import json
import os
import shutil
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

from . import preflight
from .library import t
from .module import runtime

REPO = "LeonhardtFR/dolphin-design"
API = f"https://api.github.com/repos/{REPO}/releases?per_page=50"
ALLOWED = {"api.github.com", "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}
MAX_BYTES = 64 * 1024 * 1024
TAG = re.compile(r"v?(\d+)\.(\d+)\.(\d+)(?:-(alpha|beta|rc)[.-]?(\d+))?")


def rank(version):
    m = TAG.fullmatch(version) if isinstance(version, str) and len(version) <= 96 else None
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
    except (OSError, http.client.HTTPException) as ex:
        raise RuntimeError(t("GitHub is unavailable. Try again later. Local backups still work.",
                             "GitHub est indisponible. Réessaie plus tard. Les sauvegardes locales restent accessibles.")) from ex


def notes_text(markdown):
    """Readable plain text for Qt. Never render remote HTML or load embedded images."""
    lines = []
    for line in markdown.replace("\r", "").splitlines():
        # The release navigation row duplicates the manager's own actions.
        if line.count("](https://github.com/") >= 2 and "releases/download/" in line:
            continue
        line = re.sub(r"!?\[([^\]\n]*)\]\(https?://[^)\s]+\)", r"\1", line)
        line = re.sub(r"https?://\S+", "", line)
        line = re.sub(r"<[^>]*>", "", line)
        line = line.replace("**", "").replace("__", "").replace("\x60", "").strip()
        line = re.sub(r"^[-*+] +", "•  ", line)
        if line or (lines and lines[-1]):
            lines.append(line)
    return "\n".join(lines).strip()


def candidates(rows, channel):
    if not isinstance(rows, list):
        return []
    accepted = []
    for row in rows:
        if not isinstance(row, dict) or not isinstance(row.get("tag_name"), str):
            continue
        score = rank(row["tag_name"])
        if row.get("draft") or not score:
            continue
        if channel == "stable" and (row.get("prerelease") or score[3] < 3):
            continue
        accepted.append((score, row))
    return accepted


def latest(rows, channel, current):
    acceptable = candidates(rows, channel)
    if not acceptable:
        return {"available": False}
    score, row = max(acceptable, key=lambda x: x[0])
    tag = row["tag_name"]
    ver = tag.removeprefix("v")
    local = rank(current)
    # A beta user may explicitly return to stable. Never implicitly downgrade a stable kit.
    if score <= local and not (channel == "stable" and local[3] < 3):
        return {"available": False, "latest": ver}
    notes = row["body"][:16000] if isinstance(row.get("body"), str) else ""
    result = dict(available=True, version=ver, notes=notes_text(notes), url=f"https://github.com/{REPO}/releases/tag/{tag}")
    return choose_kit(result, row, tag)


def choose_kit(result, row, tag):
    """Match a signed native kit, the Linux bridge or architecture-neutral sources."""
    try:
        info = platform.freedesktop_os_release()
    except OSError:
        info = {}
    dist = info.get("ID", "") + info.get("VERSION_ID", "")
    machine = platform.machine()
    version = result["version"]
    result["target"] = " · ".join(filter(None, (info.get("ID", "Linux"), info.get("VERSION_ID"), machine)))
    names = []
    for kind, suffix in (("native", f"{dist}-{machine}"), ("linux", f"linux-{machine}"), ("source", "source")):
        if re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9._-]*", suffix):
            names.append((kind, f"dolphin-design-{version}-{suffix}.tar.gz"))
    raw = row.get("assets")
    assets = {a["name"]: a for a in (raw if isinstance(raw, list) else ())
              if isinstance(a, dict) and isinstance(a.get("name"), str)}
    problems = []
    matches = {}
    for kind, name in names:
        url = f"https://github.com/{REPO}/releases/download/{tag}/{name}"
        asset = assets.get(name)
        if not asset:
            continue
        digest = asset.get("digest")
        size = asset.get("size")
        sig = assets.get(name + ".sig", {})
        if asset.get("browser_download_url") != url or type(size) is not int or not 0 < size <= MAX_BYTES:
            problems.append(t("Invalid kit URL or size", "Adresse ou taille du kit invalide"))
        elif not isinstance(digest, str) or not re.fullmatch("sha256:[0-9a-f]{64}", digest):
            problems.append(t("Missing or invalid SHA-256", "Empreinte SHA-256 absente ou invalide"))
        elif sig.get("browser_download_url") != url + ".sig" or sig.get("size") != 64:
            problems.append(t("Missing or invalid signature file", "Fichier de signature absent ou invalide"))
        else:
            matches[kind] = dict(digest=digest[7:], size=size, download=url, signature=url + ".sig")
    if not matches:
        result["reason"] = problems[0] if problems else t(
            "No matching kit or signed sources in this release",
            "Aucun kit adapté ni sources signées dans cette version")
        return result
    kind = next(iter(matches))
    # Legacy clients only recognise linux-ARCH. Some of these are source aliases.
    if kind == "linux" and matches[kind]["digest"] == matches.get("source", {}).get("digest"):
        kind = "source"
    result.update(matches[kind], kind=kind)
    if not hasattr(tarfile, "data_filter"):
        result["reason"] = t("Update Python with tarfile.data_filter", "Mets Python à jour avec tarfile.data_filter")
    elif not shutil.which("openssl"):
        result["reason"] = t("Install OpenSSL 3", "Installe OpenSSL 3")
    elif kind == "source":
        result["reason"] = preflight.build_problem()
    return result


def query(channel, current):
    # An empty feed is not proof that this installation is current.
    def catalogue(url):
        try:
            return json.loads(fetch(url, 4 * 1024 * 1024))
        except (ValueError, RecursionError) as error:
            raise RuntimeError(t("Unreadable GitHub catalogue. Try again later.",
                                 "Catalogue GitHub illisible. Réessaie plus tard.")) from error

    rows = catalogue(API)
    if not candidates(rows, channel):
        if channel == "stable":
            url = f"https://api.github.com/repos/{REPO}/releases/latest"
            rows = [catalogue(url)]
        if not candidates(rows, channel):
            raise RuntimeError(t("Could not verify the latest version. Try again later.",
                                 "Impossible de vérifier la dernière version. Réessaie plus tard."))
    return latest(rows, channel, current)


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
    if info.get("reason"):
        raise ValueError(info["reason"])
    if (not expected or info.get("digest") != expected or not info.get("signature")
            or (scheduled and rank(info["version"]) <= rank(current))):
        raise ValueError(t("Release changed. Check for updates again.", "Publication modifiée. Relance la vérification."))
    i.step(12, "Downloading the verified release", "Téléchargement de la version")
    # A system-wide /tmp may be mounted noexec. Keep builds private and disposable.
    cache = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dolphin-release-", dir=cache) as tmp:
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
