"""Offline release fixtures and backup policy regressions."""
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import tarfile
import unittest
from unittest.mock import patch
import urllib.error

import installer
from resources import library, releases, preflight


class ReleaseTests(unittest.TestCase):
    def row(self, version, **kw):
        return dict(tag_name="v"+version, body="## FR\nNouveau\n## EN\nNew", **kw)

    def test_channels_and_downgrade(self):
        rows = [self.row("2.7.0-beta.2", prerelease=True), self.row("2.6.1"), self.row("2.6.9", draft=True),
                self.row("2.7.0-beta.10", prerelease=True), self.row("2.3.2")]
        self.assertEqual(releases.latest(rows, "beta", "2.6.0")["version"], "2.7.0-beta.10")
        self.assertEqual(releases.latest(rows, "stable", "2.6.0")["version"], "2.6.1")
        self.assertEqual(releases.latest(rows, "stable", "2.7.0-beta.10")["version"], "2.6.1")
        self.assertFalse(releases.latest(rows, "stable", "2.7.0")["available"])
        self.assertFalse(releases.latest([], "beta", "2.6.0")["available"])

    def test_untrusted_or_unsigned_assets_are_not_offered(self):
        name = "dolphin-design-2.6.1-linux-" + releases.platform.machine() + ".tar.gz"
        url = f"https://github.com/{releases.REPO}/releases/download/v2.6.1/{name}"
        asset = dict(name=name, browser_download_url=url, size=1, digest="sha256:" + "a"*64)
        sig = dict(name=name+".sig", browser_download_url=url+".sig", size=64)
        self.assertNotIn("download", releases.latest([self.row("2.6.1", assets=[asset])], "stable", "2.6.0"))
        for override in (dict(browser_download_url="https://example.invalid/release"), dict(digest=None),
                         dict(name="../kit"), dict(size=releases.MAX_BYTES+1)):
            self.assertNotIn("download", releases.latest([self.row("2.6.1", assets=[asset | override, sig])], "stable", "2.6.0"))
        self.assertEqual(releases.latest([self.row("2.6.1", assets=[asset, sig])], "stable", "2.6.0")["download"], url)
        with self.assertRaises(ValueError):
            releases.Redirect().redirect_request(None, None, 302, "", {}, "http://github.com/download")
        with patch.object(releases.urllib.request, "build_opener") as opener:
            opener.return_value.open.side_effect = urllib.error.URLError("offline")
            with self.assertRaises(RuntimeError):
                releases.fetch(releases.API, 100)

    def archive(self, name="installer.py", version="2.6.1", symlink=False):
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode="w:gz") as src:
            f = tarfile.TarInfo("dolphin-design-2.6.1/" + name)
            raw = f'VERSION = "{version}"\n'.encode()
            if symlink:
                f.type = tarfile.SYMTYPE
                f.linkname = "/outside"
            else:
                f.size = len(raw)
            src.addfile(f, io.BytesIO(raw))
        return data.getvalue()

    def test_verification_before_execution(self):
        cache = self.enterContext(tempfile.TemporaryDirectory())
        self.enterContext(patch.dict(os.environ, XDG_CACHE_HOME=cache))
        for valid, raw in [(False, self.archive("../escape")), (False, self.archive(version="2.6.0")),
                    (False, self.archive("installer.py", symlink=True)), (True, self.archive())]:
            digest = hashlib.sha256(raw).hexdigest()
            info = dict(download="fixture", signature="sig", size=len(raw), digest=digest, version="2.6.1")
            with patch.object(releases, "query", return_value=info), patch.object(releases, "fetch", return_value=raw), \
                    patch.object(releases, "verify_signature"), patch.object(releases.subprocess, "run") as process:
                with self.assertRaises(ValueError):
                    releases.update(installer, "stable", "2.6.0", "b"*64)
                with patch.object(releases, "fetch", return_value=b"damaged"), self.assertRaises(ValueError):
                    releases.update(installer, "stable", "2.6.0", digest)
                process.assert_not_called()
                if valid:
                    releases.update(installer, "stable", "2.6.0", digest)
                    process.assert_called_once()
                else:
                    with self.assertRaises(ValueError):
                        releases.update(installer, "stable", "2.6.0", digest)
                    process.assert_not_called()


