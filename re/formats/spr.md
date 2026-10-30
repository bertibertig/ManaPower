# SPR - sprite sheets (Sprites/, Bitmaps/, Interface/)

Loaded by Sprite_Load (Chaos.exe 0x00564110, __thiscall on a 0x24-byte
sprite object). The whole file is read into memory and used in place;
the port must convert every little-endian field (and the 16-bit pixels)
to native order once after loading, since the blitters read the image
through pointers. Status: 16-bit frames fully known (blitter verified against the
original), 8-bit frames and their light tables too; sections +0x20/+0x24
open.

## Header (0x18 bytes)

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | magic `SPR\0` |
| 0x04 | 4 | file size |
| 0x08 | 4 | version, must be 4 ("Incorrect Sprite Version") |
| 0x0C | 4 | frame count |
| 0x10 | 4 | palette count (0: 16-bit RGB565 frames) |
| 0x14 | 4 | ? (0) |

Then `palette count` palettes of 0x300 bytes (256 x RGB), then the frame
offset table (`frame count` x 4, offsets from the end of the table),
then the frames.

## Sprite object (0x24 bytes)

| Offset | Field |
|---|---|
| +0x00 | file image (heap) |
| +0x04 | first palette (NULL without palettes) |
| +0x08 | frame offset table |
| +0x0C | frame data base (offsets in the table count from here) |
| +0x10..+0x1C | per palette a list of derived color tables: node = next pointer, shift, middle index n, then 2n+1 tables of 256 16-bit colors (dark levels, palette, bright levels); effect 0 = light levels, 1-9 = cfg\tables.cfg Reducers |
| +0x20 | ? (freed on reload) |

## Frame header (offset from the data base)

| Offset | Field |
|---|---|
| +0x00 | end offset / size of the frame (used as end of pixel data) |
| +0x04 | width |
| +0x08 | height |
| +0x1C | palette index; replaced by a pointer into the object's derived palette lists when loaded with palettes (0x005643E0 builds them from cfg\tables.cfg "Reducer" effects: STONE, REDTINT, METAL, ...) |
| +0x20, +0x24 | offsets of further sections (pixel data ends at the first non-zero of +0x20, +0x24, +0x00) |
| +0x28 | line table: `height` entries of (control offset, pixel offset), both from the frame header |

Each line's control bytes are pairs: a transparent run, then an opaque
count whose pixels follow in the line's pixel data (16-bit RGB565 for
`palette = -1`, else 8-bit indices); a line ends when the runs add up
to the width. The blitter draws at (x - hot x, y - hot y) into a target
and clip rectangle set by 0x00564970/0x00564990 (asm 0x00579156,
x86-verified in tools/x86oracle/test_sprite_blit.py).

- 8-bit pixels are drawn as `table[n + (level >> shift)][index]` (a
  negative quotient moved one towards n); level -0x7F draws black.
- 16-bit frames are RGB565; on an RGB555 display (g_bRGB555) the loader
  converts every pixel (0x00564360: `(p >> 1) & 0x7FE0 | p & 0x1F`).
- Buttons.spr: 21 frames, no palette.
