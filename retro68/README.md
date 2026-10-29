# retro68

The Mac OS 8.6-9.2.2 PowerPC port (Retro68), see ../docs/plan.md
("Variante D") and ../AGENTS.md.

- `Chaos/` - the game reconstructed from Chaos.exe, one file per original
  module (names marked "inferred" in ../re/symbols/functions.csv where
  the original name is unknown). Each function carries its address
  (`// Chaos.exe 0x...`). `Unported.cpp` holds logged stand-ins for what
  is not reconstructed yet, including the temporary first screen.
- `Platform/` - the Windows APIs the exe imports, for Mac OS 9 and the
  32-bit Linux host build: Win32 subset (win32_*.c), INI files, MCI
  cdaudio from Music/ (mci_cdaudio.c), DirectDraw (ddraw.cpp), DirectSound
  (dsound.cpp), mmio, AMStream for the FMV (amstream.cpp, avi.c, pcm.c),
  jpeg.dll's jpeg_read (jpeg.c). `sdl.c` is the Mac shell (the only SDL
  user), `host.c` the host shell. `win32-include/` stands in for the SDK
  headers.
- `third_party/` - sdl2macos9 (submodule), indeo4 (FFmpeg 4.3's Indeo 4
  decoder on a compat layer, LGPL), libjpeg (libjpeg-turbo 2.1.1 C
  decoder).

Build: `mana-build` skill; host: `../tools/host_run.sh`.
