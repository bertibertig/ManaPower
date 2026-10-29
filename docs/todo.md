# Todo

Keep this current: tick items off when done, add what you discover.

## Phase 0 — Foundations (done 2026-10-29)

- [x] Repo, `.gitignore` + pre-commit guard against game data, `local.env`
- [x] Skills: mana-build, mana-re, winref, os9-emu, mac-hw-test,
      mana-profile; MCP `classic-mac-hardware` (`.mcp.json`)
- [x] `tools/extract_cd.py`: data track + Redbook tracks as AIFF
- [x] Ghidra project imported (`tools/ghidra_headless.sh import`)
- [x] winref: CD check, music, FMV, 640x480 and 800x600 work under Wine +
      CDEmu; `tools/play.sh` for playing in the foreground
- [x] CD check located and understood (0x0047BDC0)
- [x] Music: main menu = track 2, region screen = track 4, as `music.cfg`
      says (`tools/match_track.py`, scores 0.99/1.00)
- [x] Reference screenshots (main menu, quick battle attempt, region
      screen, tutorial battle; 640x480 and 800x600) in `.winref-out/ref/`
      (local only)
- [x] Library code separated by region: import stubs, SmartHeap, MSVC 6
      CRT/C++ library, EH funclets (`tools/module_map.py`)
- [x] Module map seeded: all 2,907 game functions in `functions.csv` with
      a module (assert, range, calls) or their alphabetical gap
- [x] Instruction survey: no MMX/SSE; x87 in 182 functions; `rdtsc`/
      `cpuid` only for CPU detection/timing
- [x] `tools/x86oracle/` (Unicorn) + first verified reconstruction:
      R250 random generator (`retro68/Chaos/Random.cpp`)
- [x] `re/formats/README.md`: inventory of all data formats
- [x] Mac OS 9 docs linked locally from JA2 PPC (git-ignored)

## Open from Phase 0 (carried over)

- [ ] Intermittent crash of the original under winref: null IDirectDraw
      pointer (0x006D7970) read at 0x0056F717, called from 0x004D4FD0;
      seen twice, once right after skipping the intro. Find the cause
      before relying on unattended runs
- [ ] Battle music: the tutorial battle starts silent; check a regular
      battle against `[BATTLE_TRACKS]`
- [ ] Unknown modules: name the gap modules (`?start..alliedface` holds
      AIspell.cpp and more, `?artifact..effects` BattlEnd.cpp,
      demoscreen.cpp and CdPlayer, `?speechctrl..end` SpellBox.CPP)
- [ ] Encrypted CFGs: algorithm, and whether the game reads them or the
      plain copies (it rewrites the plain ones on every start)
- [ ] `.map` files: compression/encryption (entropy 8.0)
- [ ] `AI/Brain.dat`/`Experien.dat`: learning AI with float weights; float
      exactness plan before Phase 5
- [ ] Main loop/screen state machine: WinMain (0x004D9BF0) found; map the
      screens when reconstructing Main.cpp (Phase 1)
- [ ] Gamescope demo: the intro under the GDI renderer was black (now
      OpenGL); keep an eye on it

## Phase 1 — Platform layer + host build

- [x] `retro68/CMakeLists.txt` (C++ game, C platform), SDL2 submodule and
      patches from JA2 PPC, bundle (game + FMV + Music + options.cfg)
- [x] Win32 shims from JA2: files/find/paths (every drive letter = bundle
      root), INI with cache and writing, window class/messages/key state,
      message boxes (logged, default button), timers, COM stubs
- [x] `mci_cdaudio.c` from `Music/` + aux volume; `extract_cd.py` writes
      `Music/toc.txt`; host dump (`MANA_MCI_DUMP`) for match_track
- [x] Reconstructed: WinMain, MainWndProc, Main_Shutdown, CdPlayer (all),
      Screen_Push + main loop; partly: Game_LoadConfig, Prefs_Load
- [x] Host build `tools/host_run.sh`; QEMU 9.2.2 smoke test (window, CD
      check, main loop)
- [ ] Music audible on real hardware: PowerBook test (QEMU log: see
      2026-10-29 findings); `mac-hw-test`
- [x] Software DirectDraw (Platform/ddraw.cpp, COM vtables), DDraw
      wrapper core and Main_InitDirectDraw; present with nearest scaler
      (display_scale=fill|center|window), mouse mapped back; QEMU shows
      the stand-in test picture full screen
- [ ] DDraw wrapper rest: queued blits (0x00570560-0x00570BC0,
      0x005710C0, 0x00571150), image loaders (0x00570E10-0x00570FE0),
      0x00571240; GetDC/ReleaseDC if the game draws GDI text
- [ ] `display_mode=switch` (Display Manager), smoothing filter option;
      measure the 1024x768 present on the PowerBook (Phase 8)
