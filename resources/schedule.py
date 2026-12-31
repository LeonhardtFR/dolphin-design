"""Opt-in Plasma update checks. No system service and no privileged operations."""
import fcntl
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from . import library, preflight, releases
from .library import t
from .module import runtime


def entry(i):
    return i.CONFIG / "autostart/dolphin-design-updates.desktop"


def targets(i):
    return dict(manager_settings=i.STATE / "manager.json", update_autostart=entry(i))


def desktop(i):
    script = i.desktop_argument(i.KIT / "installer.py")
    return ("[Desktop Entry]\nType=Application\nName=Dolphin Design Updates\n"
            "Name[fr]=Mises à jour de Dolphin Design\nOnlyShowIn=KDE;\n"
            f"Exec=python3 -B {script} watch\nTerminal=false\nX-DolphinDesign-Updates=true\n")


def configure(i, values):
    """Called under the installer lock, inside a transaction."""
    auto = entry(i)
    active = values["updates"] != "manual" and (i.RECORD / "etat.json").is_file()
    if active:
        preflight.plasma(os.environ)
        if not (shutil.which("notify-send") or shutil.which("kdialog")):
            raise RuntimeError(t("Install notify-send or KDialog first.", "Installe d’abord notify-send ou KDialog."))
        if values["updates"] == "auto" and not shutil.which("openssl"):
            raise RuntimeError(t("OpenSSL 3 or later is required.", "OpenSSL 3 ou supérieur est requis."))
    if i.exists(auto) and (auto.is_symlink() or not auto.is_file() or auto.read_text() != desktop(i)):
        if active:
            raise ValueError(t("Custom autostart entry. Check it first.", "Entrée de démarrage personnalisée à vérifier."))
    elif active:
        if not auto.exists():
            auto.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=auto.parent) as tmp:
                path = Path(tmp) / auto.name
                path.write_text(desktop(i))
                path.chmod(0o600)
                os.replace(path, auto)
    else:
        auto.unlink(missing_ok=True)
    changed = policy(library.settings(i)) != policy(values)
    library.atomic(i, i.STATE / "manager.json", values)
    if changed:
        # A new opt-in must not inherit a week-long delay, a previous wait
        # or a notice that had already been dismissed under the old policy.
        cache = i.STATE / "update-state.json"
        if not cache.is_symlink() and cache.is_file():
            try:
                cache.unlink()
            except OSError:
                pass  # A read-only cache must not prevent opting out.


def disable(i):
    values = library.settings(i)
    values["updates"] = "manual"
    configure(i, values)


def start(i):
    if (not entry(i).is_file() or not (i.RECORD / "etat.json").is_file()
            or library.settings(i)["updates"] == "manual" or os.getenv("QT_QPA_PLATFORM") == "offscreen"
            or not (os.getenv("DISPLAY") or os.getenv("WAYLAND_DISPLAY"))):
        return
    env = dict(os.environ, DOLPHIN_DESIGN_TERMINAL="1")
    env.pop("DOLPHIN_MANAGER_PROGRESS", None)
    subprocess.Popen([sys.executable, "-B", i.KIT / "installer.py", "watch"], env=env,
                     cwd=i.HOME, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, start_new_session=True)


def watch(i):
    preflight.plasma(os.environ)
    if i.ROOT != i.KIT.resolve() or library.settings(i)["updates"] == "manual" or not entry(i).is_file():
        return 0
    program = i.PAYLOAD / "dolphin-design-manager"
    os.execv(program, [str(program), "--watch", sys.executable, str(i.KIT / "installer.py"),
                       str(entry(i)), str(i.STATE)])


def notify(message):
    for args in (["notify-send", "--app-name=Dolphin Design", "--icon=preferences-desktop-theme",
                  "Dolphin Design", message],
                 ["kdialog", "--title", "Dolphin Design", "--passivepopup", message, "12"]):
        try:
            if shutil.which(args[0]) and subprocess.run(args, timeout=16, capture_output=True).returncode == 0:
                return True
        except (OSError, subprocess.SubprocessError):
            continue
    return False


def due(state, settings, now):
    if settings["updates"] == "manual":
        return False
    if state.get("policy") != policy(settings):
        return True
    last = state.get("checked", 0)
    if type(last) is not int or not 0 < last <= now:
        return True
    delay = 3600 if state.get("retry") else 86400 * (7 if settings["frequency"] == "weekly" else 1)
    return now - last >= delay


def policy(values):
    return [values[k] for k in ("updates", "frequency", "channel")]


def eligible(i):
    return (not i.SAFE_MODE.exists() and not i.JOURNAL.exists() and entry(i).is_file()
            and not entry(i).is_symlink() and entry(i).read_text() == desktop(i)
            and (i.RECORD / "etat.json").is_file() and not os.getenv("FLATPAK_ID") and not os.getenv("SNAP"))


