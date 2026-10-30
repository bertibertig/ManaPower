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

## 2026-10-29 — Phase 1 start: WinMain, CD player, main loop

### Start-up sequence (WinMain 0x004D9BF0)

1. SmartHeap error handler; for every `Cfg/Encrypted/*.cfg` the CfgFile
   class (0x00497F30 open, 0x004981A0 size with a checksum over a 0x14-byte
   header, 0x00498380 decode via 0x00498410) writes the plain copy to
   `cfg/`; Main_Shutdown (0x004DA8A0) deletes each plain copy again if it
   still equals the decoded data. So the plain CFGs are temporary; the
   encrypted ones are the source.
2. Command line (0x004D9310), mutex, `QueryCancelAutoPlay`, CoInitialize,
   Game_LoadConfig (0x004D5170: CDRomDrive.cfg, `cfg\Install Type.cfg`,
   ~160 keys of `cfg\chaos.cfg`), CPU detection, prefs (0x005364D0, object
   at 0x006BB370, packed: +0x0D IsHighRes, +0x21 PlayFMV, +0x39
   SoundEnabled, +0x3D CDMusicEnabled, +0x41 MusicVolume default 9, +0x45
   SFXVolume default -250).
3. Window class "CHAOS", title "_chaos_", 640x480 or 800x600; fullscreen
   style 0x92080008, windowed 0x12CA0000 (needs 16-bit desktop).
4. CD check with Abort/Retry/Ignore (Ignore = no-CD mode), DirectSound
   ("Sounds"), DirectX version >= 0x600, AMStream, disk size (the original
   multiplies the *total* clusters: >= 50 MB disk), CD player open +
   volume, DirectDraw (0x004D4FD0), AMStream video, intro FMVs
   (`%sfmv/intro0.avi`, then intro1 if the first was not skipped; offset
   (0,60) or (80,120) in high-res), spells/objects/ai/chatmessage cfgs.
5. `Screen_Push(0x006348F0)` and the message loop 0x005406E0: PeekMessage/
   GetMessage, MM_MCINOTIFY -> CdPlayer_OnNotify, frame limiter
   0x004D4D40 and `screen->Update()` (vtable +0x10) while active
   (WM_ACTIVATEAPP). Screens form a stack of up to 15 (0x006D1548).
- Window procedure 0x004DABD0: key messages and WM_CHAR go to the top
  screen (vtable +0x14); Alt+Q (scan code 0x10) quits; mouse messages only
  update the cursor (input is DirectInput otherwise).

### CD player (0x006344E8, 0x0047B240-0x0047BDC0)

- Playlist of up to 99 CD track numbers, copied when playing; plays
  `from T to T+1` in TMSF with MCI_NOTIFY, the last disc track from T only;
  on MCI_NOTIFY_SUCCESSFUL the next entry, looping if requested. Volume
  0-15 on every aux CD device (`level * 0x11111111`); 0 stops and disables
  playing; Stop(fade) lowers the volume one step per (1000/level)/2 ms.
- `Game_UpdateMusic` (0x00465F20) feeds the playlist from music.cfg.

### Port results

- Host build (tools/host_run.sh) and QEMU 9.2.2 run WinMain to the main
  loop with the reconstructed CD check passing on the bundle (FMV sizes,
  MCI length 75:43:10 from Music/toc.txt). Host: track 2 identified in
  the played audio (match_track score 1.000), its end after 111.03 s
  posts MM_MCINOTIFY and the playlist restarts.
- HFS file names are limited to 31 characters; the game has files with
  longer names (sounds, interface pictures, `screen (Battle End -
  Victory).cfg`). The platform layer needs a name mapping (Phase 2).

## 2026-10-29 — DirectDraw (Phase 1)

- The game uses DirectDraw only through its wrapper module (0x0056F310-
  0x00571240): IDirectDraw + QI IDirectDraw2 (and IDirectDraw4, only
  released), IDirectDrawSurface + QI IDirectDrawSurface2 (GUID 57805885…),
  clipper (windowed) and a grey palette (8-bit desktops only). Vtable slots
  used: DD 0x10/0x14/0x18/0x4C/0x50/0x54; surface 0x14 Blt, 0x1C BltFast,
  0x34 GetBltStatus, 0x40 GetColorKey, 0x44 GetDC, 0x54 GetPixelFormat,
  0x58 GetSurfaceDesc, 0x64 Lock, 0x6C Restore, 0x70 SetClipper, 0x74
  SetColorKey, 0x7C SetPalette, 0x80 Unlock, 0x94/0x98 PageLock/Unlock.
  No Flip: the frame is blitted from the back buffer (0x00681688,
  system memory) to the primary (0x00681C88).
