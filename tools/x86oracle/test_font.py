"""Checks Font::DrawText (retro68/Chaos/Font.cpp) with its CharWidth and
Glyph_Blit against Chaos.exe 0x0049C300 (which calls 0x0049BFB0 and
0x00567D20 itself).

    uv run --with unicorn==2.1.1 python tools/x86oracle/test_font.py

The font object is set up in the emulator as Font_Load (0x0049C100)
leaves it (the loader itself uses the C runtime's file I/O); the port's
Font::Load prepares the host side. Strings in several layouts (left,
right, centre, vertical centre, wrapping, line breaks, umlauts) are drawn
over a pattern; the target and the returned width must be identical.
"""

import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402
from test_random import exe_path, ROOT  # noqa: E402

DRAW = 0x0049C300
TARGET, PITCH, CLIP = 0x00634D14, 0x0067FA70, (0x006A8814, 0x006BCCB0, 0x00681660, 0x006331B8)
MASKS, RGB555, LANGUAGE = 0x006BEC24, 0x006BEC30, 0x006BEB7C
W, H = 320, 200
FONTS = ["Sprites/body text 640.sft", "Sprites/heading text 640.sft", "Sprites/body text 800.sft",
         "Sprites/yellowtext.sft"]
CASES = [
    (b"Neues Spiel", (10, 10, 300, 40), 0, (255, 255, 255)),
    (b"Schneller Kampf", (10, 50, 300, 90), 0x04, (230, 200, 120)),
    (b"Spiel verlassen", (10, 100, 300, 130), 0x02, (0, 128, 255)),
    (b"Version 1.000", (200, 160, 310, 190), 0x02 | 0x08, (255, 255, 0)),
    (b"Der Weg der schwarzen Macht: \xfcber M\xe4use, B\xe4ren und gro\xdfe Zauber!", (5, 5, 150, 190), 0x10, (200, 255, 200)),
    (b"Zeile eins\nZeile zwei\n\tTab", (40, 60, 300, 190), 0x04 | 0x08, (255, 128, 128)),
    (b"Clip am Rand", (-20, 185, 400, 230), 0, (255, 255, 255)),
]

