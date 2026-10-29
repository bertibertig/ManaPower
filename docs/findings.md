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
  closes. With the earlier (broken) D: mapping, mode was `0x20D`
  (`MCI_MODE_OPEN`) and the dialog "Bitte legen Sie die CD ein …"
  (Abbruch/Wiederholen/Ignorieren; otherwise network play only) appeared.
- **Open:** with E: mounted correctly the same dialog still appears. Next:
  re-trace with `+mci,+mcicda,+cdrom` on E: (mode/TOC values Wine returns
  from the CDEmu device) and find the check in Ghidra (xrefs to
  `mciSendCommandA` near the `CDRomDrive.cfg` string) to see which value
  fails.
