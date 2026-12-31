"""Read-only, distribution-independent checks shared by Qt and the CLI."""
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile

from .module import runtime


class Blocked(RuntimeError):
    def __init__(self, code, en, fr, detail=""):
        self.code = code
        text = fr if runtime.language() == "fr" else en
        super().__init__(text + (" — " + str(detail) if detail else ""))


def distribution():
    try:
        info = platform.freedesktop_os_release()
    except (OSError, AttributeError):
        return "Linux"
    return info.get("PRETTY_NAME") or info.get("NAME") or "Linux"


def plasma(env):
    # The current desktop takes precedence over inherited KDE flags or installed packages.
    tokens = {x.casefold().strip() for x in env.get("XDG_CURRENT_DESKTOP", "").split(":") if x.strip()}
    if not tokens:
        tokens = {(env.get("XDG_SESSION_DESKTOP") or env.get("DESKTOP_SESSION") or "").casefold().strip()}
    version = env.get("KDE_SESSION_VERSION", "").strip()
    if (not tokens.intersection({"kde", "plasma", "plasmawayland", "plasmax11", "plasmawayland-session",
                                 "plasma-x11", "plasma-wayland", "kde-plasma"})
            or env.get("KDE_FULL_SESSION", "").lower() in {"false", "0"}
            or env.get("XDG_SESSION_TYPE", "").lower() in {"tty", "unspecified"}):
        raise Blocked("desktop", "Sign in to KDE Plasma 6 and reopen the manager.",
                      "Ouvre une session KDE Plasma 6 et relance le gestionnaire.")
    if version != "6":
        raise Blocked("plasma", "Cannot confirm a Plasma 6 session. Start from the Plasma application menu.",
                      "Session Plasma 6 non confirmée. Relance depuis le menu des applications de Plasma 6.")
    return "KDE Plasma 6"


def active_dolphin(config):
    return any(dolphin_processes(config))


def dolphin_processes(config):
    # Ignore probes using isolated profiles. No signals, remote calls or automatic window closing.
    for proc in Path("/proc").glob("[0-9]*"):
        try:
            if proc.stat().st_uid != os.getuid() or (proc / "comm").read_text().strip() != "dolphin":
                continue
            fields = (proc / "environ").read_bytes().split(b"\0")
            env = {k: os.fsdecode(v) for key in fields for k, _, v in [key.partition(b"=")]
                   if k in (b"HOME", b"XDG_CONFIG_HOME")}
            if env.get(b"HOME"):
                other = Path(env.get(b"XDG_CONFIG_HOME") or Path(env[b"HOME"]) / ".config")
                if other.resolve() != config.resolve():
                    continue
            # Plasma's FileManager1 service remains alive after the last window
            # closes. ShowFolders starts a separate Dolphin process. Only skip
            # the exact service invocation, including during a close request.
            try:
                with (proc / "cmdline").open("rb") as command:
                    if command.read(4096).partition(b"\0")[2] == b"--daemon\0":
                        continue
            except OSError:
                pass  # An unreadable command line cannot rule out a window.
            yield int(proc.name)
        except (FileNotFoundError, ProcessLookupError, UnicodeError):
            continue
        except PermissionError:
            continue


def session(report, config):
    report.update(distribution=distribution(), arch=platform.machine(),
                  session=os.getenv("XDG_SESSION_TYPE", "").replace("wayland", "Wayland").replace("x11", "X11"),
                  desktop=os.getenv("XDG_CURRENT_DESKTOP") or os.getenv("XDG_SESSION_DESKTOP", "—"))
    if sys.platform != "linux" or sys.version_info < (3, 11) or os.geteuid() == 0:
        raise Blocked("system", "Use Linux, Python 3.11+ and a regular account without sudo.",
                      "Utilise Linux, Python 3.11 ou plus et un compte habituel sans sudo.")
    report["desktop"] = plasma(os.environ)
    report["stage"] = "dolphin"
    if os.getenv("FLATPAK_ID") or os.getenv("SNAP") or Path("/.flatpak-info").exists():
        raise Blocked("sandbox", "Run the native kit outside Flatpak or Snap.",
                      "Lance le kit natif en dehors de Flatpak ou Snap.")
    try:
        binary = runtime.executable()
        if "/snap/" in str(binary.resolve()) or "/flatpak/" in str(binary.resolve()):
            raise ValueError()
        elf(binary)
        report["dolphin"] = runtime.series(binary)
    except runtime.ERRORS as e:
        raise Blocked("native", "Install your distribution’s native Dolphin. Flatpak and Snap are unsupported.",
                      "Installe Dolphin natif depuis ta distribution. Flatpak et Snap ne sont pas pris en charge.", e) from e
    if active_dolphin(config):
        raise Blocked("open", "Finish transfers and close Dolphin before continuing.",
                      "Termine les transferts et ferme Dolphin avant de continuer.")
    report["stage"] = "kit"
    tools = [cmd for cmd in ("kreadconfig6", "kwriteconfig6", "ldd") if not shutil.which(cmd)]
    if tools:
        raise Blocked("tools", "Install the missing KDE or system tools and check again.",
                      "Installe les outils KDE ou système manquants, puis relance le contrôle.", ", ".join(tools))
    return binary