class BackupTests(unittest.TestCase):
    def setUp(self):
        tmp = self.enterContext(tempfile.TemporaryDirectory())
        self.state = Path(tmp)
        self.enterContext(patch.object(installer, "STATE", self.state))
        self.base = library.root(installer)
        self.base.mkdir()

    def sample(self, n):
        p = self.base / f"{n:032x}"
        p.mkdir()
        common = dict(version="2.10.0", theme="slate")
        for key in installer.ASSETS:
            (p / key).write_bytes(b"fixture")
        files = {key: installer.signature(p / key) for key in [*installer.ASSETS, *library.PREFS]}
        installer.write_json(p / "manifest.json", dict(**common, files=files))
        installer.write_json(p / "index.json", dict(**common, created=n, size=200, name="Test",
                             reason="manual", digest=installer.runtime.digest(p / "manifest.json")))
        return p

    def test_damaged_backups_never_displace_healthy_copies(self):
        good = [self.sample(n) for n in range(3)]
        incomplete = self.sample(4)
        installer.write_json(incomplete / "index.json", dict(created=4))
        corrupt = self.sample(5)
        (corrupt / "manifest.json").write_text("{")
        broken = self.sample(6)
        (broken / "module").write_bytes(b"damaged")
        library.prune(installer)
        self.assertTrue(all(path.exists() for path in good))
        invalid = [v for v in library.listing(installer) if v.get("invalid")]
        self.assertEqual(len(invalid), 2)
        self.assertTrue(all(v["pinned"] for v in invalid))
        with self.assertRaises(ValueError):
            library.checked(installer, incomplete.name)

    def test_invalid_manager_json_disables_background_tasks(self):
        path = self.state / "manager.json"
        for value in ("[" * 1500 + "]" * 1500, '["updates"]', '{', '{"updates":"auto"}' + ' ' * 65536):
            path.write_text(value)
            self.assertEqual(library.settings(installer), library.DEFAULTS)

    def test_saved_searches_across_upgrade(self):
        targets = {key: self.state / key for key in installer.TARGETS}
        self.enterContext(patch.object(installer, "TARGETS", targets))
        self.enterContext(patch.object(installer, "CONFIG", self.state))
        self.enterContext(patch.object(installer, "RECORD", self.state))
        self.enterContext(patch.object(library, "palette", return_value=""))
        for key in installer.ASSETS:
            targets[key].write_bytes(b"fixture")
        assets = {k: installer.signature(targets[k]) for k in installer.ASSETS}
        def snapshot(version):
            installer.write_json(self.state / "etat.json", dict(version=version, fichiers=assets))
            return library.checked(installer, library.capture(installer, "upgrade"))
        path = library.locations(installer)["searches"]
        old = snapshot("2.12.3")
        self.assertNotIn("searches", old[1]["files"])
        path.write_text('{"saved":["work"]}')
        current = snapshot("2.13.0")
        path.write_text('{"saved":["art"]}')
        library.restore_preferences(installer, *old)
        self.assertEqual(json.loads(path.read_text())["saved"], ["art"])
        library.restore_preferences(installer, *current)
        self.assertEqual(json.loads(path.read_text())["saved"], ["work"])
        (current[0] / "searches").write_text("{}")
        with self.assertRaises(ValueError):
            library.checked(installer, current[0].name)

    def test_retention_and_pins(self):
        for n in range(6):
            self.sample(n)
        library.pin(installer, "0"*32, True)
        library.prune(installer)
        self.assertEqual([x["created"] for x in library.listing(installer)], [5, 4, 3, 0])
        library.pin(installer, "0"*32, False)
        self.assertEqual([x["created"] for x in library.listing(installer)], [5, 4, 3])

    def test_no_path_escape(self):
        (self.base / ("a"*32)).symlink_to(self.state)
        for bad in ["..", "", "/", "../abc", None, "a"*32]:
            with self.assertRaises(ValueError):
                library.folder(installer, bad)
        with self.assertRaises(ValueError):
            library.purge(installer, "wrong")

    def test_platform_families(self):
        for os_id, tool in (("fedora","dnf"), ("arch","pacman"), ("ubuntu","apt"), ("suse","zypper")):
            with patch.object(preflight.platform,"freedesktop_os_release", return_value={"ID": os_id}), \
                    patch.object(preflight.shutil,"which", side_effect=lambda n:n if n==tool else None), \
                    patch.object(Path, "exists", return_value=False):
                self.assertEqual(preflight.platform_details()["packageManager"], tool)
        with patch.object(preflight.platform,"freedesktop_os_release",return_value={"ID":"bazzite"}), \
                patch.object(Path,"exists",return_value=True), patch.object(preflight.shutil,"which",return_value="tool"):
            self.assertTrue(preflight.platform_details()["immutable"])
            self.assertEqual(preflight.platform_details()["packageManager"], "rpm-ostree")
