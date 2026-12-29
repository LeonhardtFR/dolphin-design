"""Check update policy without depending on the session or contacting GitHub."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import installer as i
from resources import library, preflight, releases, schedule


class ScheduleTests(unittest.TestCase):
    def setUp(self):
        base = Path(self.enterContext(tempfile.TemporaryDirectory()))
        for name in ("CONFIG", "STATE", "RECORD", "JOURNAL", "SAFE_MODE", "KIT"):
            self.enterContext(patch.object(i, name, base / name))
        self.enterContext(patch.object(i, "ROOT", i.KIT))
        self.enterContext(patch.dict(os.environ, {}, clear=True))
        self.enterContext(patch.object(preflight, "plasma"))
        self.open = self.enterContext(patch.object(preflight, "active_dolphin", return_value=False))
        self.query = self.enterContext(patch.object(releases, "query", return_value=dict(
            available=True, version="2.6.1", digest="digest", signature="url")))
        self.update = self.enterContext(patch.object(releases, "update", return_value=0))
        self.notice = self.enterContext(patch.object(schedule, "notify", return_value=True))
        self.popen = self.enterContext(patch.object(schedule.subprocess, "Popen"))
        self.enterContext(patch.object(schedule.shutil, "which", return_value="tool"))
        i.STATE.mkdir()
        i.RECORD.mkdir()
        self.record = i.RECORD / "etat.json"
        i.write_json(self.record, dict(version="2.6.0"))
        self.state = i.STATE / "update-state.json"

    def choose(self, mode, frequency="weekly"):
        schedule.configure(i, dict(library.DEFAULTS, updates=mode, frequency=frequency))

    def test_manual_is_inert_even_after_opt_out(self):
        self.assertEqual(library.settings(i)["updates"], "manual")
        self.choose("auto")
        self.assertTrue(schedule.entry(i).is_file())
        self.choose("manual")
        self.assertFalse(schedule.entry(i).exists())
        with patch.dict(os.environ, {"WAYLAND_DISPLAY": "test"}):
            schedule.start(i)
            schedule.check(i)
            self.assertEqual(schedule.watch(i), 0)
        self.popen.assert_not_called()
        self.query.assert_not_called()
        self.assertFalse(self.state.exists())

    def test_foreign_autostart_is_never_replaced(self):
        auto = schedule.entry(i)
        auto.parent.mkdir(parents=True)
        auto.write_text("custom")
        with self.assertRaises(ValueError):
            self.choose("notify")
        self.choose("manual")
        self.assertEqual(auto.read_text(), "custom")

    def test_intervals_and_duplicate_notifications(self):
        now = 1000000
        for period, interval in [("daily", 86400), ("weekly", 604800)]:
            self.choose("notify", period)
            self.query.reset_mock()
            self.notice.reset_mock()
            schedule.tick(i, now)
            schedule.tick(i, now + interval - 1)
            self.query.assert_called_once()
            schedule.tick(i, now + interval)
            self.assertEqual(self.query.call_count, 2)
            self.notice.assert_called_once()
            self.update.assert_not_called()
            now += interval

    def test_failure_retry(self):
        self.choose("notify")
        self.query.side_effect = RuntimeError("offline")
        for now in (1000, 1001, 4599, 4600):
            schedule.tick(i, now)
        self.assertEqual(self.query.call_count, 2)
        self.notice.assert_called_once()
        self.update.assert_not_called()

    def test_deferral_and_recheck(self):
        self.choose("auto")
        self.open.return_value = True
        schedule.tick(i, 1000)
        schedule.tick(i, 1200)
        self.query.assert_called_once()
        self.update.assert_not_called()
        self.assertTrue(i.read_json(self.state)["waiting"])
        self.open.return_value = False

        def install(*args, **kwargs):
            i.write_json(self.record, dict(version="2.6.1"))
            return 0
        self.update.side_effect = install
        schedule.tick(i, 1800)
        self.update.assert_called_once_with(i, "stable", "2.6.0", "digest", scheduled=True)
        self.assertFalse(i.read_json(self.state)["waiting"])
        self.assertEqual(self.notice.call_count, 2)

    def test_consent_and_version_rechecked(self):
        self.choose("auto")
        with patch.object(i, "VERSION", "2.6.1"):
            schedule.permit(i, "2.6.0", "stable")
            for version, channel in [("2.5.0", "stable"), ("2.6.0", "beta")]:
                with self.assertRaises(ValueError):
                    schedule.permit(i, version, channel)
            self.open.return_value = True
            with self.assertRaises(ValueError):
                schedule.permit(i, "2.6.0", "stable")
            self.open.return_value = False
            self.choose("manual")
            with self.assertRaises(ValueError):
                schedule.permit(i, "2.6.0", "stable")

    def test_unsigned_and_older_versions_never_run(self):
        self.choose("auto")
        self.query.return_value = dict(available=True, version="2.6.2")
        schedule.tick(i, 1000)
        self.notice.assert_called_once()
        self.query.return_value = dict(available=True, version="2.5.1", signature="url", digest="digest")
        schedule.tick(i, 1000000)
        self.update.assert_not_called()

    def test_safe_mode_and_transactions_do_not_contact_github(self):
        self.choose("auto")
        for flag in (i.SAFE_MODE, i.JOURNAL):
            flag.touch()
            schedule.check(i)
            flag.unlink()
        self.query.assert_not_called()


@unittest.skipUnless(shutil.which("openssl"), "requires openssl")
class SignatureTests(unittest.TestCase):
    def test_ed25519(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            key, public, archive = root / "temporary.key", root / "release.pub", root / "kit.tar.gz"
            archive.write_bytes(b"fixture")
            subprocess.run(["openssl", "genpkey", "-algorithm", "Ed25519", "-out", key], check=True)
            subprocess.run(["openssl", "pkey", "-in", key, "-pubout", "-out", public], check=True)
            sig = subprocess.check_output(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", archive])
            with patch.object(releases, "__file__", str(root / "releases.py")):
                releases.verify_signature(archive, sig)
                for bad in (b"", sig[:-1], bytes(64)):
                    with self.assertRaises(ValueError):
                        releases.verify_signature(archive, bad)
                archive.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    releases.verify_signature(archive, sig)
