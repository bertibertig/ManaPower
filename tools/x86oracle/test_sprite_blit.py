"""Checks Sprite_Blit16 (retro68/Chaos/Sprite.cpp) against Chaos.exe's
16-bit sprite blitters 0x00579156 and its Pentium Pro twin 0x00578D88.

    uv run --with unicorn==2.1.1 python tools/x86oracle/test_sprite_blit.py

Every frame of a few 16-bit sprite sheets is drawn into a 200x120 target
at positions that clip on each side (and none); the target must end up
identical. The port's loader (Sprite::Load, with its conversion of the
little-endian image) prepares the frames on the host side.
"""

import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402
from test_random import exe_path, ROOT  # noqa: E402

BLITTERS = [0x00579156, 0x00578D88]
TARGET, PITCH, CLIP = 0x00634D14, 0x0067FA70, (0x006A8814, 0x006BCCB0, 0x00681660, 0x006331B8)
W, H = 200, 120
CLIP_RECT = (10, 12, 190, 110)          # top, left, right, bottom
SHEETS = ["Sprites/Buttons.spr", "Sprites/border.spr", "Sprites/CheckBox.spr"]
POSITIONS = [(60, 50), (5, 50), (180, 50), (60, 2), (60, 100), (2, 2), (195, 115)]

DRIVER = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Sprite.h"
int g_bRGB555;
FILE *File_Open(const char *path, const char *mode) { return fopen(path, mode); }
int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT) { return 0; }
int Palette_BuildLevels(int, void **, const unsigned char *) { return 1; }
int Palette_BuildEffect(int, int, void **, const unsigned char *) { return 1; }
unsigned short Sprite_DrawParts(SpriteFrame *, int, int, int, int) { return 0; }
int main(int argc, char **argv)
{
    Sprite sprite;
    memset(&sprite, 0, sizeof(sprite));
    if (!sprite.Load(argv[1], 0)) return 1;
    static unsigned short target[%(W)d * %(H)d];
    int positions[][2] = %(POSITIONS)s;
    for (unsigned f = 0; f < sprite.FrameCount(); f++)
        for (unsigned p = 0; p < sizeof(positions) / sizeof(positions[0]); p++) {
            for (int i = 0; i < %(W)d * %(H)d; i++) target[i] = (unsigned short)(i * 7);
            Sprite_SetTarget(target, %(W)d, 0);
            Sprite_SetClip(%(CLIP)s);
            Sprite_Blit16(sprite.Frame(f), positions[p][0], positions[p][1]);
            for (int i = 0; i < %(W)d * %(H)d; i++) { putchar(target[i] & 0xFF); putchar(target[i] >> 8); }
        }
    return 0;
}
"""


def build_host():
    tmp = tempfile.mkdtemp()
    driver = os.path.join(tmp, "driver.cpp")
    with open(driver, "w") as handle:
        handle.write(DRIVER % {"W": W, "H": H, "CLIP": "%d, %d, %d, %d" % CLIP_RECT,
                               "POSITIONS": "{" + ", ".join("{%d, %d}" % p for p in POSITIONS) + "}"})
    binary = os.path.join(tmp, "sprite_host")
    r = os.path.join(ROOT, "retro68")
    subprocess.run(["g++", "-m32", "-std=gnu++98", "-O2", "-w", "-iquote", r + "/Chaos", "-iquote", r + "/Platform",
                    "-idirafter", r + "/Platform/win32-include", "-o", binary, driver,
                    os.path.join(r, "Chaos", "Sprite.cpp")], check=True)
    return binary


def oracle_targets(oracle, path, blitter):
    image = open(path, "rb").read()
    base = oracle.alloc(len(image) + 64)
    oracle.uc.mem_write(base, image)
    count, palettes = struct.unpack("<II", image[12:20])
    table = 0x18 + palettes * 0x300
    offsets = struct.unpack("<%dI" % count, image[table:table + 4 * count])
    frames = base + table + 4 * count
    target = oracle.alloc(W * H * 2)
    out = []
    for offset in offsets:
        for x, y in POSITIONS:
            oracle.uc.mem_write(target, b"".join(struct.pack("<H", (i * 7) & 0xFFFF) for i in range(W * H)))
            oracle.uc.mem_write(TARGET, struct.pack("<I", target))
            oracle.uc.mem_write(PITCH, struct.pack("<I", W))
            for address, value in zip(CLIP, CLIP_RECT):
                oracle.uc.mem_write(address, struct.pack("<i", value))
            oracle.call(blitter, stack=[frames + offset, x & 0xFFFFFFFF, y & 0xFFFFFFFF])
            out.append(bytes(oracle.uc.mem_read(target, W * H * 2)))
    return b"".join(out)


def main():
    install = os.path.dirname(exe_path())
    binary = build_host()
    oracle = Oracle(exe_path())
    failed = 0
    for sheet in SHEETS:
        path = os.path.join(install, sheet)
        port = subprocess.run([binary, path], capture_output=True, check=True).stdout
        for blitter in BLITTERS:
            original = oracle_targets(oracle, path, blitter)
            same = original == port
            failed += not same
            print("%-22s 0x%08X %s (%d bytes)" % (sheet, blitter, "identical" if same else "DIFFERENT", len(port)))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