def elf(path):
    with path.open("rb") as f:
        header = f.read(20)
    if len(header) != 20 or not header.startswith(b"\x7fELF"):
        raise ValueError("Invalid ELF file: " + path.name)
    return header[4:6], header[18:20]


def modules(binary, folder, data, series, report=None):
    # Distinguish a missing build or different architecture from a corrupted kit.
    for name in runtime.MODULES:
        f = folder / name
        if not f.is_file() or runtime.digest(f) != data["modules"][name]:
            raise Blocked("integrity", "Module damaged or missing. Obtain a fresh kit.",
                          "Module absent ou endommagé. Télécharge un kit intact.", name)
        if elf(f) != elf(binary):
            raise Blocked("build", "Wrong architecture. Build the modules locally.",
                          "Architecture différente. Compile les modules localement.")
    if series != data["series"]:
        raise Blocked("build", "Different Dolphin series. Rebuild and test locally.",
                      "Autre série de Dolphin. Recompile et teste les modules localement.")
    try:
        return runtime.validate(binary, folder, data, force=True, report=report)
    except runtime.ERRORS as e:
        raise Blocked("build", "Dolphin startup or library check failed. A local build may be necessary.",
                      "Échec du test de démarrage ou des bibliothèques. Une compilation locale peut être nécessaire.", e) from e


def compiler_tools():
    missing = [c for c in ("cmake", "ctest", "bash", "strip") if not shutil.which(c)]
    for variable, commands in (("CC", ("cc", "gcc", "clang")), ("CXX", ("c++", "g++", "clang++")),
                               ("", ("make", "ninja"))):
        if not (variable and os.getenv(variable)) and not any(map(shutil.which, commands)):
            missing.append("/".join(commands))
    return missing


def build_problem():
    missing = compiler_tools()
    if not missing:
        return ""
    return ("Outils de compilation manquants" if runtime.language() == "fr"
            else "Missing build tools") + " · " + ", ".join(missing)


def manager_probe(program):
    # The Qt manager must still start after a cross-distribution update.
    with tempfile.TemporaryDirectory(prefix="dolphin-manager-test-") as home:
        try:
            subprocess.run([program, "--probe-manager"], cwd=home, env=runtime.check_environment(home),
                           capture_output=True, timeout=10, check=True)
        except (OSError, subprocess.SubprocessError) as error:
            raise Blocked("build", "The Qt manager cannot start on this system.",
                          "Le gestionnaire Qt ne démarre pas sur ce système.") from error


def platform_details():
    try:
        info = platform.freedesktop_os_release()
    except OSError:
        info = {}
    family = (info.get("ID", "") + " " + info.get("ID_LIKE", "")).lower().split()
    immutable = Path("/run/ostree-booted").exists() or Path("/run/booted-system").exists()
    choices = [("rpm-ostree", "kf6-kconfig", ("fedora", "bazzite"))] if immutable else [
        ("apt", "libkf6config-bin", ("debian", "ubuntu")),
        ("dnf", "kf6-kconfig", ("fedora", "rhel")),
        ("pacman", "kconfig", ("arch",)),
        ("zypper", "kf6-kconfig", ("opensuse", "suse"))]
    for tool, package, families in choices:
        if set(family).intersection(families) and shutil.which(tool):
            return dict(packageManager=tool, immutable=immutable, package=package)
    return dict(packageManager=next((x for x in ("rpm-ostree", "bootc", "apt", "dnf", "pacman",
                    "zypper", "apk", "nix", "emerge", "xbps-install") if shutil.which(x)), "—"),
                immutable=immutable, package="")


def request_close(config):
    """Ask the current profile's Dolphin services to quit normally. Never send process signals."""
    import time
    cli = shutil.which("kquitapp6")
    if cli:
        for pid in dolphin_processes(config):
            subprocess.run([cli, "--service", f"org.kde.dolphin-{pid}"], timeout=12, capture_output=True)
        for _ in range(25):
            if not active_dolphin(config):
                return
            time.sleep(.2)
    if active_dolphin(config):
        raise Blocked("open", "Please close the remaining Dolphin windows manually.",
                      "Ferme les fenêtres Dolphin restantes manuellement.")
