---
name: winref
description: Run the original Windows Chaos.exe (Mana - Der Weg der schwarzen Macht, German CD) under Wine on a private, invisible X display via tools/winref.sh, with the CD image in a CDEmu drive so the CD check passes and the Redbook music plays, and drive it with clicks/keys/screenshots to see how the original behaves or looks. Use whenever a port feature must be compared with the original; never run the game on the user's desktop.
---

# Windows reference (German retail CD under Wine)

`tools/winref.sh start|shot|click|move|key|type|view|status|stop|reset`

## Setup (once)

1. `local.env`: `MANA_INSTALL_DIR` (installed tree with `Chaos.exe`),
   `MANA_CD_IMAGE` (`CD01.cue`), `MANA_CD_DIR`, `EMU_WORK_DIR`.
2. `python3 -I tools/extract_cd.py "$MANA_CD_IMAGE" <dir>` once; `<dir>/cd`
   is `MANA_CD_DIR`, `<dir>/Music` is `MANA_MUSIC_DIR`.
3. CDEmu (`cdemu`, `vhba` kernel module, `cdemu-daemon` in the user session)
   for music. Without it, `WINREF_CD=dir`: CD check passes, no music.
4. Codecs: the FMVs are Indeo 4 (IV41). Wine plays them through
   amstream/quartz -> winegstreamer, which needs `gst-libav` (avdec_indeo4)
   on the host. If the intro stays black, check `wine.log` for the
   `pAMStream->...` errors the game prints.

## How it runs

- Private Xvfb (`WINREF_DISPLAY`, default `:78`, so it never collides with
  JA2's `:77`), size `WINREF_RES` (default 640x480; `800x600` when testing
  the high-res mode, `WindowSize`/`IsHighRes` in `CFG/prefs.cfg`).
- The install tree is never written to. The game runs from
  `$EMU_WORK_DIR/mana-winref/game`: symlinks plus real copies of `CFG/`
  (prefs), `AI/` (the learning AI writes `Experien.dat`), `Save/` and a
  `CDROMDrive.cfg` saying `D:`.
- CD (cdemu mode): fresh CDEmu load, `udisksctl mount`, Wine picks the letter (E:) and `CDROMDrive.cfg` gets it; dir mode: `D:` = `MANA_CD_DIR`
  (`dosdevices/d::`), type `cdrom` in the registry: `GetDriveTypeA` and MCI
  `cdaudio` behave as with the real CD.
- Wine's builtin `ddraw`/`dsound`; sound is off unless `WINREF_AUDIO=1`
  (needed when comparing music/sound timing by ear or by recording).

## Driving it

```bash
tools/winref.sh start
tools/winref.sh shot .winref-out/menu.png     # then Read the PNG
tools/winref.sh click 320 240
tools/winref.sh key Escape
tools/winref.sh stop
```

- Always `shot` and Read before clicking somewhere new; wait 1-2 s after a
  click (fades, music start).
- `click X Y 3` = right click (Mana uses right click to cancel/deselect).
- Comparison with the port: same coordinates and waits as the autotest
  script, then `python3 tools/compare_screens.py WIN.png MAC.png OUT`.
- Reference states worth keeping (screenshots in `.winref-out/`, never
  committed): main menu, quick battle setup, realm map, grimoire, battle
  start of the Celtic tutorial, battle end screens.
- `stop` also unloads the CDEmu slot; `reset` drops the game copy (saves,
  prefs, AI experience) but keeps the prefix.

## What happens at start

1. Xvfb, game copy (`IsHighRes` set from `WINREF_RES`), Wine prefix.
2. CDEmu: fresh load of the image, `udisksctl mount`, Wine assigns the
   drive letter (E:), written to `CDROMDrive.cfg`.
3. Once per prefix: DirectX Media 5.2 from the CD (native Quartz/AMStream/
   DevEnum + Intel Indeo 4) — Wine's own DirectShow cannot play the IV41
   FMVs.
4. `mcicheck.exe` (built from `tools/wintest/mcicheck.c` with
   i686-w64-mingw32-gcc) waits until MCI reports the disc as 75–76 min,
   which the game's CD check requires (Wine can serve a stale TOC right
   after mounting).
5. The game starts: CD check, intro (Escape skips), main menu after ~35 s.

## Playing in the foreground (only when the user asks)

`tools/play.sh [low|stop]` (wraps `tools/winref.sh demo`): the game in
gamescope fullscreen on `MANA_PLAY_OUTPUT` (moved there by
`tools/kwin/move-to-output.js`, since gamescope opens where the mouse is),
scaled with the aspect kept, sound on the default output, desktop
resolution unchanged. Working combination (KDE Plasma 6.8 Wayland, NVIDIA,
Wine 11.20): gamescope `--backend sdl --force-grab-cursor`, Wine OpenGL
renderer, virtual desktop of the game size (Wine cannot change gamescope's
Xwayland mode: "Action not supported"), DirectInput
`MouseWarpOverride=force`. Failed: gamescope Wayland backend (no picture
with OpenGL, stutter with GDI), Wine's Wayland driver (smooth, but no
scaled fullscreen), Wine X11 on the desktop Xwayland (unscaled corner),
GE-Proton 11-11 (its mcicda hangs on the CD). `start` resets these
settings, so tests stay as before. Never use the demo for tests or
comparisons: they run invisibly.

## Status (2026-10-29)

Working: CD check, Redbook music (digital, into `winref_null`), intro FMV,
640x480 and 800x600. Not checked yet: per-screen music tracks, realm FMVs,
multiplayer.
