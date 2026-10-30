# Plan

## Goal

"Mana – Der Weg der schwarzen Macht" (Mythos Games / Virgin Interactive,
1998; English: "Magic & Mayhem", US: "Duel: The Mage Wars") as a native
PowerPC application for Mac OS 8.6–9.2.2 that looks and plays exactly like
the Windows game. **German first, English second.** Reference: the German
retail CD (`Chaos.exe`, 15 Nov 1998) running under Wine with the `winref`
skill.

Minimum hardware (same as JA2 PPC, to be confirmed by measurement): PowerPC
604/120 (or 603e ≥160 MHz with L2), 64 MB RAM, 800x600 at thousands of
colors. Acceptance machine: PowerBook G3 Lombard (333 MHz, Mac OS 9.2.2).
Emulators (QEMU 9.2.2, DingusPPC 8.6) only for smoke tests and the 8.6
check before releases. The original asked for a Pentium 166 with 32 MB and
DirectX 6.

## Can the JA2 approach be reused?

JA2 PPC compiles the **original sources** on a Mac reimplementation of the
platform they were written against (Win32, DirectDraw, Miles, Smacker).
Original code stays untouched apart from `#ifdef` guards; only the layer
below it is new.

For Mana there is **no source code**, so that approach splits in two:

| Part | Reusable from JA2? |
|---|---|
| Platform layer (what the exe imports: Win32 subset, DirectDraw, DirectSound, DirectInput, WinMM timers, MCI `cdaudio`, `mmio`, INI files, AMStream video) | **Yes, mostly.** Same idea: emulate the Windows APIs below the game code instead of rewriting callers. JA2's `sgp_win32*.c`, `sgp_ddraw.c` (software DirectDraw with flip chain + dirty rects), `sgp_sdl.c` (input with Windows VK codes, present), Sound Manager channel code, MSVC `rand()`/`qsort()`, autotest, profiler, host build and all test tooling carry over with little change. |
| Game layer | **No source to copy.** It has to be reconstructed from `Chaos.exe`: ~6,070 functions, ~1.35 MB of x86 code (Ghidra), MSVC 6 C++ (linker 6.00, STL `std::` in use, no game RTTI). |

Options for the game layer:

1. **Decompilation into reconstructed C++ (recommended, "Variante D").**
   Ghidra + REA turn each function into hand-written C++ that follows the
   original control flow, organized in the original modules (19 `.cpp`
   names are known from assert strings). Compiled natively with Retro68
   g++ on the ported platform layer — the JA2 model with "original source"
   replaced by "reconstructed source". Native speed, byte order handled at
   load sites, maintainable. Cost: the largest part of the project.
2. **Static recompilation x86 → C (as in Amped2-Recomp/xboxrecomp).** Fast
   to get a running whole-program, and PPC's byte-reversed loads
   (`lwbrx`/`stwbrx`) would make a little-endian memory image cheap.
   Against it: lifted code is 2–5x slower than native (the original
   already needs a P166; a 604/120 cannot make up for that), x87 80-bit
   float semantics, no fixed address space on Mac OS 9, and the result is
   not maintainable code. **Not the port path**, but evaluated in Phase 0
   as a test oracle (see `tools/x86oracle/`).

Decision: **Variante D**, with the x86 oracle for function-level
differential tests. Re-evaluate only if Phase 3 shows the reconstruction
rate is far below plan.

## Architecture

```
retro68/
  Chaos/            reconstructed game code, one file per original module
                    (Main.cpp, game.cpp, Map.cpp, Mapelem.cpp, Intrface.cpp,
                    Flatwin.cpp, Grimoire.cpp, SpellBox.cpp, Scanner.cpp,
                    RealmView.cpp, BattlEnd.cpp, effects.cpp, artifact.cpp,
                    AIspell.cpp, alliedface.cpp, script.cpp,
                    speechctrl.cpp, NetLoad.cpp, demoscreen.cpp, plus
                    inferred modules named "(inferred)" in functions.csv)
  Platform/         Windows API layer for Mac OS 9 (from JA2's SGP shims):
    win32_*.c         files, find, INI (GetPrivateProfile*), messages,
                      timers (timeSetEvent -> Time Manager), GetDriveType
    ddraw.c           software DirectDraw (pixel format as the game asks)
    dsound.c          DirectSound buffers -> Sound Manager channels
    dinput.c          DirectInput -> SDL events
    mci_cdaudio.c     MCI "cdaudio" -> Redbook tracks from Music/ folder
    amstream.c        AMStream/DirectShow FMV -> native Indeo 4 decoder
    jpeg.c            jpeg.dll's jpeg_read() on IJG libjpeg
    dplay.c           DirectPlay stub (multiplayer later, Phase 10)
    sdl.c             the only file using SDL
  third_party/      sdl2macos9 (submodule), libjpeg, indeo4 decoder
re/
  symbols/          functions.csv, types.h (tracked ground truth)
  formats/          data format notes
  scripts/          Ghidra scripts
  ghidra/           Ghidra project (git-ignored)
tools/              winref.sh, extract_cd.py, os9-emu.sh, machw.py, ...
```

