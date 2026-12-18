"""Catch stale generated themes and low contrast after actual LCD quantization."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from themes import HEADER, header, resolve


def luminance(value):
    r, g, b = bytes.fromhex(value[1:])
    r, g, b = r >> 5, g >> 5, b >> 6
    # RGB332 canvas -> RGB565 panel, then expand by bit replication.
    r, g, b = r * 4 + (r >> 1), g * 9, b * 10 + (b >> 1)
    channels = [(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)]
    def linear(n):
        n /= 255
        return n / 12.92 if n <= .04045 else ((n + .055) / 1.055) ** 2.4
    return sum(w * linear(c) for w, c in zip((.2126, .7152, .0722), channels))


class ThemeTests(unittest.TestCase):
    def test_firmware_palette(self):
        self.assertEqual(HEADER.read_text(), header(resolve()))

    def test_lcd_contrast(self):
        theme = resolve()
        bar = theme["bar"]
        def check(bg, text):
            lo, hi = sorted((luminance(bg), luminance(text)))
            self.assertGreaterEqual((hi + .05) / (lo + .05), 4.5, (bg, text))
        for k in ("ink", "muted", "error"):
            check(bar["bg"], bar[k])
        for pet in theme["pets"]:
            with self.subTest(pet=pet["name"]):
                for color in [pet["ink"], pet["muted"], pet["emphasis"], *pet["states"].values()]:
                    check(pet["bg"], color)
                check(pet["accent"], theme["selectedInk"])
                check(bar["bg"], pet["accent"])
