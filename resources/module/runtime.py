"""Local compatibility checks and per-process launcher for Dolphin Design."""

from contextlib import ExitStack
import hashlib
import fcntl
import signal
import time
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import sysconfig
import tempfile

MODULE = Path(__file__).resolve().parent
MODULES = ("layout.so", "folder-icons.so")
CACHE = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache") / "dolphin-design/runtime.json"
ERRORS = (OSError, ValueError, KeyError, TypeError, RuntimeError, subprocess.SubprocessError)


def language():
    for key in ("DOLPHIN_DESIGN_LANGUAGE", "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"):
        value = os.getenv(key)
        if value:
            return re.split(r"[_:.@-]", value.lower())[0]
    return "en"


def executable():
    # Ignore the per-user wrapper even when it comes first in PATH.
    binary = shutil.which("dolphin", path="/usr/bin:/usr/local/bin:/bin:/run/current-system/sw/bin:/opt/kde/bin:/opt/kf6/bin")
    if not binary:
        raise RuntimeError("Dolphin executable not found.")
    return Path(binary)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def clean_environment():
    env = dict(os.environ, LC_ALL="C", QT_QPA_PLATFORM="offscreen")
    for key in ("LD_PRELOAD", "DOLPHIN_LAYOUT_PARENT_PRELOAD", "DOLPHIN_INHERITED_PRELOAD",
                "DOLPHIN_DESIGN_TRANSLATIONS", "DOLPHIN_DESIGN_PROBE", "SESSION_MANAGER",
                "DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET"):
        env.pop(key, None)
    return env


def check_environment(home):
    # Even --version initializes parts of Qt. Checks must never rewrite the
    # user's settings, register on their session bus or reuse a live window.
    env = clean_environment()
    for key in ("HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME", "XDG_RUNTIME_DIR"):
        env[key] = home if key in ("HOME", "XDG_RUNTIME_DIR") else str(Path(home) / key)
    env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={home}/absent"
    return env


def series(binary):
    with tempfile.TemporaryDirectory(prefix="dolphin-version-") as home:
        output = subprocess.check_output([binary, "--version"], env=check_environment(home),
                                         cwd=home, text=True, timeout=6)
    # A Qt diagnostic can itself contain a version number.
    match = re.search(r"^dolphin\s+(\d+\.\d+)\.\d+\b", output, re.I | re.M)
    if not match:
        raise RuntimeError("Unknown Dolphin version.")
    return match[1]


def dependencies(binary, module):
    paths = {"dolphin": binary}
    for target in (binary, module / "layout.so", module / "folder-icons.so"):
        lines = subprocess.check_output(["ldd", target], env=clean_environment(), text=True, timeout=6)
        if "=> not found" in lines:
            raise Incompatible("Missing runtime libraries.")
        for name, file in re.findall(r"^\s*(\S+) => (/.+?) \(0x", lines, re.M):
            if name.startswith(("libQt6", "libKF6", "libdolphin", "libstdc++", "libc.so")):
                paths[name] = Path(file)
    for name in ("Qt6Core", "Qt6Gui", "Qt6Widgets", "Qt6Pdf", "Qt6PdfWidgets", "KF6KIOCore", "KF6KIOFileWidgets"):
        if f"lib{name}.so.6" not in paths:
            raise RuntimeError(f"Missing library: {name}")
    return paths


def overlay(env, module, files):
    parent = env.get("LD_PRELOAD", "")
    env.update(DOLPHIN_LAYOUT_PARENT_PRELOAD=parent, DOLPHIN_INHERITED_PRELOAD=parent,
               LD_PRELOAD=":".join([*files, *([parent] if parent else [])]))
    env.pop("DOLPHIN_DESIGN_TRANSLATIONS", None)
    if language() == "fr":
        env["DOLPHIN_DESIGN_TRANSLATIONS"] = str(module / "fr.json")
    return env


def kde_settings():
    return Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "kdeglobals"


def union_requested():
    override = os.getenv("QT_STYLE_OVERRIDE")
    if override:
        return override.casefold() == "union"
    if not kde_settings().is_file() or not shutil.which("kreadconfig6"):
        return False
    style = subprocess.check_output(["kreadconfig6", "--file", "kdeglobals", "--group", "KDE",
                                     "--key", "widgetStyle"], text=True, timeout=4)
    return style.strip().casefold() == "union"