Rules (details in AGENTS.md):

- Game code calls the same Windows APIs it called on Windows; the
  platform layer provides them. No game logic in `Platform/`.
- Every little-endian on-disk format is read field by field with explicit
  byte swapping; save games stay compatible with Windows saves.
- Exact reproduction: MSVC `rand()`, MSVC `qsort()` order, integer
  truncation and x87 evaluation order where results depend on them.
- `game_files/`, `game_img/` and everything extracted from them never
  enter the repository (`.gitignore` + `tools/hooks/pre-commit`).

## CD check and Redbook music from a folder

On Windows the game reads `CDROMDrive.cfg` (`CDROMDrive=E:`), checks the
drive (`GetDriveTypeA`, files on the CD) and plays its music with MCI
`cdaudio` (`mciSendCommandA`, volume via `auxSetVolume`). Track numbers come
from `CFG/music.cfg` (`mainTrack=2`, `realmTrack=4`, `battleEndTrack=13`,
battle tracks per region, `-1` = random CD track). The CD holds 1 data
track and 12 audio tracks (CD tracks 2–13, 41 min).

Port:

1. `tools/extract_cd.py` cuts the audio tracks out of the raw image
   (bit-identical to what MCI plays) into `Music/Track02.aiff …
   Track13.aiff` (16-bit big-endian PCM, 44.1 kHz stereo; optional IMA4
   AIFF-C at a quarter of the size) and the data track (FMV, terrain)
   into files. These are bundled beside the app, never committed.
2. `Platform/mci_cdaudio.c` implements the MCI commands the game uses
   (open/set time format TMSF/status number of tracks, length, position/
   play from–to/stop/pause/notify `MM_MCINOTIFY`/close) on a streaming
   Sound Manager channel (double-buffered `SndPlayDoubleBuffer` or
   `SndStartFilePlay`), reading from the `Music/` folder. Track lengths
   and positions are reported in the CD's frame units, so "random track"
   and end-of-track notifications behave as on Windows.
3. `auxGetNumDevs`/`auxGetDevCaps`/`auxSet/GetVolume` (CD audio volume)
   map to that channel's volume.
4. The CD check is satisfied by the platform layer (no CD needed):
   `GetDriveTypeA` on the configured letter reports `DRIVE_CDROM` and the
   paths below it map to the bundle folder. The game code itself stays as
   reconstructed (no patched-out check), so behavior matches when files
   are missing.
5. Optional later: if `Music/` is missing, play from a real Mana CD in the
   Mac's drive via the Apple CD-ROM driver's audio calls.

## FMV

Five AVIs on the CD (`FMV/Intro0`, `Intro1`, `Celtic`, `Greek`,
`Medieval`): Indeo Video 4 (IV41) 640x360, 10–16 fps, PCM 22 kHz stereo,
played through DirectShow AMStream into a DirectDraw surface. Plan: port
FFmpeg's Indeo 4 decoder (LGPL, C) to `third_party/` and drive it from
`Platform/amstream.c`; check output against `ffmpeg -f rawvideo` on the
host as JA2 did with Smacker. If it is too slow on the 604/120 target,
fall back to an offline transcode in `extract_cd.py` (decision after
measuring on the PowerBook, Phase 6).

## Display modes

The original renders at 640x480 or 800x600 in 16 bpp (`IsHighRes`).
Requirement (2026-10-29): the port supports 800x600 and 1024x768 Mac
displays. Decision (2026-10-29): **the game picture fills the screen.**

The game keeps its two original modes unchanged internally (same layout,
same 16-bit back buffer, same pixels as Windows); only the present step of
the platform layer's DirectDraw (`Flip`/primary `Blt`) scales the finished
frame to the Mac screen. All modes are 4:3, so scaling keeps the aspect:

| Game mode | 800x600 display | 1024x768 display |
|---|---|---|
| 640x480 | scaled x1.25 | scaled x1.6 |
| 800x600 | 1:1 | scaled x1.28 |

- Scaler in `Platform/ddraw.c` (present path): precomputed column/row
  tables, nearest neighbour as the fast default; a smoothing filter
  (bilinear on RGB555) as an `options.cfg` setting once measured on the
  PowerBook. Mouse coordinates are mapped back through the same tables
  (game logic always sees 640x480/800x600 coordinates).
- Dirty rectangles stay in game coordinates and are scaled outward
  (rounded to cover all touched screen pixels) before presenting, so the
  JA2-style partial present keeps working.
- `options.cfg` `display_scale=fill|center` (`center` = 1:1 with black
  border) and `display_mode=native|switch` (switch the Mac display to the
  game's size via the Display Manager where the monitor offers it; LCDs
  stay native by default).
- Comparison with Windows (`compare_screens.py`) uses the unscaled back
  buffer, which autotest `shot` saves; the scaled screen is checked
  visually only.
- Performance: scaling 800x600 → 1024x768 writes the whole 1.5 MB screen
  on a full refresh; measure in Phase 8 (`mana-profile`, zone `blit`).

## Phases

