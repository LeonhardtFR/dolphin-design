"""Offline recovery of a previously tested source kit. Never change host packages."""
import fcntl
import json
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from . import preflight
from .module import runtime
from .library import t

SOURCES = ("build.sh", "CMakeLists.txt", "preview.py", "install.desktop", "uninstall.desktop", "src", "manager", "tests", "tools")


def retain(i, stage):
    if all((i.ROOT / name).exists() for name in SOURCES):
        for name in SOURCES:
            i.copy(i.ROOT / name, stage / name)


def fingerprint(i, root):
    files = i.signature(root)
    if not files or "build.sh" not in files:
        return ""
    return hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest()


def describe(i, report):
    try:
        report["style"] = "Union" if runtime.union_requested() else "Qt"
    except runtime.ERRORS:
        report["style"] = "Qt"
    if not report["installed"]:
        return
    try:
        key = runtime.generation(runtime.executable(), i.TARGETS["module"])
        state = runtime.health(key)
        report["protected"] = state["crashes"] >= 2
        report["recovery"] = state.get("repair", "")
        report["canRebuild"] = (report["origin"] and report["installed"] == i.VERSION
                                and (i.KIT / "build.sh").is_file() and not preflight.compiler_tools())
        if (report["protected"] or "module" in report["damaged"] or
                (report["origin"] and report["installed"] == i.VERSION
                 and report.get("code") in ("build", "integrity", "probe"))):
            report["active"] = False
    except runtime.ERRORS:
        report["active"] = False


def require_unchanged(i, expected):
    record = i.RECORD / "etat.json"
    if (i.JOURNAL.exists() or i.SAFE_MODE.exists() or not record.is_file()
            or runtime.digest(record) != expected):
        raise RuntimeError(t("Installation changed. Check again.", "Installation modifiée. Relance le contrôle."))
    data = i.read_json(record)
    if (i.current_version(data) != i.VERSION or not data.get("repairKit")
            or any(i.signature(i.TARGETS[k]) != data["fichiers"].get(k) for k in i.ASSETS)
            or fingerprint(i, i.KIT) != data["repairKit"]):
        raise RuntimeError(t("Local copy changed. Use a fresh kit.",
                             "La copie locale a changé. Utilise un nouveau kit."))
    return data["repairKit"]


def rebuild(i, automatic):
    if i.ROOT != i.KIT.resolve() or not (i.KIT / "build.sh").is_file():
        raise RuntimeError(t("Use the installed source kit.", "Utilise le kit source installé."))
    preflight.plasma(os.environ)
    module = i.TARGETS["module"]
    binary = runtime.executable()
    key = runtime.generation(binary, module)
    with (i.STATE / "rebuild.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        try:
            expected = runtime.digest(i.RECORD / "etat.json")
            signature = require_unchanged(i, expected)
            if automatic:
                try:
                    runtime.compatible(binary, module, force=True)
                except runtime.Incompatible:
                    pass
                else:
                    runtime.update_health(key, status="")
                    return
            missing = preflight.build_problem()
            if missing:
                runtime.update_health(key, status="tools")
                raise preflight.Blocked("tools", missing, missing)
            runtime.update_health(key, status="building")
            with tempfile.TemporaryDirectory(prefix="rebuild-", dir=i.STATE) as tmp:
                work = Path(tmp) / "kit"
                i.copy(i.KIT, work)
                if fingerprint(i, work) != signature:
                    raise RuntimeError("Incomplete source copy")
                # Build in a private profile. Tests run offscreen, with no live
                # session bus. An unsuccessful build cannot replace any files.
                env = dict(os.environ, DOLPHIN_DESIGN_TERMINAL="1")
                env.pop("DOLPHIN_MANAGER_PROGRESS", None)
                with tempfile.TemporaryDirectory(prefix="dolphin-rebuild-") as home:
                    isolated = runtime.check_environment(home)
                    isolated.update(CMAKE_BUILD_PARALLEL_LEVEL="2", DOLPHIN_DESIGN_TERMINAL="1")
                    isolated.pop("DOLPHIN_MANAGER_PROGRESS", None)
                    if runtime.union_requested():
                        isolated["QT_STYLE_OVERRIDE"] = "Union"
                    subprocess.run(["bash", "build.sh"], cwd=work, env=isolated, check=True, timeout=1800)
                runtime.update_health(key, status="waiting")
                for _ in range(300 if automatic else 1):
                    if not preflight.active_dolphin(i.CONFIG):
                        break
                    time.sleep(2)
                else:
                    raise preflight.Blocked("open", "Close Dolphin and retry.", "Ferme Dolphin et réessaie.")
                require_unchanged(i, expected)
                if key != runtime.generation(binary, module):
                    raise RuntimeError("System changed during build")
                preflight.manager_probe(work / "resources/dolphin-design-manager")
                subprocess.run([sys.executable, "-B", work / "installer.py", "repair",
                                "--repair-record", expected], env=env, cwd=work, check=True, timeout=180)
        except preflight.Blocked as error:
            runtime.update_health(key, status=error.code)
            raise
        except runtime.ERRORS:
            runtime.update_health(key, status="failed")
            raise
