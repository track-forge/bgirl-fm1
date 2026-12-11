# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET

spec = importlib.util.spec_from_file_location(
    "cart_lines", Path(__file__).resolve().parents[1] / "cart_lines.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def source(body):
    return {"format": "svg-to-cyberart/1", "svg":
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 16">' + body + "</svg>"}


LINE = '<path d="M 0 0 L 32 16" fill="none" stroke="#ff00ff"/>'


class CartLinesTest(unittest.TestCase):
    def test_closed_path(self):
        poly = LINE.replace("32 16", "32 16 L 8 8 Z")
        self.assertEqual(module.compile_cart(source(poly)), {
            "version": 1, "palette": [0, 0xf81f, 0, 0],
            "segments": [["line", 1, 0, 0, 32, 16], ["line", 1, 32, 16, 8, 8],
                         ["line", 1, 8, 8, 0, 0]],
        })

    def test_reject_unsupported(self):
        for body in (LINE.replace("L 32 16", "C 8 8 16 8 32 16"),
                     LINE.replace("32 16", "33 16"), LINE.replace("32 16", "0 0"),
                     LINE.replace("none", "#000000"), LINE.replace("/>", ' opacity="0.5"/>'),
                     LINE.replace("/>", ' transform="translate(1 1)"/>'),
                     LINE.replace("/>", ''), LINE * 33, "<g>" + LINE + "</g>",
                     "".join(LINE.replace("ff00ff", c) for c in
                             ("ff0000", "00ff00", "0000ff", "000000"))):
            with self.subTest(body=body[:100]), self.assertRaises((ValueError, ET.ParseError)):
                module.compile_cart(source(body))


if __name__ == "__main__":
    unittest.main()