- Full screen: SetCooperativeLevel(EXCLUSIVE|FULLSCREEN), SetDisplayMode
  (640x480 or 800x600, 16 bpp). The pixel format decides RGB555/565
  (0x006BEC30); Windows 98 in High Color gave 565, the port reports 565.
- The Blt wrappers retry until DD_OK and only handle DDERR_SURFACELOST:
  any other error would hang the original, so the port's DirectDraw clips
  instead of failing.
- DDSurface_Release releases the IDirectDrawSurface and the
  IDirectDrawSurface2 pointer each until their count is 0 (DirectDraw
  counted per interface).
- QEMU 9.2.2: full screen at 1024x768 (x1.6, nearest neighbour), main loop
  updates and presents each pass; HideMenuBar needs MenusLib (8.5+).
- Emulator note: a hard-stopped run can leave the work image so that the
  next boot fails in "ATI Video Accelerator" (error 41); `os9-emu.sh
  reset` fixes it.

## 2026-10-29 — FMV (intro movies)

- Movie_Play (0x00464A10) is the DirectX Media SDK "ShowStrm" pattern:
  CLSID_AMMultiMediaStream, Initialize(STREAMTYPE_READ), AddMediaStream
  (pDD, MSPID_PrimaryVideo) and (NULL, MSPID_PrimaryAudio,
  AMMSF_ADDDEFAULTRENDERER), OpenFile, CreateSample(NULL), SetState(RUN),
  then `while (GetAsyncKeyState(VK_ESCAPE) >= 0) { Update(0); Blt to the
  primary at (x, y) }`. Escape skips the rest of the intro: WinMain plays
  intro1 only when intro0 was not skipped. Errors go to printf (lost).
- Port: Platform/amstream.cpp + avi.c + pcm.c; video decoded by FFmpeg
  4.3's Indeo 4 decoder (third_party/indeo4, LGPL 2.1+, unchanged, on a
  small compat layer). All 261 decoded frames of Greek.avi are
  bit-identical to `ffmpeg -pix_fmt yuv410p` (FFmpeg's CLI only adds
  duplicates for the 5 broken packets). GetAsyncKeyState pumps events,
  since the movie loop has no message loop.
- The FMVs contain a few packets the decoder rejects ("Invalid picture
  start code"); the last picture stays, as with Intel's codec.
- QEMU 9.2.2 plays intro0 full screen; speed and audio on the 604/G3 still
  to be measured (amstream logs frames read/shown).

## 2026-10-29 — Sound manager

- Object 0x0068CE40 (Sound.cpp): Sounds\Sounds.ini [Sounds] maps ids
  (1-99999, keys of 1-6 digits) to WAV names in quotes; [Randomised] ids
  pick one of a list ("12,13") with the R250 generator; "<level> Load
  Permanent/Temporary" sections choose what a level keeps loaded
  (Start(1) at boot); [Optimisation] MaxSimultaneousSounds (12) voices;
  [Tuning] for positional sound (object 0x00634D18). A missing id plays
  sound 0x19A.
- Loaded sounds sit in a ring of 0x28-byte cache nodes, about 1 MB in
  all: (1 MB - permanent bytes) / 46 KB nodes plus the permanent ones.
  The node to reuse is the cheapest of position, volume and size; nodes
  that play are skipped, a second play of a playing sound duplicates the
  buffer (DuplicateSoundBuffer) into the node's duplicate chain.
- Voices are a ring ordered by volume (the priority); a full ring steals
  the quietest voice if the new sound is louder, else the sound is
  dropped.
- WAVs are read whole through the game's file wrapper (File.cpp, with
  the CD fallback for standard installs) and parsed with mmio on memory.
- Text_Get (0x0056F170) reads [STRINGS] STR_%02d from a language file
  (32 callers use cfg\common dialog text.cfg).

## 2026-10-29 — jpeg.dll

- jpeg.dll (30 Oct 1998) is the IJG example decoder read_JPEG_file
  (jpeg_create_decompress with library version 61, stdio source, default
  parameters: ISLOW IDCT, fancy upsampling, RGB) plus a scanline callback
  that stores min(width, row/3) pixels per row for at most `height` rows,
  packed by truncation: 565 `(r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3`,
  555 `(r & 0xF8) << 7 | (g & 0xF8) << 2 | b >> 3`. Export:
  `bool __fastcall jpeg_read(char *path, void *pixels, int width,
  int pitch, int height, int rgb555)`.