def permit(i, current, channel):
    """Recheck consent inside the new installer's lock, after downloading."""
    prefs = library.settings(i)
    if not (eligible(i) and prefs["updates"] == "auto" and prefs["channel"] == channel
            and i.current_version(i.read_json(i.RECORD / "etat.json")) == current
            and releases.rank(i.VERSION) > releases.rank(current)
            and (channel == "beta" or releases.rank(i.VERSION)[3] == 3)
            and not preflight.active_dolphin(i.CONFIG)):
        raise ValueError(t("Automatic update postponed.", "Mise à jour automatique reportée."))


def check(i):
    if i.ROOT != i.KIT.resolve() or not eligible(i) or library.settings(i)["updates"] == "manual":
        return
    preflight.plasma(os.environ)
    with (i.STATE / "update.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return
        tick(i, int(time.time()))


def read_state(i):
    path = i.STATE / "update-state.json"
    try:
        if path.is_file() and not path.is_symlink() and path.stat().st_size <= 65536:
            state = i.read_json(path)
            if isinstance(state, dict):
                return state
    except (OSError, ValueError, RecursionError):
        pass
    return {}


def summary(i, prefs, current):
    """For display only. Never reuse download parameters or consent from disk."""
    if not current or prefs["updates"] == "manual":
        return {}
    return cached_result(read_state(i), prefs, current, time.time())


def cached_result(state, prefs, current, now):
    """Only a coherent result may be displayed or defer the next check."""
    checked = state.get("checked")
    if (state.get("policy") != policy(prefs) or state.get("installed") != current
            or type(checked) is not int or not 0 < checked <= now
            or not isinstance(state.get("unreachable", False), bool)):
        return {}
    if state.get("unreachable"):
        return dict(checked=checked, failed=True)
    latest = state.get("latest")
    score = releases.rank(latest)
    if not score or (prefs["channel"] == "stable" and score[3] < 3):
        return {}
    available = score > releases.rank(current)
    waiting = available and prefs["updates"] == "auto" and state.get("waiting") is True
    return dict(checked=checked, latest=latest, waiting=waiting, available=available)


def tick(i, now):
    prefs = library.settings(i)
    path = i.STATE / "update-state.json"
    state = read_state(i)
    if not eligible(i) or prefs["updates"] == "manual":
        return
    current = i.current_version(i.read_json(i.RECORD / "etat.json"))
    cached = cached_result(state, prefs, current, now)
    if not cached:
        state = {"policy": policy(prefs), "installed": current}
    # Waiting for the last window to close never polls the network.
    if cached.get("waiting"):
        if preflight.active_dolphin(i.CONFIG):
            return
    elif not due(state, prefs, now):
        return
    state.update(checked=now, retry=False, waiting=False, unreachable=False)
    channel = prefs["channel"]

    def unchanged():
        return (eligible(i) and policy(library.settings(i)) == policy(prefs)
                and i.current_version(i.read_json(i.RECORD / "etat.json")) == state["installed"])

    def announce(key, message):
        if unchanged() and state.get("notice") != key:
            if notify(message):
                state["notice"] = key
            else:
                state["retry"] = True

    info = None
    try:
        info = releases.query(channel, current)
        state["latest"] = info.get("version") or info.get("latest")
        if not unchanged():
            return
        if not info.get("available") or releases.rank(info["version"]) <= releases.rank(current):
            state.pop("notice", None)
            return
        version = info["version"]
        if info.get("reason"):
            announce("blocked-" + version + info["reason"], t(
                f"Version {version} · {info['reason']}. See Updates.",
                f"Version {version} · {info['reason']}. Consulte les mises à jour."))
        elif prefs["updates"] == "notify" or not info.get("signature"):
            announce("available-" + version, t(f"Version {version} available. Open Updates to review it.",
                                               f"Version {version} disponible. Consulte les mises à jour."))
        elif preflight.active_dolphin(i.CONFIG):
            state["waiting"] = True
            announce("wait-" + version, t(f"Version {version} will wait until you close Dolphin.",
                                          f"La version {version} attendra la fermeture de Dolphin."))
        else:
            result = releases.update(i, channel, current, info["digest"], scheduled=True)
            if result or i.current_version(i.read_json(i.RECORD / "etat.json")) != version:
                raise RuntimeError("Update did not complete")
            state["installed"] = version
            announce("done-" + version, t(f"Version {version} installed.", f"Version {version} installée."))
    except runtime.ERRORS:
        state["unreachable"] = info is None
        if info and unchanged() and prefs["updates"] == "auto" and preflight.active_dolphin(i.CONFIG):
            state["waiting"] = True
        else:
            state["retry"] = True
            announce("failed", t("Update check or installation failed. Review Maintenance.",
                                 "Échec de la vérification ou de l’installation. Consulte Maintenance."))
    finally:
        if unchanged():
            library.atomic(i, path, state)
