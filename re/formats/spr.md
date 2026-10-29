# SPR - sprite sheets (Sprites/, Bitmaps/, Interface/)

Loaded by Sprite_Load (Chaos.exe 0x00564110, __thiscall on a 0x24-byte
sprite object). The whole file is read into memory and used in place;
the port must convert every little-endian field (and the 16-bit pixels)
to native order once after loading, since the blitters read the image
through pointers. Status: header and frame table known, frame body
(RLE?) still open.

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
| +0x10..+0x1C | four lists of derived palettes (effect tables) |
| +0x20 | ? (freed on reload) |

## Frame header (offset from the data base)

| Offset | Field |
|---|---|
| +0x00 | end offset / size of the frame (used as end of pixel data) |
| +0x04 | width |
| +0x08 | height |
| +0x1C | palette index; replaced by a pointer into the object's derived palette lists when loaded with palettes (0x005643E0 builds them from cfg\tables.cfg "Reducer" effects: STONE, REDTINT, METAL, ...) |
| +0x20, +0x24 | offsets of further sections (pixel data ends at the first non-zero of +0x20, +0x24, +0x00) |
| +0x2C | offset of the 16-bit pixel data from the frame header |

- 16-bit frames are RGB565; on an RGB555 display (g_bRGB555) the loader
  converts every pixel (0x00564360: `(p >> 1) & 0x7FE0 | p & 0x1F`).
- Buttons.spr: 21 frames, no palette.
