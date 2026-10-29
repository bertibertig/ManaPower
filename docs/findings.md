# Findings

Facts established by analysis, with date and how they were checked. Newest
section last.

## 2026-10-29 — Initial inventory

### Executable

- `Chaos.exe` (German retail), PE32 i386 GUI, 1,929,252 bytes,
  TimeDateStamp 1998-11-15 16:54:29, linker 6.00 (MSVC 6), Rich header
  present, image base 0x400000, entry 0x57F6AA. SHA-256
  `adeb16e592b5323d1e6bf64e4783d70f1cb94f37cdd14b1bec922026ad6ad702`.
- Sections: `.text` 0x1000 (0x1A1072), `.rdata` 0x1A3000 (0x11882),
  `.data` 0x1B5000 (0x124BF9 virtual, mostly BSS), `.rsrc` 0x2DA000.
- Ghidra 12.1.2 auto-analysis: 6,069 functions, 17 thunks, ~1.35 MB code.
- C++ with the MSVC 6 STL (`std::` RTTI for locale/iostream facets and
  exceptions only; no RTTI for game classes → `/GR-` or no polymorphic
  game classes with RTTI; vtables must be found by constructor analysis).
- Assert/`__FILE__` strings name 19 modules under `c:\Projects\Chaos\`:
  AIspell, alliedface, artifact, BattlEnd, demoscreen, effects, Flatwin,
  game, Grimoire, Intrface, Main, Map, Mapelem, NetLoad, RealmView,
  Scanner, script, speechctrl, SpellBox.
- A Compuware (NuMega) copyright string is linked in — probably a
  BoundsChecker/SmartHeap-style runtime; identify before reconstructing
  the allocator.
- US name in the readme: "Duel: the mage wars" (DirectPlay lobby name).

### Imports (= platform layer surface)

- `jpeg.dll`: `?jpeg_read@@YI_NPADPAXHHHH@Z` = `bool __fastcall
  jpeg_read(char*, void*, int, int, int, int)` (custom wrapper DLL).
- WINMM: `timeGetTime`, `timeGetDevCaps`, `timeSetEvent`, `timeKillEvent`,
  `mciSendCommandA`, `mciGetErrorStringA`, `mmioOpenA/Read/Seek/Descend/
  Ascend` (WAV parsing), `auxGetNumDevs/GetDevCapsA/GetVolume/SetVolume`
  (CD audio volume).
- DDRAW `DirectDrawCreate`; DSOUND by ordinal (`DirectSoundCreate`);
  DirectInput loaded at runtime (`DINPUT.DLL`, `DInputCreate`);
  ole32 `CoCreateInstance` for AMStream (`CLSID_AMMultiMediaStream`,
  "Check you have run regsvr32 amstream.dll") and presumably DirectPlay
  (`DPERR_*` strings, no static DPLAY import).
- KERNEL32: files/find/attributes, `GetPrivateProfile*`/
  `WritePrivateProfileStringA` (the `.cfg` files are INI format),
  `GetDriveTypeA`, `GetDiskFreeSpaceA`, `GetVersionExA`, mutex, heap/
  virtual memory, locale (CRT).
- USER32: window/message loop, cursor, `GetAsyncKeyState`/`GetKeyState`,
  `MapVirtualKeyA`, `MessageBoxA`. GDI32: `StretchDIBits` (windowed mode
  blit), basic pens/rectangles.
- VERSION: `GetFileVersionInfo*` (version check of DirectX?).

### CD, music, video

- `CDROMDrive.cfg` → `CDROMDrive=E:`; the game streams FMV
  (`%sfmv/%s.avi`) and some realm terrain from the CD and plays music via
  MCI `cdaudio` (window class `SJE_CdPlayerClass`).
- CD image (`CD01.cue/.img/.ccd/.sub`, CloneCD): track 1 MODE1 data
  (154,487 sectors, volume "Mana", Virgin Interactive / Mythos Games),
  tracks 2–13 audio, 41 min total (Track02 111.03 s … Track13 43.03 s).
- `game_img/RedbookAudio/TrackNN.flac` = CD track N+1. The FLAC rip is
  read-offset corrected: same samples as the raw image, shifted by 98
  samples (2.2 ms). `extract_cd.py` uses the raw image (what MCI plays
  from this image under CDEmu, so winref and port use identical audio).
- `CFG/music.cfg`: `mainTrack=2`, `realmTrack=4`, `battleEndTrack=13`;
  battle tracks per region (Celtic 3,4,9,10; Greek 5,6,9,10,11; Medieval
  7–12; Law/Chaos `-1` = random CD track).
- FMV: `Intro0.avi` (1:52), `Intro1.avi` (1:02), `Celtic` (0:16), `Greek`
  (0:17), `Medieval` (0:42); all Indeo 4 (IV41) 640x360, 10–16 fps,
  PCM s16le 22,050 Hz stereo.
- CD-only data: `FMV/`, `Realms/*/*/Terrain.ttd` (17 regions), installers
  (DirectX 6, DirectX Media).

### Data (installed tree, 246 MB)

- Extensions by count: jpg 752, evt/nod/mps/map 683 each (map data per
  region), wav 356, cfg 186, spr 181, ani 136, pcx 124, wzd 101 (wizards),
  tag 85, bmp 48, fp 41, cur 20, ttd 17, sft 6 (fonts), wbt 2, dat 2.
- `.spr` starts with `SPR\0`, little-endian header (version check "Incorrect
  Sprite Version" in the exe).
- Text/config: INI-style `.cfg`, German strings in Windows-1252 (e.g.
  `CFG/messages.cfg`). `CFG/Encrypted/*.cfg` hold the game tables (ai,
  creature, spells, effects, …), obfuscated.
- `Nl.cfg` is a profanity filter list obfuscated by adding 10 to each byte
  (`k}}ryvo` → `asshole`); the encrypted CFGs may use a similar scheme
  (to be checked).
- Two UI resolutions: 640x480 and 800x600 (`border640x480`,
  `dlgback 800x600`, `IsHighRes`/`WindowSize` in `CFG/prefs.cfg`).
- The learning AI writes `AI/Experien.dat`.

### Tooling state

- Wine 11.20, CDEmu (daemon + `vhba` loaded), gst-libav (Indeo 4 for
  Wine's winegstreamer), Ghidra 12.1.2 (`/opt/ghidra`), Retro68 GCC 16.1,
  QEMU/DingusPPC images from JA2 PPC (shared read-only).
- PowerBook test access: machine `powerbook-g3-mana` in the local
  classic-mac-hardware `machines.json` (FTP user `magicmac`, own root,
  separate from JA2's `mac` user). Connection test 2026-10-29: FTP login
  ok, root empty, LaunchAPPL port 1984 open.
- REA `binary_overview` on the whole exe hit the client deadline; use
  per-function REA calls and Ghidra headless for whole-binary passes.

## 2026-10-29 — First winref runs (Wine 11.20 + CDEmu)

- Wine 11 asserts in `mmdevapi` (`!status`, mmdevapi_private.h:118) when
  the audio driver is set to "" → winref now always uses winepulse and
  routes to a private null sink `winref_null` unless `WINREF_AUDIO=1`.
- `cdemu device-mapping` columns are DEV, SCSI CD-ROM (`/dev/srN`), SCSI
  generic (`/dev/sgN`).
- Wine's mountmgr deletes a hand-made `d:` link that sits next to a CD
  device. Working setup: fresh `cdemu load`, `udisksctl mount` (udisks
  needs a moment to see the medium; a stale CDEmu slot reports "no
  medium"), then Wine assigns the letter itself (E: here) and
  `CDROMDrive.cfg` is written with it. `dir E:\FMV` under Wine lists the
  CD files.
- CD check, observed with `WINEDEBUG=+mci,+mcicda,+file`: the game reads
  `CDRomDrive.cfg`, opens MCI `cdaudio` with element `"<letter>:"`, sets
  `MCI_FORMAT_TMSF`, asks `MCI_STATUS_LENGTH` and `MCI_STATUS_MODE`, then
  closes. (`MCI_STATUS_MODE` 0x20D is `MCI_MODE_STOP`, not "open".)

## 2026-10-29 — CD check, FMV and video modes (winref working)

### CD check (Chaos.exe 0x0047BDC0, SJE_CdPlayer class, called from
WinMain 0x004D9BF0 and the CD player open 0x0047B320)

1. `GetDriveTypeA(<CDROMDrive letter>)` must be `DRIVE_CDROM` (5).
2. MCI `cdaudio`, time format TMSF, `MCI_STATUS_LENGTH` (whole disc): the
   low byte of the packed MSF result (minutes) must be 75 or 76 (`'K'`,
   `'L'`). The original disc is 75:43:10.
3. One of four FMVs, picked with the game's random generator
   (0x00538800 & 3), must exist on the CD with an exact size: Intro0
   37,825,536, Intro1 21,665,792, Medieval 14,652,416, Greek 5,533,184.
   Pass → returns 1; skipped entirely when the byte at 0x006BECD8 is set.
- On failure the game shows `STR_26` of `CFG/common dialog text.cfg`
  (Abbruch/Wiederholen/Ignorieren; "Ignorieren" = network play only).
- Port consequence: the MCI layer must report the original disc length
  (75:43:10, 13 tracks, the CD's TOC) and the CD-letter paths must map to
  the bundle, so the reconstructed check passes unchanged.
- Wine detail: right after the CDEmu image is mounted, Wine's mountmgr can
  serve a stale TOC (MCI length 1:03:69); a second query is right.
  `tools/wintest/mcicheck.c` (same MCI calls) is run by winref until the
  length is 75–76 min before the game starts.

### Redbook music

- Wine's `mcicda` plays the audio tracks digitally (`IOCTL_CDROM_RAW_READ`
  + DirectSound), so the music comes out of the game's own PulseAudio
  stream (into `winref_null`); CDEmu's analog audio output is not needed.
  The main menu stream was confirmed on the sink monitor (peak 14352);
  which track plays is not yet checked against `music.cfg`.

### FMV

- Wine 11's own DirectShow cannot play the Indeo 4 AVIs: winegstreamer's
  demuxer yields "Unknown video format" (`amt_from_wg_format_video`), the
  AMStream graph fails, and the game silently skips the movie (~16 s black,
  then menu).
- Fix in winref: the DirectX Media 5.2 runtime on the game CD
  (`Dxmedia/Redist/DXMEDIA.EXE`: Quartz.dll, Amstream.dll, Devenum.dll,
  Intel `ir41_32.ax` + `ir41_qc*.dll`), registered with the 32-bit
  `syswow64\regsvr32.exe` and loaded as native
  (`WINEDLLOVERRIDES=quartz,amstream,devenum=n`). The intro then plays
  (640x360 letterboxed in 640x480) after the CD check, before the menu;
  Escape skips it.
- Intro condition in WinMain: bytes 0x006BB391 != 0 and 0x006BB36D == 0
  (written through a settings struct; `PlayFMV=TRUE` in `prefs.cfg`).

### Video modes

- `CFG/prefs.cfg` `[VIDEO] IsHighRes` (read at 0x005364D0) is a boolean:
  FALSE → `SetDisplayMode(640, 480, 16)`, TRUE → `SetDisplayMode(800,
  600, 16)` (seen in `WINEDEBUG=+ddraw`). Multiplayer
  (`DAT_006BEB78 == 2`) forces low-res. Both run under winref.
- The original has no 1024x768 mode; all rendering is 16 bpp.
- `WindowSize` (0–15) is a windowed-mode scale setting, still to analyze.

## 2026-10-29 — Phase 0 analysis: layout, modules, floats, RNG

### Layout of .text (tools/module_map.py, Ghidra export)

| Range | Content |
|---|---|
| 0x00401000–0x0057959F | game code, 2,907 functions (~1.24 MB) |
| 0x005795A0–0x005795BF | import stubs (VERSION, DirectDrawCreate, DSOUND ordinal 1) |
| 0x005795C0–0x0057CC2F | SmartHeap (MicroQuill, sold by Compuware): `operator new` 0x00579640 (394 callers), `delete` 0x00579660 (790); "SmartHeap Library" message box |
| 0x0057CC30–0x00598A0F | MSVC 6 CRT and C++ library (714 functions; `entry` 0x0057F6AA) |
| 0x00598A10– | exception funclets (`Unwind@`/`Catch@`, 2,355; belong to their parents) |

- No VC6 Function ID database ships with Ghidra (VS2012+ only); library
  code is separated by these regions instead.
- Objects are linked alphabetically (the 15 modules with assert
  functions appear in alphabetical order), so the unassigned functions are
  named after their gap: `?Main..Map` = a source file sorting between
  Main.cpp and Map.cpp. Assigned so far: 64 by assert string, 482 by range
  between a module's asserts, 18 by callers; 2,343 by gap.
- Voting by the distance of referenced literals to a module's `__FILE__`
  string did not work (globals shared between objects).

### Instruction survey (objdump over the game range)

- No MMX/SSE/3DNow (one `pfcmpge` is data decoded as code). Blitters are
  plain integer code with `rep movs`/`stos`.
- x87 in 182 functions (~4,500 instructions: fld/fstp/fmul/fadd, 49
  `fsqrt`, 7 `fpatan`, 3 `fsin`), concentrated in `?speechctrl..end` and
  `?start..alliedface` (AI). Float-to-int goes through CRT `__ftol`
  (truncation).
- `rdtsc`/`cpuid` occur in CPU detection/timing code only; `in`/`out`/`cli`
  hits are data inside .text.

### Random number generator (verified)

- R250 (Kirkpatrick-Stoll): state 250 words + read index 0 + tap index
  103; successor table at 0x005C8594 (i + 1 wrapping). Seeding 0x00538770
  fills the table from the end with bits 16..47 of
  `state * 0x41C64E6D + 0x3039` (state = low 32 bits, global 0x006D0B44),
  then sets the 32 diagonal bits. `R250_Next` 0x00538800 xors the two
  entries. Seeded with `timeGetTime()` at start (0x004D5170).
- `retro68/Chaos/Random.cpp` matches the original bit for bit
  (`tools/x86oracle/test_random.py`: 6 seeds, table + 10,000 values).

### Data and runtime observations

- On every start the game rewrites `CFG/ai.cfg`, `chaos.cfg`, `spells.cfg`,
  … (same content) — probably decrypted from `CFG/Encrypted/`.
- The learning AI changes `AI/Brain.dat` (float weights) during play.
- Music verified with `tools/match_track.py` on the null-sink recording:
  main menu Track02 (score 0.989), region screen Track04 (1.000). The
  tutorial battle is silent at its start.
- Intermittent crash under winref: read of a null IDirectDraw pointer
  (0x006D7970, next to the DirectDrawCreate result at 0x006D796C) at
  0x0056F717 (vtable +0x18, CreateSurface), called from 0x004D4FD0. Seen
  twice (once with the GDI renderer, once at 640x480 after skipping the
  intro); a rerun of the same steps works.
