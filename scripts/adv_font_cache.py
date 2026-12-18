"""Export the two bitmap fonts in DOT R2 as a fixed-row cache for the HTML simulator."""
import codecs
import os
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
gfx = Path(os.environ.get('FOVEA_ARDUINO_TOOLS', root / '.tools')) / 'user/libraries/M5GFX'
fonts = gfx / 'src/lgfx/Fonts'
out = root / 'prototype/references'


def glyphs(font):
    """Walk both U8g2 ranges. Skip the four-byte Unicode lookup records."""
    pos = 23
    while font[pos + 1]:
        yield font[pos], pos + 2
        pos += font[pos + 1]
    pos = 23 + int.from_bytes(font[21:23], 'big')
    pos += int.from_bytes(font[pos:pos + 2], 'big')
    while font[pos] or font[pos + 1]:
        yield int.from_bytes(font[pos:pos + 2], 'big'), pos + 3
        pos += font[pos + 2]


def raster(font, pos, *, metrics=False):
    """Read U8g2 run pairs and place their set bits in a 16-row character cell."""
    bit = pos * 8

    def read(bits, signed=False):
        nonlocal bit
        start, offset = divmod(bit, 8)
        bit += bits
        value = ((font[start] | font[start+1] << 8) >> offset) & ((1 << bits)-1)
        return value - (1 << (bits-1)) if signed else value

    w, h = read(font[4]), read(font[5])
    left, bottom, advance = (read(n, True) for n in font[6:9])
    top = font[10] + int.from_bytes(font[12:13], 'big', signed=True) - bottom - h
    assert advance in (8, 16)
    rows = [0] * 16
    p = 0
    while p < w*h:
        blank, ink = read(font[2]), read(font[3])
        assert blank + ink > 0
        while True:
            p += blank
            for k in range(p, p+ink):
                y, x = divmod(k, w)
                assert 0 <= top+y < 16 and 0 <= left+x < 16
                rows[top+y] |= 1 << (left+x)
            p += ink
            if not read(1):
                break
    assert p == w*h
    bitmap = bytes([advance]) + b''.join(row.to_bytes(2, 'little') for row in rows)
    return (bitmap, (w, left, advance)) if metrics else bitmap


def efont():
    src = (fonts/'efont/lgfx_efont_cn.c').read_bytes().split(b'lgfx_efont_cn_16[318199] =', 1)[1].split(b';\n', 1)[0]
    return codecs.escape_decode(b''.join(x.strip()[1:-1] for x in src.splitlines() if x.strip()))[0] + b'\0'


def main():
    glcd = (fonts/'glcdfont.h').read_text()
    table = glcd.split('= {', 1)[1].split('};', 1)[0]
    ascii_font = bytes(int(h, 16) for h in re.findall(r'0x([a-fA-F0-9]{2})', re.sub('//[^\n]*', '', table)))
    cjk = efont()
    app = (root/'outputs/0x10000-DOT-ADV-typeless-r2.bin').read_bytes()
    if len(ascii_font) != 1280 or len(cjk) != 318199 or ascii_font not in app or cjk not in app:
        raise ValueError('Font data does not match the R2 image')
    bitmap = {code: raster(cjk, pos) for code, pos in glyphs(cjk)}
    assert len(bitmap) == 7545
    cache = ascii_font + b''.join(code.to_bytes(2, 'little') + cell for code, cell in bitmap.items())
    (out/'adv-fonts.bin').write_bytes(cache)
    license_text = '\n\n'.join(['M5GFX 0.3.1', (gfx/'LICENSE').read_text().strip(),
                               'Font0 (glcdfont.h)', glcd.split('/*',1)[1].split('*/',1)[0].strip(),
                               'efontCN_16 · (c) Copyright 2000-2003 /efont/ The Electronic Font Open Laboratory.',
                               (fonts/'efont/COPYRIGHT.txt').read_text().strip()])
    (out/'ADV-FONT-LICENSE.txt').write_text(license_text + '\n')
    print('R2 match: Font0, efontCN_16.', len(bitmap), 'glyphs.', len(cache), 'bytes.')
    print('Non-font symbols:', [v for v in '↑↓←→↵‹›·…□？' if ord(v) not in bitmap])


if __name__ == '__main__':
    main()
