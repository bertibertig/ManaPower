# Todo

Keep this current: tick items off when done, add what you discover.

## Status (2026-10-30)

- Phase 0 done; Phase 1 nearly done (open: input, PowerBook test, autotest/
  profiler); Phase 2 started from the main menu's needs.
- PowerBook (2026-10-30): game data uploaded, the intro plays with sound
  in sync, 15.5 of 16 fps shown (1529 of 1795 frames over the whole
  intro); autotest, screenshots and the profiler work on the Mac
  (tests/autotest/).
- Running on the host build and QEMU 9.2.2 (not yet on the PowerBook):
  WinMain with the original CD check, intro FMVs (Indeo 4, with sound),
  the sound manager, CD music (track 2, looping), DirectDraw with full-
  screen scaling; a stand-in first screen shows a test picture and plays
  a test sound until the boot screen and main menu are reconstructed.
- Verified against the original: R250, 16-bit sprite blitter (both asm
  variants), 8-bit blitters with light tables (C, both asm variants,
  black silhouettes, Sprite_Draw), text drawing (layout, kerning,
  anti-aliasing), jpeg_read
  (against jpeg.dll), Indeo 4 frames (against FFmpeg).
- re/symbols/functions.csv: 81 reconstructed, 14 verified.
- Code: retro68/Chaos (game, 19 files), retro68/Platform (Windows APIs),
  retro68/third_party (sdl2macos9, indeo4, libjpeg). Overview in
  retro68/README.md.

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

Done:

- [x] `retro68/CMakeLists.txt` (C++ game, C platform), SDL2 submodule and
      patches from JA2 PPC, bundle (game + FMV + Music + options.cfg)
- [x] Win32 shims from JA2: files/find/paths (every drive letter = bundle
      root), INI with cache, writing and sections, window class/messages/
      key state, message boxes (logged, default button), timers, COM,
      Global* memory, MultiByteToWideChar, no-DLL LoadLibrary
- [x] `mci_cdaudio.c` from `Music/` + aux volume; `extract_cd.py` writes
      `Music/toc.txt`; host dump (`MANA_MCI_DUMP`) for match_track
- [x] Reconstructed: WinMain, MainWndProc, Main_Shutdown, CdPlayer (all),
      Screen_Push + main loop; partly: Game_LoadConfig, Prefs_Load
- [x] Host build `tools/host_run.sh` (`MANA_HOST_SECONDS`, `_SHOT`,
      `_SHOT_AT`, `_ESCAPE_AT`, `MANA_MCI_DUMP`); QEMU 9.2.2 runs
- [x] Software DirectDraw (Platform/ddraw.cpp, COM vtables), DDraw
      wrapper core and Main_InitDirectDraw; present with nearest scaler
      (display_scale=fill|center|window), mouse mapped back, menu bar
      hidden
- [x] FMV: AMStream + AVI + FFmpeg Indeo 4 + movie PCM; Movie_Play
      reconstructed; intro plays on host and QEMU
- [x] DirectSound platform (dsound.cpp, mmio.c) and the sound manager
      core (Sound.cpp: init, level loading, cache, play, volume,
      shutdown; WaveFile.cpp, File.cpp, Strings.cpp)
- [x] `jpeg_read` (Platform/jpeg.c) on libjpeg-turbo 2.1.1 C decoder:
      bit-identical to the original jpeg.dll for the menu background and
      30 random game JPEGs (tools/wintest/jpegcheck.c under Wine)

Open:

- [x] PowerBook setup: LaunchAPPLServer copy in the magicmac root (the app
      runs where the server lives), data via tools/upload_bundle.py
- [ ] PowerBook test of the rest: CD music and sound effects on the
      stand-in screen, Intro1, full-screen scaling (display_mode=native)
- [ ] DirectInput (keyboard/mouse): the window procedure ignores mouse
      messages, input comes from DirectInput (DInputCreate at runtime)
- [x] Autotest runner (Platform/mana_autotest.c), profiler
      (Platform/mana_prof.c, -DMANA_PROFILE=ON), screenshots of the game
      surface; options.cfg autotest/profile_frames/profile_label/
      display_mode
- [ ] Autotest screen checks (expect/waitfor) once screens exist;
      profile_uncapped/skip_intros/show_fps from the mana-profile skill
- [x] Intro speed (2026-10-30, PowerBook): 15.5 fps shown in the 40 s
      profile (tests/autotest/intro-perf.txt), 1529/1795 frames over the
      whole intro. Per shown frame now: Indeo bands ~23 ms (every frame),
      Haar recomposition + YUV->RGB 22 ms, present 7 ms (CopyBits only),
      no copies left. Possible next: faster Haar+YUV row kernel (combined
      tables), the bands decode itself (ivi_decode_blocks, transforms)
