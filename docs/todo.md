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
- [ ] FMV on the PowerBook: frame rate (late frames are not converted),
      audio sync, YUV conversion cost (Phase 6 decision: keep native
      decoding or transcode)
- [ ] DirectInput (keyboard/mouse) — the window procedure ignores mouse
      messages, input comes from DirectInput
- [ ] DirectSound (Sound_Init 0x00555F20 ...) on Sound Manager channels.
      Analysed 2026-10-29: the sound module (0x00555060-0x00558DD0, ~45
      functions) reads a sound index from the Sounds folder (sections
      incl. [Randomised], [Optimisation] MaxSimultaneousSounds, [Tuning]
      distances), loads WAVs with mmio, creates a primary buffer (looping
      Play) and secondary buffers per sample; DirectSound slots used:
      DS SetCooperativeLevel(PRIORITY), DSB GetVolume/SetVolume/Play/Stop
      (more in the play functions). Platform: IDirectSound/
      IDirectSoundBuffer COM over Sound Manager channels, dB*100 volume.
- [ ] Main menu with title music: the first screen 0x006348F0 is a boot
      screen (vtable 0x005A5480; Enter 0x00540920 loads heading/body/
      tooltip/yellow fonts (.sft), Buttons/border sprites (.spr), the
      interface, cursor and game systems, then pushes the main menu
      0x00634888, vtable 0x005A4354, Enter 0x0049D140 starts mainTrack).
      Needs .sft/.spr loaders, the dialog framework (base 0x004BEAD0) and
      the menu's draw code; screen vtable: +0 Enter, +4 Leave, +8
      Suspend, +0xC Resume, +0x10 Update, +0x14 OnMessage
- [ ] `jpeg_read` on IJG libjpeg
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
