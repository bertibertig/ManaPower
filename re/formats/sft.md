# SFT - bitmap fonts (Sprites/*.sft)

Loaded by Font_Load (Chaos.exe 0x0049C100, __thiscall on the font
object; 4 fonts at boot: heading/body text 640 or 800, toolTip, yellow).
Read whole and used in place like SPR (re/formats/spr.md). Status:
header known, the table after the palette open.

## Header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | magic `SFT\0` |
| 0x04 | 4 | file size (must match, else the font is dropped) |
| 0x08 | 4 | version: 2 (header 0x24) or 3 (header 0x28) |
| 0x0C | 4 | glyph count (0xDF = 223 for the body text) |
| 0x10 | 4 | line height? (0x12 = 18) |
| 0x14 | 4 | ascent? (0x0E); +0x14 + +0x18 is stored as the font's height (+0x220) |
| 0x18 | 4 | 4 |
| 0x1C | 4 | 0 |
| 0x20 | 4 | has palette (1) |
| 0x24 | 4 | v3: count of a per-glyph table (0xDF); v2: set to 0 |

Then (has palette) a 0x300-byte palette, then `count(+0x24 or +0x0C) *
height(+0x10) * 8` bytes of a table (kerning/advance?), the glyph offset
table (`glyph count` x 4) and the glyphs: SPR frames with 8-bit pixels
(palette index at frame +0x1C, replaced by the font's palette list built
by 0x00568130 when loaded with palettes).

## Font object

+0x00 image, +0x04 palette, +0x08 table, +0x0C glyph offsets, +0x10
glyph base, +0x14 palette list, +0x220 height.