- [ ] Stalls in the first ~10 s of the intro: other processes (Finder
      after the display switch) take 100-170 ms/s inside WaitNextEvent.
      Calling it less often (every 6 ticks) made it worse (longer slices);
      maybe switch the display earlier or let the Finder settle first
- [ ] DDraw wrapper rest: queued blits (0x00570560-0x00570BC0,
      0x005710C0, 0x00571150), image loaders (0x00570E10-0x00570FE0),
      0x00571240; GetDC/ReleaseDC if the game draws GDI text
- [ ] Sound manager rest: positional/game functions 0x00555060-
      0x00555E10, 0x00557D00-0x00558DD0, 0x00559680-0x00559CD0 (with
      their callers)
- [x] `display_mode=switch` (Display Manager, 640x480 thousands, old mode
      restored on exit; default in options.cfg since it halves present)
- [ ] display_mode=switch when the game changes to 800x600; smoothing
      filter option for native; the Control Strip is hidden in full
      screen (check that the white bar the user saw is gone)
- [ ] Hide the Mac arrow cursor in full screen (still visible in QEMU)
- [ ] HFS 31-character limit: map long game file names (sounds,
      interface pictures, `screen (Battle End - Victory).cfg`); the
      emulator deploy skips them for now
- [ ] Encrypted CFG decoder (CfgFile 0x004981A0, 0x00498380,
      0x00498410, 0x00498720): WinMain decrypts on every start; until
      then the bundle's plain cfgs are used
- [ ] Rest of Game_LoadConfig (chaos.cfg) and Prefs_Load (NETGAME,
      TOOLTIP), command line parser, frame limiter (0x004D4D40),
      Cpu_Detect (chooses the asm blitter variants)
- [ ] Remove the stand-in first screen (test picture, test sound 804)
      from Unported.cpp once the boot screen exists

## Phase 2 — Data and rendering core (started for the main menu)

Goal now: the boot screen (0x006348F0) and the main menu (0x00634888)
with its title music, identical to winref.

Done:

- [x] SPR loader + RGB555 conversion; 16-bit sprite blitter (asm
      0x00579156 and twin 0x00578D88) x86-verified
      (tools/x86oracle/test_sprite_blit.py); re/formats/spr.md
- [x] SFT fonts: loader, kerning, text layout (wrap, align, vcentre),
      anti-aliased glyph blitter; x86-verified (tools/x86oracle/
      test_font.py); re/formats/sft.md; palette levels (0x00568130,
      dark levels not yet oracle-checked)
- [x] Text_Get (STR_%02d of a language file)

Next, in order:

- [x] Light tables of paletted sprites (Sprite_BuildEffects effect 0,
      Palette_BuildLevels) and the 8-bit blitters (0x00564A80, asm
      0x00576882/0x005772EA, black 0x00577747, Sprite_Draw 0x00565050);
      x86-verified (tools/x86oracle/test_sprite_blit8.py)
- [ ] Reducer effects 1-9 (0x00568770 ... 0x0056D800, cfg\tables.cfg
      STONE/METAL/REDTINT ...; stub Palette_BuildEffect) and the
      three-part Sprite_Draw (0x00565630/0x005651D0/0x00565B30, stub
      Sprite_DrawParts): needed by creatures, not by the menus
- [ ] Cpu_Detect's other blitter pointers 0x0066671C/0x00666718
      (asm 0x00577C17/0x00578974, PPro 0x0057810E/0x00578560)
- [ ] Cursor (0x00499950, cursors.spr/.ani, paletted)
- [ ] Interface framework: screen cfg reader (Interface/<screen>/screen
      (<name>).cfg: [GLOBALS] BackgroundFile, [TEXTBUTTON_n] Font/Rect1/
      Rect2/Text, [TEXT_n]), dialog base (0x004BEAD0), interface init
      0x004C61B0/0x004C8990/0x004CB890/0x004CEAC0
- [ ] Boot screen (BootScreen_Enter 0x00540920: 92 functions; besides
      fonts/sprites/interface: 0x00493910, data loader 0x004F27D0,
      0x005376C0) and main menu (vtable 0x005A4354, Enter 0x0049D140
      starts music.cfg mainTrack)
- [ ] compare_screens against .winref-out/ref/640-main.png

Background (2026-10-29 measurement, functions.jsonl re-exported with the
vtable methods): BootScreen_Enter reaches 92 functions (57 KB x86), the
main menu's 16 methods 66 (20 KB). Screen vtable: +0 Enter, +4 Leave,
+8 Suspend, +0xC Resume, +0x10 Update, +0x14 OnMessage.