def style_context():
    # Qt loads widget styles at run time, so ldd cannot see their updates.
    search = os.getenv("QT_PLUGIN_PATH", "")
    multiarch = sysconfig.get_config_var("MULTIARCH") or ""
    roots = {Path("/usr/lib64/qt6/plugins"), Path("/usr/lib/qt6/plugins"),
             Path("/usr/lib") / multiarch / "qt6/plugins"}
    roots.update(Path(item) for item in search.split(os.pathsep) if item)
    plugins = {str(path): stamp(path) for root in roots for path in (root / "styles").glob("*.so")
               if path.is_file()}
    return [os.getenv("QT_STYLE_OVERRIDE", ""), os.getenv("UNION_STYLE_NAME", ""), search, plugins]


def probe(binary, module, style):
    # A separate home and disconnected session bus keep the check away from running windows.
    with tempfile.TemporaryDirectory(prefix="dolphin-check-") as home:
        env = check_environment(home)
        # The isolated home has no KDE settings. Exercise the same Union
        # plugin as the real session without copying any personal configuration.
        if union_requested():
            env["QT_STYLE_OVERRIDE"] = "Union"
        env["DOLPHIN_DESIGN_PROBE"] = "1"
        # Use file descriptors even when the checkout path contains spaces.
        with (module / MODULES[0]).open("rb") as layout, (module / MODULES[1]).open("rb") as icons:
            fds = (layout.fileno(), icons.fileno())
            overlay(env, module, [f"/proc/self/fd/{fd}" for fd in fds])
            result = subprocess.run([binary, "-stylesheet", style, "--new-window", home],
                                    env=env, cwd=home, capture_output=True, timeout=10, pass_fds=fds)
        if (result.returncode or b"DOLPHIN_DESIGN_OK" not in result.stdout.splitlines()
                or b"cannot be preloaded" in result.stderr):
            raise Incompatible("Dolphin startup check failed.")
        return [name for name in ("search", "selection", "preview", "items")
                if ("DOLPHIN_DESIGN_LIMIT=" + name).encode() in result.stdout.splitlines()]


def manifest(module):
    binary = executable()
    return {"series": series(binary), "modules": {name: digest(module / name) for name in MODULES},
            "libraries": {name: digest(path) for name, path in dependencies(binary, module).items()}}


class Incompatible(RuntimeError):
    """Known system change for which a validated local rebuild may help."""


def validate(binary, module, expected, force=False, report=None):
    # Refuse incomplete manifests even when a forced probe would otherwise
    # skip reading the reference library hashes.
    libraries = expected["libraries"]
    if (not isinstance(libraries, dict) or "dolphin" not in libraries
            or any(not isinstance(value, str) or not re.fullmatch(r"[a-f0-9]{64}", value)
                   for value in libraries.values())):
        raise RuntimeError("Invalid compatibility manifest.")
    watched = [binary, module / "style.qss", *(module / name for name in MODULES)]
    before = {path: stamp(path) for path in watched}
    for name in MODULES:
        if digest(module / name) != expected["modules"][name]:
            raise RuntimeError("Module checksum mismatch.")
    if series(binary) != expected["series"]:
        raise Incompatible("Dolphin release series changed.")
    paths = dependencies(binary, module)
    before.update({path: stamp(path) for path in paths.values() if path not in before})
    if force or libraries != {name: digest(path) for name, path in paths.items()}:
        limited = probe(binary, module, module / "style.qss")
        if report is not None:
            report["limited"] = limited
    if any(stamp(path) != value for path, value in before.items()):
        raise RuntimeError("Dolphin or its libraries changed during the startup check.")
    return list(paths.values())


def stamp(path):
    info = path.stat()
    return [info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns]


def save_cache(paths):
    data = {str(path): stamp(path) for path in paths}
    data["@style"] = style_context()
    CACHE.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", dir=CACHE.parent, delete=False) as stream:
        json.dump(data, stream)
    os.replace(stream.name, CACHE)


def watched_files(binary, module):
    manifest_file = module / "compatibility.json"
    files = [binary, manifest_file, *(module / name for name in (*MODULES, "style.qss", "runtime.py", "fr.json"))]
    if kde_settings().is_file():
        files.append(kde_settings())
    if Path("/etc/ld.so.cache").exists():
        files.append(Path("/etc/ld.so.cache"))
    return files


