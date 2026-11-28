---
name: mana-profile
description: Measure Mana PPC performance on the real Mac OS 9 PowerBook with the built-in manaprof frame profiler (MANA_PROFILE build, MANAPROF.csv, tools/manaprof_report.py), compare runs, and judge results against the 604/120 target budget. Use for any performance question, before and after optimizations, and when adding new screens or SGP subsystems.
---

# Profiling Mana PPC on Mac OS 9

## Rules

- Numbers only count when measured on the real PowerBook G3 (Mac OS 9.2.2).
  Emulators (QEMU, SheepShaver, DingusPPC) do not model PPC cache, bus or
  QuickDraw timing; use them only to check that the profile build runs.
- Always compare like with like: same build type, same `options.cfg`, same
  scene, same display depth (log line `window surface format`), AC power,
  no other apps open on the Mac.
- Keep a baseline CSV per scene in `retro68/perf-baselines/` (git-ignored)
  named `<scene>-<commit>.csv`.

## Profiler pieces

- `retro68/Platform/mana_prof.c/.h` (from JA2's ja2_prof.c): compiled in
  with `-DMANA_PROFILE=ON` (`retro68/build-profile`); otherwise every call
  compiles away. A frame is the time between two pictures shown (the
  shell's Present), not a main-loop iteration. Time base = PPC `mftb`, calibrated against
  `Microseconds()` at startup (601 falls back to `Microseconds()`).
- Zones (inclusive, nested zones count inside their caller): `events`
  (SDL pump incl. the time WaitNextEvent gives other processes), `logic`
  (free), `audio` (movie sound feed), `video` (movie YUV->RGB), `render`
  (scaling/conversion into the window surface), `blit` (DirectDraw
  Blt/BltFast), `present` (render + SDL update/CopyBits), `decode`
  (Indeo 4), `file` (AVI reads), `idle` (waiting for a movie frame's
  time), `movie` (a whole movie Update), plus `frame`.
- Markers: `MANA_PROF_MARK("name")` at screen transitions (main_menu, realm_map,
  battle, intro). Add one for each new screen.
- New subsystem? Wrap its per-frame entry in `MANA_PROF_BEGIN/END` with an
  existing zone, or add a zone to the enum and to `gZoneNames`.
- Memory: `FreeMem()` sampled every 30 frames; `min_free_kb` in the CSV.

## Options (`options.cfg` beside the app)

```
profile_frames=600     # quit cleanly after N frames (0 = until user quits).
                       # Uncapped idle frames now take ~0.1 ms, so prefer
                       # profile_frames=0 with an autotest script that sets
                       # the scene and quits (tests/autotest/menu-idle.txt)
profile_label=menu     # tag stored in the CSV
# not yet implemented: profile_uncapped, skip_intros, show_fps
```

## Workflow

1. Build: `cmake -S retro68 -B retro68/build-profile -G Ninja
   -DCMAKE_TOOLCHAIN_FILE=$TC -DMANA_INSTALL_DIR=... -DMANA_LANGUAGE=german
   -DMANA_DEBUG_BUILD=ON -DMANA_PROFILE=ON && cmake --build retro68/build-profile`
2. Upload (`put`) `options.cfg` with the scene's settings; `rm`
   `MANAPROF.csv` and `ManaPPC-Debug.log` in the Mac folder (see `mac-hw-test`).
   Shortcut for steps 2-4: `python3 tools/machw.py autotest
   tests/autotest/menu-idle.txt --build retro68/build-profile --out
   .hw-out/<scene> --set profile_label=<scene>` (scripts in
   tests/autotest/, e.g. intro-perf.txt).
3. macdbg `project_run --binary retro68/build-profile/ManaPPC.bin`. With
   `profile_frames` set the app exits by itself and writes the CSV.
4. `get` `MANAPROF.csv` from the Mac folder → scratchpad (machw.py puts it
   into `--out`), then
   `python3 tools/manaprof_report.py <csv> --budget-ms 33` or
   `python3 tools/manaprof_report.py <baseline.csv> <new.csv>`.
5. Report mean/p95 per zone and the delta against the baseline.

## Budgets

The design target is a 604 at 120 MHz (AGENTS.md); the test machine is a
G3 333 MHz (roughly 3-4x faster per clock-for-clock and frequency). Until a
slower Mac is available:

- Judge busy time (`frame` minus `idle`) with the uncapped run.
- On the G3, keep p95 busy time at or below ~8 ms per frame for menus and
  the realm map and ~10 ms for battles (many creatures, spell effects); that leaves the target
  machine about 30 fps.
- For a closer approximation, disable the L2 cache in the PowerBook's
  control panel for a run and label it (`profile_label=menu-noL2`).

## Deeper analysis

When a zone is too slow and the cause is not obvious, add finer
`MANA_PROF_BEGIN/END` pairs around the suspect calls in that zone (temporarily
reuse a zone id) rather than guessing; remove them afterwards.

## Status (2026-10-29)

Copied from JA2 PPC; the profiler (`retro68/mana_prof.c`) is ported over in
Phase 1 together with the platform layer.