- libjpeg-turbo 2.1.1's C decoder gives identical pixels (menu background
  and 30 random game JPEGs, compared with the DLL run under Wine by
  tools/wintest/jpegcheck.c). IJG 7+ would not: it changed the chroma
  upsampling.

## 2026-10-29 — Sprites, fonts, x87 precision

- 16-bit sprites and text drawing are verified against the original in
  the x86 oracle (test_sprite_blit.py, test_font.py). The oracle now sets
  the x87 control word to 0x27F (53-bit precision) as Windows does for
  every thread; with Unicorn's 64-bit default the anti-aliased glyph
  blends differed in single pixels. MSVC code with x87 arithmetic is
  reproduced exactly by double arithmetic in the same order.

## 2026-10-30 — Paletted sprites, light tables, first PowerBook run

- Paletted sprites carry one table list per palette (sprite +0x10..+0x1C).
  Each node: next pointer, shift, middle index n, then 2n+1 tables of 256
  native 16-bit colors (n dark levels, the palette, n bright levels; no
  bright levels when n == levels - 2). Sprite_Load builds effect 0 (the
  light levels, Palette_BuildLevels); effects 1-9 (the cfg\tables.cfg
  Reducers: STONE, METAL, REDTINT, ...) are appended later by creature
  code (callers 0x00535610, 0x00469390, 0x005356A0, 0x00493BC0,
  0x004F5210). The allocation is 4 bytes larger than the tables; those
  bytes stay uninitialized.
- Light level L selects table n + (L >> shift), with negative results
  moved one towards the middle (a quirk shared by the C and asm
  blitters). Level -0x7F draws black silhouettes (asm 0x00577747, which
  gives up on horizontally clipped frames and leaves them to the C
  blitter).
- Blitter choice (Cpu_Detect, 0x0047D300): family 6 takes the Pentium Pro
  twins (16-bit 0x00578D88, 8-bit 0x005772EA, plus 0x0057810E/0x00578560
  in 0x0066671C/0x00666718), others 0x00579156/0x00576882/0x00577C17/
  0x00578974; 0x006BEBE0 == 1 forces the C 8-bit blitter 0x00564A80. The
  C blitter clips differently (rejects off-target frames, returns status
  3/4/5, and skips clipped frames when 0x006BEC10 is set); the asm ones
  always return 0. Sprite_Draw also draws the frame at +m_nNext (in the
  creature sheets always the following frame).
- The asm 8-bit blitters keep the frame width in the upper bytes of the
  run-count register; frames 256 or more wide would break them. No
  paletted frame in the game data is that wide (max 125 px).
- All of it is byte-identical in the oracle (test_sprite_blit8.py) for
  2/8/16 levels, RGB565 and RGB555, both CPU variants; this also checks
  Palette_BuildLevels' dark levels, which were open. oracle.py can now
  stub functions (malloc as a bump allocator).