def remember(binary, module, paths):
    if os.getenv("LD_LIBRARY_PATH"):
        return
    try:
        save_cache(watched_files(binary, module) + paths)
    except OSError:
        pass  # A read-only cache only costs an extra check on the next launch.


def compatible(binary, module, force=False):
    files = watched_files(binary, module)
    manifest_file = module / "compatibility.json"
    probe_needed = True
    if not force and not os.getenv("LD_LIBRARY_PATH"):
        try:
            cache = json.loads(CACHE.read_text())
            if isinstance(cache, dict) and cache.pop("@style", None) == style_context():
                if (all(str(file) in cache for file in files)
                        and all(stamp(Path(path)) == value for path, value in cache.items())):
                    return
                probe_needed = any(cache.get(str(file)) != stamp(file) for file in files
                                   if file.parent == module)
        except ERRORS:
            pass
    # A failed forced check must invalidate an earlier successful cache entry.
    # Missing caches, new styles and changed modules always get a fresh probe.
    try:
        paths = validate(binary, module, json.loads(manifest_file.read_text()), probe_needed or union_requested())
    except ERRORS:
        try:
            CACHE.unlink(missing_ok=True)
        except OSError:
            pass
        raise
    remember(binary, module, paths)


def startup_location():
    # Read only the account's choice. Missing or older preferences use This PC.
    config = kde_settings().with_name("dolphin-design.json")
    try:
        if config.is_file() and config.stat().st_size <= 1024 * 1024:
            settings = json.loads(config.read_text(encoding="utf-8"))
            if isinstance(settings, dict):
                location = settings.get("startupLocation")
                if isinstance(location, str):
                    return location
    except (OSError, ValueError, RecursionError):
        pass
    return "computer"


def startup_arguments(args):
    # Only ordinary launches and the manager's Open Dolphin button have no
    # destination. Leave explicit URLs, session restoration and other flags alone.
    if args and tuple(args) != ("--new-window",):
        return args
    location = startup_location()
    if location == "dolphin":
        return args
    if location == "home":
        return [*args, str(Path.home())]
    if location.startswith("/") and "\0" not in location:
        # A removable drive may be offline. Keep the saved choice for next time.
        if os.path.isdir(location) and os.access(location, os.R_OK | os.X_OK):
            return [*args, location]
    data = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share")
    if not data.is_absolute():
        return args
    # Same location as dolphinComputerUrl(), independent of the UI language.
    computer = data / "dolphin/locations/Ce PC"
    try:
        if computer.is_symlink():
            return args
        computer.mkdir(mode=0o700, parents=True, exist_ok=True)
    except OSError:
        return args
    return [*args, str(computer)]


def state_dir():
    return Path(os.getenv("XDG_STATE_HOME") or Path.home() / ".local/state") / "dolphin-design"


def generation(binary, module):
    # No URLs, filenames from the command line, or environment in the report.
    keys = [stamp(binary), stamp(module / "compatibility.json"), style_context()]
    if kde_settings().is_file():
        keys.append(stamp(kde_settings()))
    if Path("/etc/ld.so.cache").exists():
        keys.append(stamp(Path("/etc/ld.so.cache")))
    return hashlib.sha256(json.dumps(keys, sort_keys=True).encode()).hexdigest()


def health(key):
    try:
        path = state_dir() / "startup.json"
        if path.stat().st_size <= 4096:
            record = json.loads(path.read_text())
            if (isinstance(record, dict) and record.get("generation") == key
                    and type(record.get("crashes")) is int and type(record.get("when")) is int):
                return record
    except ERRORS:
        pass
    return {"generation": key, "crashes": 0, "when": 0}


