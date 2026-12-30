"""Distribution-independent updates, without network or changes to the host."""
import os
import unittest
from unittest.mock import patch

import installer
from resources import preflight, releases


def pair(suffix, digest="1"):
    name = f"dolphin-design-2.7.7-{suffix}.tar.gz"
    url = f"https://github.com/{releases.REPO}/releases/download/v2.7.7/{name}"
    return [dict(name=name, digest="sha256:" + digest * 64, browser_download_url=url, size=8192),
            dict(name=name+".sig", browser_download_url=url+".sig", size=64)]


def select(assets, dist="fedora", version="45", machine="x86_64"):
    with patch.object(releases.platform, "freedesktop_os_release", return_value={"ID":dist, "VERSION_ID":version}), \
            patch.object(releases.platform, "machine", return_value=machine):
        return releases.latest([dict(tag_name="v2.7.7", assets=assets)], "stable", "2.7.6")


class Portable(unittest.TestCase):
    def setUp(self):
        self.tools = self.enterContext(patch.object(preflight.shutil, "which", return_value="tool"))
        self.enterContext(patch.dict(os.environ, {"DOLPHIN_DESIGN_LANGUAGE":"en"}))
        self.native = pair("fedora45-x86_64")
        self.linux = pair("linux-x86_64", "2")
        self.source = pair("source", "3")
        self.assets = self.source + self.linux + self.native

    def test_exact_name_beats_generic_and_sources(self):
        self.assertEqual(select(self.assets)["kind"], "native")
        for dist, version in (("fedora","44"), ("bazzite","45"), ("debian","13"), ("ubuntu","26.04"),
                              ("arch",""), ("manjaro",""), ("opensuse-tumbleweed","20260101"), ("nixos","26.05"),
                              ("neon","24.04"), ("gentoo",""), ("alpine","3.23"), ("unknown",""), ("","")):
            with self.subTest(dist=dist):
                result = select(self.assets, dist, version)
                self.assertEqual(result["kind"], "linux")
                self.assertIn("linux-x86_64", result["download"])
                self.assertIn("x86_64", result["target"])
                self.assertFalse(result.get("reason"))

    def test_source_on_other_platforms_and_alias(self):
        for arch in ("aarch64", "riscv64", "ppc64le"):
            result = select(self.assets, machine=arch)
            self.assertEqual(result["kind"], "source")
            self.assertTrue(result["download"].endswith("-source.tar.gz"))
            self.assertEqual(result["signature"], result["download"] + ".sig")
        result = select(pair("linux-aarch64","3") + self.assets, machine="aarch64")
        self.assertEqual(result["kind"], "source")
        self.assertEqual(select(self.native+self.source, "bazzite")["kind"], "source")

    def test_unsigned_and_malformed_artifacts(self):
        for key, value in (("digest", None), ("digest","bad"), ("size", -1), ("size","1"),
                           ("browser_download_url", "https://example.invalid/")):
            bad = [self.linux[0] | {key:value}, self.linux[1]]
            result = select(bad)
            self.assertNotIn("download", result)
            self.assertTrue(result["reason"])
            self.assertEqual(select(bad+self.source)["kind"],"source")
        for sig in ({'size':65}, {'browser_download_url':'https://example.invalid/'}):
            result = select([self.source[0], self.source[1] | sig])
            self.assertIn("signature", result["reason"])
            self.assertNotIn("digest", result)
        self.assertNotIn("download", select(self.native, "bazzite"))
        self.assertNotIn("download", select([self.source[0]]))

    def test_missing_tools_only_block_when_required(self):
        self.tools.side_effect = lambda name: None if name == "cmake" else "tool"
        self.assertIn("cmake", select(self.source)["reason"])
        self.assertFalse(select(self.assets).get("reason"))
        self.tools.side_effect = lambda name: None if name == "openssl" else "tool"
        self.assertIn("OpenSSL", select(self.assets)["reason"])
        with patch.object(releases, "query", return_value=select(self.source)), patch.object(releases, "fetch") as fetch:
            with self.assertRaisesRegex(ValueError, "OpenSSL"):
                releases.update(installer,"stable","2.7.5","3"*64)
            fetch.assert_not_called()

    def test_bilingual_notes(self):
        notes = ("## English\r\n**[Installer](https://github.com/x/y/releases/download/a/b)**"
                 " · [Help](https://github.com/x/y)\r\n- **New** \x60.desktop\x60\n"
                 "## Français\n**[Guide](https://example.invalid/fr)**\n<img src='file:///bad'>\n* Nouveauté")
        clean = releases.notes_text(notes)
        self.assertEqual(clean, "## English\n•  New .desktop\n## Français\nGuide\n\n•  Nouveauté")

    def test_only_compatibility_errors_trigger_local_build(self):
        with patch.object(installer, "has_sources", return_value=True), \
                patch.object(installer, "validate_runtime") as validate, \
                patch.object(installer, "compile_kit") as build, patch.object(preflight,"manager_probe") as probe:
            for code in ("integrity", "open", "desktop", "sandbox", "native"):
                validate.side_effect = preflight.Blocked(code,"stop","stop")
                with self.assertRaises(preflight.Blocked):
                    installer.prepare_install()
                build.assert_not_called()
            validate.side_effect = [preflight.Blocked("build","compile","compiler"), "ready"]
            self.assertEqual(installer.prepare_install(), "ready")
            build.assert_called_once()
            probe.assert_called_once()

    def test_incompatible_manager_and_failed_rebuild(self):
        with patch.object(installer, "has_sources", return_value=True), \
                patch.object(installer, "validate_runtime", return_value="ready"), \
                patch.object(installer, "compile_kit") as build, patch.object(preflight,"manager_probe") as probe:
            probe.side_effect = preflight.Blocked("build","bad Qt","Qt")
            with self.assertRaises(preflight.Blocked):
                installer.prepare_install()
            build.assert_called_once()
            self.assertEqual(probe.call_count, 2)

    def test_installed_kit_never_rebuilt(self):
        with patch.object(installer, "ROOT", installer.KIT.resolve()), \
                patch.object(installer, "validate_runtime", side_effect=preflight.Blocked("build","stop","stop")), \
                patch.object(installer, "compile_kit") as build:
            with self.assertRaises(preflight.Blocked):
                installer.prepare_install()
            build.assert_not_called()