- PowerBook (2026-10-30): the debug build starts on Mac OS 9.2.2 (window
  1024x768, RGB555 surface, WinMain up to the config/CD phase) and ends
  with "Invalid String" since no game data is there. LaunchAPPLServer
  stores every app as `Retro68App` in its own folder, which is the FTP
  root of JA2's account `powerbook-g3`, not magicmac's; the app's default
  directory (Mana's virtual root) and its log are therefore there.

## 2026-10-30 — Intro on the PowerBook, test tooling

- Movie sound was garbled because pcm.c cut every AVI audio chunk to its
  32 KB buffer size; the intro's chunks are 64 KB (half the sound lost).
  Chunks now span several buffers (12 x 32 KB ring).
- Profile of the intro (G3 333, 1024x768 scaled, before the fixes): 7.7
  fps; present 46 ms (our scaler + a full-screen CopyBits: the SDL
  backend ignored dirty rects in full screen), AVI reads 22-40 ms
  (audio fed seconds ahead made the disk seek between the streams, and
  newlib's buffered fread reads 1 KB per call: 300 ms per 256 KB),
  decode 31 ms, YUV 12.6 ms, Blt 10.8 ms.
- After: two 256 KB AVI read windows (one per stream) read unbuffered;
  SDL patch 0002 copies only dirty rects; display_mode=switch (Display
  Manager, 640x480 thousands, LCD stretches) halves present to 16 ms;
  late frames are decoded and skipped inside Update instead of being
  copied and presented unchanged. Result: 1795 frames in 112.25 s, 1030
  shown, sound in sync.
- Copies are bus-bound on the Lombard (~120 MB/s read+write); copying
  through FPU registers gave nothing. -mcpu=604 -mtune=750 for the
  Indeo decoder gave nothing measurable (kept, harmless for 604/G3).
- WaitNextEvent hands other processes 2-500 ms slices; right after a
  display switch the Finder takes up to 170 ms/s for ~10 s. Calling WNE
  every 6 ticks instead of 2 made the slices longer and the total worse.
- LaunchAPPLServer runs apps as `Retro68App` in its own folder; Mana uses
  its own copy of the server in the magicmac FTP root.

## 2026-10-30 — Intro at full speed: zero-copy movie path

Measured with tests/autotest/intro-perf.txt (40 s of Intro0, profile
build, PowerBook G3, display_mode=switch), pictures shown per second:

| Step | shown/s | what changed |
|---|---|---|
| start of the round | 10.7 | (skip late frames, AVI windows, display switch) |
| game draws RGB555 on a 555 screen | ~10 | present copies instead of converting (render 9.6 -> 7.7 ms) |
| decoder skips picture output of late frames | 11.5 | output (buffer + plane copies) 10 ms only for shown frames |
| Haar luma rows converted to RGB as they are recomposed | 12.8 | no luma plane in memory; output+YUV 24 -> 21 ms |
| primary surface = SDL window buffer | 14.3 | present 14.8 -> 7 ms (CopyBits only) |
| movie sample decoded inside the primary | 15.5 | the game's Blt copies a region onto itself and is skipped (7.3 ms) |

- All game movies are Haar-coded ("scalable", 4 luma bands); FFmpeg's
  ff_ivi_recompose_haar is fused with the YUV conversion via a row
  callback (ff_ivi_recompose_haar_rows). The decoder's output is
  unchanged: tools/indeo4check.c shows all frames of the five movies
  identical with and without row output and skipped frames, and Greek.avi
  identical to ffmpeg -pix_fmt yuv410p.
- The decoder's API wrapper freed the frame buffer every frame (so a
  300 KB malloc per frame); it now keeps it.
- The software DirectDraw reports the screen's format (555 on the
  PowerBook in thousands of colours); the game handles 555 as on Windows
  (sprite conversion, font masks, jpeg_read flag).
- The whole intro under the autotest is a little slower (13.6 fps): the
  harness downloads MANAAUTOTEST.log every 10 s, and RumpusFTP's work
  shows up in the events zone (100-230 ms/s).

## 2026-10-30 — Finishing Phase 1

- No DirectInput: Chaos.exe imports no DINPUT.DLL (DirectX_GetVersion only
  loads it to probe the DirectX version). Input comes from window
  messages and GetAsyncKeyState/GetKeyState/GetCursorPos/ScreenToClient
  (pollers 0x0049A480 and 0x0049ADC0 in the cursor module).
- Cpu_Detect (0x0047D270): CPU object at 0x006815A8 (features, vendor,
  family/model/stepping); family 6 selects the Pentium Pro blitter
  variants, chaos.cfg [DEBUG] UseCSpritePrinter=TRUE the C 8-bit blitter.
  Without CPUID (PowerPC) family stays 5.
- Frame limiter (0x004D4D40): the frame period 0x006B8B3D is 0 in the
  front end (no limit) and set when a battle starts (1000/14, 1000/17 or
  1000/20 ms by game speed; 50 ms in a network case, 0x00465446). It
  busy-waits for the rest of the period, and once a second adapts frame
  skipping (SkipFrameEvery/SkipXFrames/MaxSkipXFrames): more when frames
  take over period * 1.05, less when there was idle time. ShowFrameRate
  prints "fps: %02.2f" every 10 frames.
- Command line (0x004D9310): sets the default realm
  realms\celtic\celtic.cfg (realm object 0x006BAA00: path + folder name)
  and the map seed; switches profile, win, direct, directAI(host|join),
  bgt56yHNmju7, train, bugsearch/bughost/bugjoin, playback, log, realm=,
  region=, mapseed=, wizard=, difficulty=, remote. Separators are '/',
  '-' and blank, so paths must use backslashes.
- Encrypted CFGs: see re/formats/cfg-encrypted.md. Main_Shutdown encodes
  every plain copy back into Cfg/Encrypted (seeded with GetTickCount, so
  the files change on every exit) and deletes it.
- 74 game files have names over 31 characters (HFS); they are stored on
  the Mac under a short name (tools/hfs_name.py) the platform computes.