def update_health(key, *, status=None, crash=False, reset=False, success=False):
    # Concurrent launches must neither lose a failure nor clear a newer block.
    try:
        root = state_dir()
        root.mkdir(parents=True, mode=0o700, exist_ok=True)
        with (root / "startup.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            record = health(key)
            now = int(time.time())
            if reset:
                record.update(crashes=0, when=0, repair="")
                record.pop("attempted", None)
            if success:
                if record["crashes"] != 1:
                    return
                record.update(crashes=0, when=0)
            if crash:
                count = record["crashes"] if 0 <= now - record["when"] <= 300 else 0
                record.update(crashes=count + 1, when=now)
            if status is not None:
                record.update(repair=status, attempted=now)
            with tempfile.NamedTemporaryFile(mode="w", dir=root, delete=False) as f:
                json.dump(record, f)
            os.replace(f.name, root / "startup.json")
    except ERRORS:
        pass  # A read-only profile must still be able to open the native app.


def request_repair(binary, module):
    # Only a local, matching installation can repair itself, never a preview.
    data = Path(os.getenv("XDG_DATA_HOME") or Path.home() / ".local/share")
    kit = data / "dolphin-design-kit"
    if module != data / "dolphin/appearance/design-installe" or not (kit / "build.sh").is_file():
        return
    manifest = json.loads((state_dir() / "installation/etat.json").read_text())
    if (not isinstance(manifest, dict) or not manifest.get("repairKit")
            or manifest.get("repairInstaller") != digest(kit / "installer.py")):
        return
    key = generation(binary, module)
    record = health(key)
    if type(record.get("attempted")) is int and 0 <= time.time() - record["attempted"] < 3600:
        return
    update_health(key, status="waiting")
    env = dict(os.environ, DOLPHIN_DESIGN_TERMINAL="1")
    env.pop("DOLPHIN_MANAGER_PROGRESS", None)
    subprocess.Popen([sys.executable, "-B", kit / "installer.py", "auto-repair"], cwd=kit, env=env,
                     start_new_session=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL)


def supervise(command, env, fds, key):
    # Only early fatal exits count. A normal close, cancellation, SIGTERM or
    # an OOM kill must not disable the design. Never replay a file operation.
    start = time.monotonic()
    child = subprocess.Popen(command, env=env, pass_fds=fds)

    def forward(sig, _frame):
        try:
            child.send_signal(sig)
        except OSError:
            pass

    # Once started, never fall back to a second launch of the same request.
    try:
        for sig in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            signal.signal(sig, forward)
        code = child.wait()
    except ERRORS as error:
        raise SystemExit(1) from error
    fatal = (-signal.SIGABRT, -signal.SIGSEGV, -signal.SIGBUS, -signal.SIGILL, -signal.SIGFPE, 127)
    if code in fatal and time.monotonic() - start < 30:
        update_health(key, crash=True)
    elif code == 0 and health(key)["crashes"] == 1:
        update_health(key, success=True)
    raise SystemExit(128 - code if code < 0 else code)


def launch(args):
    binary = executable()
    if (kde_settings().parent / "dolphin-design-safe-mode").exists() or sys.version_info < (3, 11):
        return os.execv(binary, [binary, *args])
    try:
        key = generation(binary, MODULE)
        if health(key)["crashes"] >= 2:
            return os.execv(binary, [binary, *args])
        compatible(binary, MODULE)
        # If execve fails, close every inherited descriptor before the native
        # retry. In particular a path containing spaces uses /proc/self/fd.
        with ExitStack() as stack:
            fds = ()
            files = [str(MODULE / name) for name in MODULES]
            if re.search(r"[\s:]", str(MODULE)):
                fds = [stack.enter_context(open(path, "rb")).fileno() for path in files]
                for fd in fds:
                    os.set_inheritable(fd, True)
                files = [f"/proc/self/fd/{fd}" for fd in fds]
            env = overlay(dict(os.environ), MODULE, files)
            command = [binary, "-stylesheet", MODULE / "style.qss", *startup_arguments(args)]
            if "--daemon" in args or "--version" in args or "DOLPHIN_DESIGN_PROBE" in env:
                return os.execve(binary, command, env)
            supervise(command, env, fds, key)
    except ERRORS as error:
        if isinstance(error, Incompatible):
            try:
                request_repair(binary, MODULE)
            except ERRORS:
                pass
        print(f"Dolphin Design: {error}", file=sys.stderr)
        os.execv(binary, [binary, *args])


if __name__ == "__main__":
    command, *args = sys.argv[1:]
    if command == "--launch":
        launch(args)
    elif command == "--probe":
        probe(executable(), Path(args[0]), MODULE / "style.qss")
    elif command == "--manifest":
        root = Path(args[0])
        (root / "compatibility.json").write_text(json.dumps(manifest(root / "module"), indent=2) + "\n")