DRIVER = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Font.h"
int g_bRGB555;
short g_nRedMask = (short)0xF800, g_nGreenMask = 0x07E0, g_nBlueMask = 0x001F;
extern "C" FILE *ManaFOpen(const char *path, const char *mode) { return fopen(path, mode); }
FILE *File_Open(const char *path, const char *mode) { return fopen(path, mode); }
int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT) { return 0; }
int Palette_BuildEffect(int, int, void **, const unsigned char *) { return 1; }
unsigned short Sprite_DrawParts(SpriteFrame *, int, int, int, int) { return 0; }
int main(int argc, char **argv)
{
    static Font font;
    if (!font.Load(argv[1], 2)) return 1;
    font.m_nSpacing = 2;
    static unsigned short target[%(W)d * %(H)d];
    static const struct { const char *text; int rect[4]; int flags; int rgb[3]; } cases[] = { %(CASES)s };
    for (unsigned c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        for (int i = 0; i < %(W)d * %(H)d; i++) target[i] = (unsigned short)(i * 13);
        Sprite_SetTarget(target, %(W)d, 0);
        Sprite_SetClip(0, 0, %(W)d, %(H)d);
        unsigned width = font.DrawText(cases[c].text, cases[c].rect, cases[c].rgb[0], cases[c].rgb[1], cases[c].rgb[2],
                                       (unsigned char)cases[c].flags, NULL);
        fwrite(&width, 4, 1, stdout);
        for (int i = 0; i < %(W)d * %(H)d; i++) { putchar(target[i] & 0xFF); putchar(target[i] >> 8); }
    }
    return 0;
}
"""


def c_string(data):
    return '"' + "".join("\\x%02x" % b for b in data) + '"'


def build_host():
    tmp = tempfile.mkdtemp()
    cases = ", ".join("{%s, {%d, %d, %d, %d}, %d, {%d, %d, %d}}" % ((c_string(t),) + r + (f,) + rgb)
                      for t, r, f, rgb in CASES)
    driver = os.path.join(tmp, "driver.cpp")
    with open(driver, "w") as handle:
        handle.write(DRIVER % {"W": W, "H": H, "CASES": cases})
    binary = os.path.join(tmp, "font_host")
    r = os.path.join(ROOT, "retro68")
    subprocess.run(["g++", "-m32", "-std=gnu++98", "-O2", "-w", "-iquote", r + "/Chaos", "-iquote", r + "/Platform",
                    "-idirafter", r + "/Platform/win32-include", "-o", binary, driver,
                    os.path.join(r, "Chaos", "Font.cpp"), os.path.join(r, "Chaos", "Sprite.cpp")], check=True)
    return binary


def setup_font(oracle, path):
    """The font object as Font_Load leaves it (palette fonts, version 3)."""
    image = open(path, "rb").read()
    base = oracle.alloc(len(image) + 64)
    oracle.uc.mem_write(base, image)
    f = struct.unpack("<10i", image[:40])
    version, glyphs, lines, has_palette = f[2], f[3], f[4], f[8]
    assert has_palette and version == 3, path
    palette = base + 0x28
    kerning = base + 0x328
    offsets = kerning + f[9] * lines * 8
    glyph_base = offsets + glyphs * 4
    obj = oracle.alloc(0xE3C)
    oracle.uc.mem_write(obj, struct.pack("<6I", base, palette, kerning, offsets, glyph_base, 0))
    oracle.uc.mem_write(obj + 0x220, struct.pack("<6i", f[6] + f[5], 0x14, 0, 0, 2, 1))
    return obj


def oracle_run(oracle, path):
    obj = setup_font(oracle, path)
    target = oracle.alloc(W * H * 2)
    out = []
    for text, rect, flags, rgb in CASES:
        oracle.uc.mem_write(target, b"".join(struct.pack("<H", (i * 13) & 0xFFFF) for i in range(W * H)))
        oracle.uc.mem_write(TARGET, struct.pack("<I", target))
        oracle.uc.mem_write(PITCH, struct.pack("<I", W))
        for address, value in zip(CLIP, (0, 0, W, H)):
            oracle.uc.mem_write(address, struct.pack("<i", value))
        oracle.uc.mem_write(MASKS, struct.pack("<3H", 0xF800, 0x07E0, 0x001F))
        oracle.uc.mem_write(RGB555, struct.pack("<I", 0))
        oracle.uc.mem_write(LANGUAGE, struct.pack("<I", 0))
        text_address = oracle.alloc(len(text) + 1)
        oracle.uc.mem_write(text_address, text + b"\0")
        rect_address = oracle.alloc(16)
        oracle.uc.mem_write(rect_address, struct.pack("<4i", *rect))
        width, _ = oracle.call(DRAW, ecx=obj, stack=[text_address, rect_address, rgb[0], rgb[1], rgb[2], flags, 0])
        out.append(struct.pack("<I", width & 0xFFFFFFFF) + bytes(oracle.uc.mem_read(target, W * H * 2)))
    return b"".join(out)


def main():
    install = os.path.dirname(exe_path())
    binary = build_host()
    oracle = Oracle(exe_path())
    failed = 0
    size = 4 + W * H * 2
    for font in FONTS:
        path = os.path.join(install, font)
        port = subprocess.run([binary, path], capture_output=True, check=True).stdout
        original = oracle_run(oracle, path)
        for c in range(len(CASES)):
            a, b = port[c * size:(c + 1) * size], original[c * size:(c + 1) * size]
            if a != b:
                failed += 1
                pixels = sum(1 for i in range(4, size, 2) if a[i:i + 2] != b[i:i + 2])
                print("%-30s case %d DIFFERENT: width %d vs %d, %d pixels" % (
                    font, c, struct.unpack("<I", a[:4])[0], struct.unpack("<I", b[:4])[0], pixels))
        print("%-30s %d cases checked" % (font, len(CASES)))
    print("all identical" if not failed else "%d cases differ" % failed)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
