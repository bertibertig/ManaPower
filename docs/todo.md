# Todo

Keep this current: tick items off when done, add what you discover.

## Phase 0 — Foundations

- [x] Repo, `.gitignore` + pre-commit guard against game data, `local.env`
- [x] Skills: mana-build, mana-re, winref, os9-emu, mac-hw-test,
      mana-profile; MCP `classic-mac-hardware` (`.mcp.json`)
- [x] `tools/extract_cd.py`: data track + Redbook tracks as AIFF
- [x] Ghidra project imported (`tools/ghidra_headless.sh import`)
- [x] winref: CD check, music, FMV, 640x480 and 800x600 work under Wine +
      CDEmu (findings 2026-10-29)
- [ ] winref: check which Redbook track plays where (main menu, realm,
      battle) against `CFG/music.cfg`; record the null-sink monitor
- [ ] Reference screenshot set (main menu, quick battle, realm map,
      grimoire, tutorial battle, battle end) in both resolutions
- [x] CD check located and understood (0x0047BDC0)
- [ ] Identify library code: MSVC 6 CRT/STL (Ghidra FID/function ID for
      VC6), DirectX GUIDs, NuMega/Compuware runtime → `functions.csv`
- [ ] Module map: functions per `__FILE__` assert string + link order;
      seed `re/symbols/functions.csv`
- [ ] Find the main loop, screen/state machine and render path
      (DirectDraw pixel format: 8-bit palette or 16-bit?)
- [ ] Check whether any inline x86 asm / MMX blitters exist
- [ ] Float usage survey (x87 in game logic?)
- [ ] `tools/x86oracle/` (Unicorn): run one pure function from the exe
- [ ] `re/formats/`: SPR, ANI, CFG (plain + encrypted), SFT, MAP/MPS/NOD/
      EVT, TTD, WZD, FP, TAG, save games
- [x] Display modes decided: fill the screen (scale in the DirectDraw
      present path), see plan.md "Display modes" (2026-10-29)
- [ ] Copy the Mac OS 9 docs reference (`resources/os9docs-master`,
      `MAC_OS9_GAME_DEVELOPMENT.md`) from JA2 PPC locally (git-ignored)

## Phase 1 — Platform layer + host build

- [ ] `retro68/CMakeLists.txt` (C++ game, C platform), SDL2 submodule and
      patches from JA2 PPC
- [ ] Port JA2 shims: win32 files/INI/messages/timers, software DirectDraw,
      SDL input, Sound Manager channels, MSVC rand/qsort
- [ ] `mci_cdaudio.c` from `Music/` + aux volume
- [ ] Screen scaler in the DirectDraw present path (fill 800x600 and
      1024x768 displays from 640x480/800x600; mouse mapped back;
      `display_scale`, `display_mode` options)
- [ ] `jpeg_read` on IJG libjpeg
- [ ] Autotest runner (`mana_autotest.c`), profiler (`mana_prof.c`),
      `tools/host_run.sh`
- [ ] App data folder on the PowerBook: the magicmac FTP root (machine
      `powerbook-g3-mana`, empty since 2026-10-29) must be the folder the
      app reads data from and writes logs to when started via LaunchAPPL;
      check how JA2 PPC resolves this and which Mac folder the root is
- [ ] Reconstruct `Main.cpp`
