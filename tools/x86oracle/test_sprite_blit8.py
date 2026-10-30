"""Checks the paletted sprite path of retro68/Chaos/Sprite.cpp against
Chaos.exe: Sprite_BuildEffects (0x005643E0, effect 0) with
Palette_BuildLevels (0x00568130), the 8-bit blitters Sprite_Blit8
(0x00564A80), Sprite_Blit8Asm (0x00576882 and its Pentium Pro twin
0x005772EA), Sprite_BlitBlack (0x00577747) and Sprite_Draw (0x00565050).

    uv run --with unicorn==2.1.1 python tools/x86oracle/test_sprite_blit8.py

The original builds its light tables itself in the emulator (malloc is
stubbed with the oracle heap); the tables are compared byte for byte
(without their next pointers and the 4 unwritten bytes at the end of
each block), for RGB565 and RGB555. The port's
Sprite::Load prepares the host side; the emulator gets the same object
as Sprite_Load leaves it. Every few frames are drawn at clipping
positions with several light levels and table lists; the target and the
returned status must be identical.
"""

import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402
from test_random import exe_path, ROOT  # noqa: E402

BUILD_EFFECTS, BLIT8, BLIT8_ASM, BLIT8_PPRO, BLIT_BLACK, DRAW = (
    0x005643E0, 0x00564A80, 0x00576882, 0x005772EA, 0x00577747, 0x00565050)
BLIT16 = 0x00579156
TARGET, PITCH, CLIP = 0x00634D14, 0x0067FA70, (0x006A8814, 0x006BCCB0, 0x00681660, 0x006331B8)
RGB555, SKIP_CLIPPED, PFN_BLIT16, PFN_BLIT8 = 0x006BEC30, 0x006BEC10, 0x0066CF78, 0x006A1AE4
W, H = 200, 120
CLIP_RECT = (10, 12, 190, 110)          # top, left, right, bottom
SHEETS = ["Creatures/16Mb Anims/Bat.spr", "Creatures/16Mb Anims/Centaur.spr"]
LEVELS = [16, 8, 2]
FRAME_STEP = 11
POSITIONS = [(60, 60), (5, 60), (185, 60), (60, 5), (60, 110), (2, 2), (195, 118)]
# (function, light level, table list); "c1" is Sprite_Blit8 with
# g_bBlitSkipClipped set.
CASES = [("c", 0, 0), ("c", 127, 1), ("c", -128, 0), ("c", -37, 1), ("c", -0x7F, 0), ("c1", 50, 0),
         ("asm", 0, 0), ("asm", 99, 0), ("asm", -60, 1), ("black", 0, 0),
         ("draw", 0, 0), ("draw", -0x7F, 0), ("draw", 70, 1)]