- [ ] Hide the Mac arrow cursor in full screen (still visible in QEMU)
- [ ] Remove the test picture from the first-screen stand-in once real
      screens draw
- [x] FMV: AMStream + AVI + FFmpeg Indeo 4 + movie PCM; Movie_Play
      reconstructed; intro plays on host and QEMU
- [ ] FMV on the PowerBook: frame rate, audio sync, decode and YUV cost
      (Phase 6 decision: keep native decoding or transcode). QEMU
      2026-10-29: Indeo 4 decode alone ~70 ms/frame (16 fps needs 62.5),
      461 of 1795 frames shown, video 15 s behind the audio at the end;
      if the G3 is too slow too: skip to key frames or transcode
- [ ] DirectInput (keyboard/mouse) — the window procedure ignores mouse
      messages, input comes from DirectInput
- [x] DirectSound platform (dsound.cpp, mmio.c) and the sound manager
      core (Sound.cpp: init, level loading, cache, play, volume,
      shutdown; WaveFile.cpp, File.cpp, Strings.cpp). Host and QEMU play
      the stand-in's test sound
- [ ] Sound manager rest: positional/game functions 0x00555060-
      0x00555E10, 0x00557D00-0x00558DD0, 0x00559680-0x00559CD0 (with
      their callers); remove the stand-in's test sound
- [ ] Sound on the PowerBook: audible, channel count, latency
- [ ] Main menu with title music: the first screen 0x006348F0 is a boot
      screen (vtable 0x005A5480; Enter 0x00540920 loads heading/body/
      tooltip/yellow fonts (.sft), Buttons/border sprites (.spr), the
      interface, cursor and game systems, then pushes the main menu
      0x00634888, vtable 0x005A4354, Enter 0x0049D140 starts mainTrack).
      Needs .sft/.spr loaders, the dialog framework (base 0x004BEAD0) and
      the menu's draw code; screen vtable: +0 Enter, +4 Leave, +8
      Suspend, +0xC Resume, +0x10 Update, +0x14 OnMessage.
      Measured 2026-10-29 (functions.jsonl re-exported with the vtable
      methods): BootScreen_Enter reaches 92 functions (57 KB x86), the
      main menu's 16 methods 66 (20 KB); largest subtrees: Sprite_Load
      0x00564110 (20 functions, 22 KB: effect palettes from
      cfg\tables.cfg), interface/dialog init 0x004C61B0/0x004C8990/
      0x004CB890/0x004CEAC0 (~24 KB each, shared), 0x00493910 (26 KB),
      0x004F27D0 (8.5 KB data loader), 0x005376C0, cursor 0x00499950.
      The menu is data-driven: Interface/MainScreen/screen (MainMenu).cfg
      ([GLOBALS] BackgroundFile="Main Menu" -> 640x480/"Main Menu
      640-480.JPG" via jpeg_read, [TEXTBUTTON_n] Font/Rect1/Rect2/Text =
      STR id, [TEXT_1] version). Menu sprites (Buttons, border, CheckBox)
      are 16-bit without palettes; cursors.spr has one palette.
      Done: jpeg_read (bit-identical), SPR loader + 16-bit blitter
      (x86-verified). Next: fonts (re/formats/sft.md; glyphs are 8-bit
      paletted frames: needs the palette/effect builders 0x00568130 and
      0x005643E0 (cfg\tables.cfg) and the 8-bit blitters 0x00564A80,
      asm 0x00576882/0x005772EA via DAT_006A1AE4), text drawing
      0x0049C300, cursor (cursors.spr, paletted), interface cfg + dialog
      framework, boot screen, main menu
- [x] `jpeg_read` (Platform/jpeg.c) on libjpeg-turbo 2.1.1 C decoder:
      bit-identical to the original jpeg.dll for the menu background and
      30 random game JPEGs (tools/wintest/jpegcheck.c under Wine)
- [ ] Autotest runner, profiler (`mana_prof.c`), options.cfg reader
- [ ] HFS 31-character limit: map long game file names (sounds,
      interface pictures, `screen (Battle End - Victory).cfg`); the
      emulator deploy skips them for now
- [ ] Encrypted CFG decoder (CfgFile 0x00497F30-0x00498720) — WinMain
      decrypts on every start; until then the bundle's plain cfgs are used
- [ ] Rest of Game_LoadConfig (chaos.cfg) and Prefs_Load (NETGAME,
      TOOLTIP), command line parser, frame limiter, string table
      (Text_Get 0x0056F170)
- [ ] First screen 0x006348F0: replace the stand-in in Unported.cpp
- [ ] App data folder on the PowerBook: the magicmac FTP root (machine
      `powerbook-g3-mana`, empty since 2026-10-29) must be the folder the
      app reads data from and writes logs to when started via LaunchAPPL;
      check how JA2 PPC resolves this and which Mac folder the root is
