# Encrypted CFG (Cfg/Encrypted/*.cfg)

The game tables (ai, chaos, creature, effectani, effects, HTH, mitems,
objects, printfx, spells, tables). WinMain decodes each into `cfg/` under
the same name on every start (where the game reads them); Main_Shutdown
encodes the plain copies back and deletes them. Reconstructed in
retro68/Chaos/File.cpp (decoding; the encoder is open).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | seed of the XOR stream (`GetTickCount() ^ 0x5A2387C3` when written) |
| 0x04 | 4 | decoded size |
| 0x08 | 4 | checksum of the payload (bytes 0x14 to the end) |
| 0x0C | 4 | checksum of the decoded data |
| 0x10 | 4 | method: 0 stored, 1 (0x00498990, unused by the game's files), 2 LZSS |
| 0x14 | | payload |

All words little-endian. Everything from offset 4 is XORed with an R250
stream (Random.cpp) seeded with the seed word: whole words with each
32-bit output, the tail bytes with its low byte (0x00498720; its own
inverse). The checksum alternately XORs and adds the little-endian words
(word 0 XOR, word 1 add, ...), whole words only.

## LZSS (method 2, 0x00499150)

Bit-wise LZSS as in Mark Nelson's "The Data Compression Book": bits are
read from the high bit of each byte down; a 4096-byte window, zeroed,
written from position 1. Flag bit 1: an 8-bit literal. Flag 0: a 12-bit
window position (0 ends the stream) and a 4-bit length; length + 2 bytes
are copied from the window. Decoding also stops at the decoded size.

The encoder (0x00498580) tries method 1 (0x004987F0) and LZSS (0x004992D0,
binary tree 0x00498A00-0x00498E40) and keeps the smallest of them and
storing.

All eleven files of the German CD decode with both checksums intact and
equal the plain copies the installation leaves in `CFG/`.
