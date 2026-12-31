"""Private state only. No desktop, no compiler and no real crash."""
import json
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from resources.module import runtime


class StartupProtectionTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        env = patch.dict(os.environ, XDG_STATE_HOME=str(self.root), XDG_DATA_HOME=str(self.root))
        env.start()
        self.addCleanup(env.stop)

    def test_only_early_fatal_exits_count(self):
        with patch.object(runtime.subprocess, "Popen") as start, patch.object(signal, "signal"):
            for code, duration, count in ((-signal.SIGKILL, 2, 0), (-signal.SIGTERM, 1, 0),
                                          (-signal.SIGSEGV, 31, 0), (-signal.SIGBUS, 5, 1),
                                          (0, 7, 0), (-signal.SIGSEGV, 1, 1), (-signal.SIGABRT, 3, 2)):
                start.return_value.wait.return_value = code
                with patch.object(runtime.time, "monotonic", side_effect=[10, 10 + duration]):
                    with self.assertRaises(SystemExit):
                        runtime.supervise(["test"], {}, (), "v")
                self.assertEqual(runtime.health("v")["crashes"], count)
            self.assertEqual(start.call_count, 7)
        self.assertEqual(runtime.health("new")["crashes"], 0)
        runtime.update_health("v", reset=True)
        self.assertEqual(runtime.health("v")["crashes"], 0)

    def test_spaced_crashes_and_corrupt_state(self):
        with patch.object(runtime.time, "time", side_effect=[1000, 1350]):
            runtime.update_health("v", crash=True)
            runtime.update_health("v", crash=True)
        self.assertEqual(runtime.health("v")["crashes"], 1)
        (runtime.state_dir() / "startup.json").write_text("[")
        self.assertEqual(runtime.health("v")["crashes"], 0)

    def test_background_request_requires_matching_local_installer_and_has_cooldown(self):
        kit = self.root / "dolphin-design-kit"
        kit.mkdir()
        (kit / "build.sh").touch()
        installer = kit / "installer.py"
        installer.write_text("test")
        record = runtime.state_dir() / "installation/etat.json"
        record.parent.mkdir(parents=True)
        record.write_text(json.dumps(dict(repairKit="test", repairInstaller=runtime.digest(installer))))
        module = self.root / "dolphin/appearance/design-installe"
        with patch.object(runtime, "generation", return_value="v"), patch.object(subprocess, "Popen") as start:
            runtime.request_repair(None, self.root / "preview")
            installer.write_text("changed")
            runtime.request_repair(None, module)
            start.assert_not_called()
            installer.write_text("test")
            runtime.request_repair(None, module)
            runtime.request_repair(None, module)
            start.assert_called_once()
            self.assertEqual(start.call_args.args[0][-2:], [installer, "auto-repair"])
            self.assertTrue(start.call_args.kwargs["start_new_session"])
