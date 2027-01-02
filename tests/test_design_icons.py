"""Verify that the private SVG sets are complete and usable without browser CSS or fonts."""
from pathlib import Path
import re
import unittest
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1] / "resources/DolphinColorIcons/design"
SVG = "{http://www.w3.org/2000/svg}"
PACKS = ("fluent", "minimal", "minimal-light")
SYMBOLS = ("symbols", "symbols-light")


class DesignIcons(unittest.TestCase):
    def test_complete_sets(self):
        names = """folder home docs desktop images music videos downloads system drive usb phone
                   server network pc trash docx odt txt pdf xlsx csv pptx py css json md zip mp4
                   jpg svg exe html audio code video archive font generic png webp gif image document
                   presentation sheet ods odp mp3 js cpp c sh xml tar deb rpm appimage package""".split()
        symbols = """home star image music video cube drive archive list folder cut copy paste
                     rename delete sort view design preview new more back forward up refresh pin search organize""".split()
        for pack in PACKS + SYMBOLS:
            found = {f.stem for f in (ROOT / pack).glob("*.svg")}
            expected = set(symbols) if pack in SYMBOLS else set(names) | {k + "-small" for k in names}
            self.assertFalse(expected - found, (pack, expected - found))

    def test_standalone_vectors(self):
        allowed = {SVG + name for name in "svg path circle rect defs linearGradient stop g".split()}
        for path in ROOT.glob("*/*.svg"):
            with self.subTest(path=path.relative_to(ROOT)):
                data = path.read_text(encoding="utf-8")
                svg = ET.fromstring(data)
                side = 24 if path.parent.name in SYMBOLS else 64
                self.assertEqual(svg.get("viewBox"), f"0 0 {side} {side}")
                self.assertIsNotNone(svg.find(".//" + SVG + "path"))
                self.assertFalse({elem.tag for elem in svg.iter()} - allowed)
                self.assertNotRegex(data, r"color-mix|light-dark|currentColor|style=|href=|undefined")
                ids = {e.get("id") for e in svg.iter() if e.get("id")}
                for ref in re.findall(r"url\((.*?)\)", data):
                    self.assertTrue(ref.startswith("#") and ref[1:] in ids, ref)
                for color in re.findall(r'(?:stroke|fill|stop-color)="(#[^"]+)"', data):
                    self.assertRegex(color, r"^#(?:[\da-fA-F]{3}){1,2}$")

    def test_compact_file_symbols(self):
        for pack in PACKS:
            for key in ("docx", "xlsx", "pptx", "pdf", "json", "zip"):
                with self.subTest(pack=pack, key=key):
                    full = ET.parse(ROOT / pack / (key + ".svg"))
                    small = ET.parse(ROOT / pack / (key + "-small.svg"))
                    self.assertIsNone(small.find(".//" + SVG + "g"))
                    if pack == "fluent":
                        self.assertIsNotNone(full.find(".//" + SVG + "g"))


if __name__ == "__main__":
    unittest.main()