KINDS = {"c": 0, "c1": 1, "asm": 2, "black": 3, "draw": 4}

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
int Palette_BuildEffect(int, int, void **, const unsigned char *) { return 0; }
unsigned short Sprite_DrawParts(SpriteFrame *, int, int, int, int) { return 0; }
int main(int argc, char **argv)
{
    int levels = atoi(argv[2]);
    g_bRGB555 = atoi(argv[3]);
    static Sprite sprite;
    if (!sprite.Load(argv[1], levels) || !Sprite_BuildEffects(&sprite, 0, levels)) return 1;
    int n = (levels - 1) >> 1, size = 0xC + (n + 1 + (n != levels - 2 ? n : 0)) * 0x200;
    for (unsigned i = 0; i < 4; i++)
        for (unsigned char *node = (unsigned char *)sprite.m_apEffects[i]; node; node = *(unsigned char **)node)
            for (int b = 4; b < size; b += 4) { unsigned v = *(unsigned *)(node + b); fwrite(&v, 4, 1, stdout); }
    static unsigned short target[%(W)d * %(H)d];
    static const int positions[][2] = %(POSITIONS)s;
    static const int cases[][3] = %(CASES)s;
    for (unsigned f = 0; f + 1 < sprite.FrameCount(); f += %(STEP)d)
        for (unsigned p = 0; p < sizeof(positions) / sizeof(positions[0]); p++)
            for (unsigned c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
                for (int i = 0; i < %(W)d * %(H)d; i++) target[i] = (unsigned short)(i * 7);
                Sprite_SetTarget(target, %(W)d, 0);
                Sprite_SetClip(%(CLIP)s);
                g_bBlitSkipClipped = cases[c][0] == 1;
                SpriteFrame *frame = sprite.Frame(f);
                int x = positions[p][0], y = positions[p][1], level = cases[c][1], list = cases[c][2];
                unsigned short status = 0;
                switch (cases[c][0]) {
                case 0: case 1: status = Sprite_Blit8(frame, x, y, level, list); break;
                case 2: status = Sprite_Blit8Asm(frame, x, y, level, list); break;
                case 3: status = Sprite_BlitBlack(frame, x, y); break;
                case 4: status = Sprite_Draw(frame, x, y, level, list); break;
                }
                fwrite(&status, 2, 1, stdout);
                for (int i = 0; i < %(W)d * %(H)d; i++) { putchar(target[i] & 0xFF); putchar(target[i] >> 8); }
            }
    return 0;
}
"""


def build_host():
    tmp = tempfile.mkdtemp()
    driver = os.path.join(tmp, "driver.cpp")
    with open(driver, "w") as handle:
        handle.write(DRIVER % {
            "W": W, "H": H, "CLIP": "%d, %d, %d, %d" % CLIP_RECT, "STEP": FRAME_STEP,
            "POSITIONS": "{" + ", ".join("{%d, %d}" % p for p in POSITIONS) + "}",
            "CASES": "{" + ", ".join("{%d, %d, %d}" % (KINDS[k], l, n) for k, l, n in CASES) + "}"})
    binary = os.path.join(tmp, "sprite8_host")
    r = os.path.join(ROOT, "retro68")
    # The host side stores table pointers in 32-bit frame fields: -m32.
    subprocess.run(["g++", "-m32", "-std=gnu++98", "-O2", "-w", "-iquote", r + "/Chaos", "-iquote", r + "/Platform",
                    "-idirafter", r + "/Platform/win32-include", "-o", binary, driver,
                    os.path.join(r, "Chaos", "Sprite.cpp"), os.path.join(r, "Chaos", "Font.cpp")], check=True)
    return binary


def le32(oracle, address):
    return struct.unpack("<I", oracle.uc.mem_read(address, 4))[0]


def setup_sprite(oracle, image, levels):
    """The sprite object as Sprite_Load leaves it, with its tables built
    by the original (twice, so that list 1 exists)."""
    base = oracle.alloc(len(image) + 64)
    oracle.uc.mem_write(base, image)
    count, palettes = struct.unpack("<II", image[12:20])
    table = base + 0x18 + palettes * 0x300
    frames = table + 4 * count
    obj = oracle.alloc(0x24)
    oracle.uc.mem_write(obj, struct.pack("<9I", base, base + 0x18, table, frames, 0, 0, 0, 0, 0))
    for _ in range(2):
        ok, _ = oracle.call(BUILD_EFFECTS, ecx=obj, stack=[0, levels])
        assert ok == 1
    offsets = struct.unpack("<%dI" % count, image[0x18 + palettes * 0x300:0x18 + palettes * 0x300 + 4 * count])
    for offset in offsets:
        frame = frames + offset
        palette = struct.unpack("<i", oracle.uc.mem_read(frame + 0x1C, 4))[0]
        oracle.uc.mem_write(frame + 0x1C, struct.pack("<I", le32(oracle, obj + 0x10 + 4 * palette)))
    return obj, frames, offsets


def tables(oracle, obj, levels):
    # The block has 4 bytes more than the tables fill (left uninitialized).
    n = (levels - 1) >> 1
    size = 0xC + (n + 1 + (n if n != levels - 2 else 0)) * 0x200
    out = []
    for i in range(4):
        node = le32(oracle, obj + 0x10 + 4 * i)
        while node:
            out.append(bytes(oracle.uc.mem_read(node + 4, size - 4)))
            node = le32(oracle, node)
    return b"".join(out)


def oracle_run(oracle, path, levels, rgb555, asm):
    image = open(path, "rb").read()
    oracle.uc.mem_write(RGB555, struct.pack("<I", rgb555))
    obj, frames, offsets = setup_sprite(oracle, image, levels)
    out = [tables(oracle, obj, levels)]
    target = oracle.alloc(W * H * 2)
    pattern = b"".join(struct.pack("<H", (i * 7) & 0xFFFF) for i in range(W * H))
    oracle.uc.mem_write(PFN_BLIT16, struct.pack("<I", BLIT16))
    oracle.uc.mem_write(PFN_BLIT8, struct.pack("<I", asm))
    for f in range(0, len(offsets) - 1, FRAME_STEP):
        frame = frames + offsets[f]
        for x, y in POSITIONS:
            for kind, level, table_list in CASES:
                oracle.uc.mem_write(target, pattern)
                oracle.uc.mem_write(TARGET, struct.pack("<I", target))
                oracle.uc.mem_write(PITCH, struct.pack("<I", W))
                for address, value in zip(CLIP, CLIP_RECT):
                    oracle.uc.mem_write(address, struct.pack("<i", value))
                oracle.uc.mem_write(SKIP_CLIPPED, struct.pack("<I", kind == "c1"))
                args = [frame, x, y, level, table_list]
                if kind in ("c", "c1"):
                    status, _ = oracle.call(BLIT8, stack=args)
                elif kind == "asm":
                    status, _ = oracle.call(asm, stack=args)
                elif kind == "black":
                    status, _ = oracle.call(BLIT_BLACK, stack=args[:3])
                else:
                    status, _ = oracle.call(DRAW, ecx=frame, edx=x, stack=[y, level, table_list])
                out.append(struct.pack("<H", status & 0xFFFF) + bytes(oracle.uc.mem_read(target, W * H * 2)))
    return b"".join(out)


def main():
    install = os.path.dirname(exe_path())
    binary = build_host()
    failed = 0
    for sheet in SHEETS:
        path = os.path.join(install, sheet)
        for levels in LEVELS:
            for rgb555 in (0, 1):
                port = subprocess.run([binary, path, str(levels), str(rgb555)], capture_output=True, check=True).stdout
                for asm in (BLIT8_ASM, BLIT8_PPRO):
                    oracle = Oracle(exe_path())
                    oracle.stub_malloc()
                    original = oracle_run(oracle, path, levels, rgb555, asm)
                    same = original == port
                    failed += not same
                    if not same:
                        size = 2 + W * H * 2
                        head = len(original) % size
                        where = "tables" if port[:head] != original[:head] else "blits"
                        bad = [i for i in range((len(original) - head) // size)
                               if port[head + i * size:head + (i + 1) * size] != original[head + i * size:head + (i + 1) * size]]
                        print("  first differing blits:", [(i // len(CASES) // len(POSITIONS) * FRAME_STEP,
                                                            POSITIONS[i // len(CASES) % len(POSITIONS)],
                                                            CASES[i % len(CASES)]) for i in bad[:5]], where,
                              len(port), len(original))
                    print("%-32s levels %2d rgb555 %d 0x%08X %s" % (sheet, levels, rgb555, asm,
                                                                  "identical" if same else "DIFFERENT"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