| Phase | Content | Exit criterion |
|---|---|---|
| 0 | **Foundations** — **done 2026-10-29** (open items carried over in todo.md). Repo, skills, MCPs. Bring up `winref` (Wine + CDEmu: CD check, music, FMV, 640/800 modes) and record reference screenshots. Ghidra project + REA; identify library code (CRT, STL, DirectX GUIDs) and drop it from the work list; module map from assert strings and link order; `re/symbols/functions.csv` seeded. x86 oracle (Unicorn harness) for pure functions. Data formats inventory (`re/formats/`). | winref runs the German game with music and intro; module map covers all non-library functions; oracle runs one function |
| 1 | **Platform layer + host build** — **done 2026-10-30** (exit check on the PowerBook with tests/autotest/phase1.txt; open rest in todo.md). Port JA2's shims to the API surface of `Chaos.exe` (imports listed in docs/findings.md): files/INI/timers/messages, software DirectDraw, input, Sound Manager, MCI cdaudio from `Music/`, jpeg_read on libjpeg, autotest runner, profiler. 32-bit Linux host build of the same sources. Reconstruct `Main.cpp` (WinMain, window, init, main loop). | Empty main loop runs on the PowerBook and host; music track 2 plays from `Music/` through the MCI layer |
| 2 | **Data and rendering core** — started for the main menu (sprites, fonts, JPEG done and verified). Config parser (`.cfg`, encrypted CFG), sprite/animation (`.spr`, `.ani`), fonts (`.sft`), PCX/BMP/TGA/JPEG loaders, blitters (incl. any x86 asm, ported following its control flow), palette/pixel format. | Main menu identical to winref (compare_screens) |
| 3 | **Front end.** All interface screens under `Interface/` (main menu, single player, quick battle setup, load/save, options, character screen, high scores, experience, battle end), `Flatwin.cpp`/`Intrface.cpp`, speech box (`speechctrl.cpp`), sound effects. | Every front-end screen identical to winref; navigation scripted in `tests/autotest/` |
| 4 | **Realm map.** `RealmView.cpp`, regions, `Realms/*/…Script*.cfg` (`script.cpp`), artifacts, campaign progression, Grimoire/SpellBox. | Celtic campaign map playable to the first battle |
| 5 | **Battle.** `Map.cpp`/`Mapelem.cpp` (map, terrain `.ttd`, `.map/.mps/.nod/.evt`), creatures, pathfinding, spells and effects (`effects.cpp`), `Scanner.cpp` (minimap), AI (`AIspell.cpp`, `AI/Brain.dat`, learning `Experien.dat`), battle end. Determinism checks against the oracle (RNG, AI decisions). | Tutorial and first Celtic battles play identically (same seed → same AI moves where the original is deterministic) |
| 6 | **FMV + audio complete.** Indeo 4 decoder, intro and realm movies, all sound paths, music behavior (`music.cfg` incl. random tracks). Measure on the PowerBook. | Intro plays in sync on the PowerBook |
| 7 | **Save games and full campaign.** Save/load compatible with Windows saves (`Save/`), all three realms (Celtic, Greek, Medieval), end game. | Campaign completed on the Mac; a Windows save loads |
| 8 | **Performance** for the 604/120 target (dirty rects, decode hot paths). DingusPPC 8.6 check. | Busy time per frame within budget (mana-profile) |
| 9 | **English release** ("Magic & Mayhem"): diff the English `Chaos.exe` against the German one (Ghidra version tracking), language-specific data and any code differences behind `MANA_LANGUAGE`. | English build passes the same autotests |
| 10 | **Optional: multiplayer** (DirectPlay: Mac↔Mac over Open Transport TCP; Windows interop only if the DirectPlay wire protocol turns out feasible). | — |

## Testing

Same three levels as JA2 PPC:

1. **Function level:** reconstructed function vs. original x86 bytes in
   the Unicorn oracle (identical outputs for recorded/random inputs).
2. **Screen/flow level:** `winref` (original under Wine, private Xvfb) vs.
   host build vs. Mac build, same scripted clicks
   (`tests/autotest/*.txt`), `tools/compare_screens.py` for pixels.
3. **Hardware acceptance:** PowerBook G3 via the `classic-mac-hardware`
   MCP (`mac-hw-test`, `machw.py autotest`, Cam Link capture). QEMU/
   DingusPPC (`os9-emu`) only when the Mac is off, and 8.6 before releases.

## Risks

- **Size of the reconstruction** (~6k functions, minus library code). The
  module map and the oracle keep it measurable; `functions.csv` status
  counts are the progress metric.
- **Float determinism** (x87 vs. PPC doubles) in AI, movement and
  spell effects: find float hot spots early (Phase 0) and reproduce
  precision where results feed back into game state.
- **Indeo 4 decode speed** on the 604/120.
- **Wine fidelity** of the reference (DirectDraw palette/16-bit modes,
  AMStream): where Wine and real Windows could differ, cross-check with a
  Windows 98 VM (86Box/QEMU) before treating a difference as a port bug.
- **Copyright:** no game code or data in the repo. Reconstructed source is
  original work derived by RE for interoperability; it must not contain
  copied data tables beyond what is needed — large tables are loaded from
  the user's own `Chaos.exe` at build time instead (decision per table).
