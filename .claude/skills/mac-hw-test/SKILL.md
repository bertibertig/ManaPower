---
name: mac-hw-test
description: Deploy and run a Mana PPC build on the real PowerBook G3 Lombard (Mac OS 9.2.2) through macdbg (MacDbgAgent, project `mana`), run scripted autotests, fetch ManaPPC-Debug.log / MANAAUTOTEST.log / profiler CSVs and screenshots, and record the screen with the Cam Link. Use for every acceptance test and every performance measurement; emulators never replace this step.
---

# Real-hardware test on the PowerBook G3

Everything goes through **macdbg** (`~/Coding/macppc-debug-interface`, MCP
server `macdbg` in `.mcp.json`; CLI `PYTHONPATH=~/Coding/macppc-debug-interface
python3 -m macdbg <cmd>`, MCP tool names = CLI commands). On the Mac,
MacDbgAgent runs as a Startup Item (FTP port 2121 + LaunchAPPL-compatible
listener on port 1984). Setup: `MAC_HARDWARE.md`.

macdbg project `mana`: target `powerbook-g3-mana` (config
`~/.config/macdbg/targets.json`, outside the repo; G3 333 MHz, 384 MB,
Mac OS 9.2.2, Open Transport), app `ManaPPC`, Mac folder
`/Powerbook G3 OS922/Coding/MagicMac`. It is the same PowerBook as the
other ports; each project has its own folder, so never run Mana tests in
another project's folder (JA2's folder holds JA2's test data). The app is
put into the project folder as `ManaPPC`; logs and screenshots are written
beside it. The game data (~750 MB) is uploaded there once with
`python3 tools/upload_bundle.py` (resumes; HFS short names for names over
31 characters).

There is no time limit and no port lock: runs can be as long as needed.

## 0. Is the Mac up?

`status` (MCP or `python3 -m macdbg status`) shows whether the Mac and the
agent answer; `project_status` shows the project's folder and last run.

If it does not answer, stop and tell the user the PowerBook must be switched
on (MacDbgAgent starts by itself from Startup Items). Do not fall back to an
emulator for acceptance.

## Fast path: scripted autotest (preferred)

Interactive steps (clicks, keys, screenshots) are scripted instead of
asking the user to operate the Mac. `tools/machw.py` uses macdbg directly
(works even when the MCP tools are not loaded in the session) and does
steps 1-4 below in one command:

```sh
python3 tools/machw.py autotest tests/autotest/phase1.txt \
  --build retro68/build-german-debug [--out .hw-out/phase1] \
  [--set KEY=VALUE] [--capture 75]
```

- The script format is documented at the top of
  `retro68/Platform/mana_autotest.c` (`wait`, `frames`, `move`, `click`,
  `key`, `shot`, `mark`, `log`, `seed`, `file`, `timeout`, `quit`; no
  screen checks yet). Coordinates are 640x480 window coordinates. The
  runner is started through `autotest=<script>` in `options.cfg`.
- machw.py uploads the script and an `options.cfg` naming it into the Mac
  folder, deletes old logs/screenshots there, uploads and launches the
  build, waits until the app quits, then downloads the results.
- Outputs land in `.hw-out/` (or `--out`): `MANAAUTOTEST.log` (with
  `result=pass|...`), `ManaPPC-Debug.log`, `MANAPROF.csv` (profile builds),
  one PNG per `shot` (the game's own surface, before scaling),
  `capture.mp4` with `--capture`. A run record goes to `.macdbg/runs/<id>/`.
- Exit code 0 only on `result=pass`. Afterwards the bundle's normal
  `options.cfg` is restored on the Mac, so a manual start is not scripted.
- Keep reusable scripts in `tests/autotest/`; write a new one per feature
  and commit it with the feature. Read the PNGs before reporting.
- The same run as an MCP tool: `project_autotest --script
  tests/autotest/x.txt [--overrides k=v ...] [--capture N]` (background job,
  then `job_wait`; results in the run folder or `--out`). machw.py remains
  the preferred shell entry point.
- `python3 tools/machw.py call TOOL '{json}'` issues raw macdbg calls; the
  project/target is filled in (e.g. `ls '{"path":"/Powerbook G3 OS922/Coding/MagicMac"}'`).

Comparing with the Windows original: take the same states in the
reference (`winref` skill, same coordinates and waits), then
`python3 tools/compare_screens.py WIN.png MAC.png OUT` reports the share of
matching pixels (5 bits per channel, one step tolerance), the differing
32x32 areas and writes OUT-side.png (Windows | Mac | differences in
magenta). Mouse cursors differ by position; everything else should match.

Only ask the user to operate the Mac for things outside the app (control
panels, Finder dialogs, hardware). Inside the app, drive it remotely with
`click`/`key`/`type_text` and look with `screenshot` (returns a PNG).

## 1. Connection

1. `status` (target `powerbook-g3-mana`), `projects` (current project `mana`;
   `project_select --name mana` if not).
2. The agent is updated automatically when it differs from the macdbg
   checkout (`agent_update`).

## 2. Prepare a bounded run

Agent paths are absolute (`/Powerbook G3 OS922/Coding/MagicMac/...`).

- `rm` the old `ManaPPC-Debug.log` in the Mac folder, so the log contains
  only this run (machw.py does this). Same for `MANAPROF.csv` on profile
  runs.
- If `options.cfg` changed, `put` it into the Mac folder.
- Game data on the Mac only changes when the bundle data changed (rare;
  ~750 MB, `tools/upload_bundle.py [--only DIR]`). Use `ls` on
  `.../MagicMac/CFG` to check before uploading single files.

## 3. Run (with optional screen capture)

`project_run` uploads the build (`retro68/build-german-debug/ManaPPC.bin`)
into the Mac folder, launches it, waits until it quits and collects the
logs into a run record (`project_logs`). `tail --path ...` follows the log
live; `ps` lists running processes.

Screen capture: machw.py `--capture SECONDS` (or `video_start`/`video_stop`)
records the Cam Link. Find the capture node first: `v4l2-ctl --list-devices`
(`--video-device` if not `/dev/video0`); make sure it is free:
`fuser -v /dev/video0` (never kill another process holding it). Manual
recording, started right before the run:

```sh
OUT=/tmp/claude-1000/mana-capture; mkdir -p $OUT
ffmpeg -y -f v4l2 -framerate 30 -video_size 1024x768 -i /dev/video0 \
  -t 60 -an -c:v libx264 -preset ultrafast -crf 18 $OUT/run.mp4
```

A hung app: try `app_quit` first; only if that fails the user has to press
Cmd-Opt-Esc (or restart) on the PowerBook.

## 4. Collect evidence

- `project_logs` / `get` `ManaPPC-Debug.log` into the scratchpad and read it
  before diagnosing. macdbg notes crashes in the run record.
- Profile runs: also `MANAPROF.csv` (see `mana-profile`).
- `screenshot` for the current screen; frames from a capture:
  `ffmpeg -y -i $OUT/run.mp4 -vf fps=1/3 $OUT/frame-%02d.png`, then read
  the PNGs and compare them with log timestamps and the Windows original.
- Record the result with `run_mark`; `commit` adds the Tested-on trailer.

Optional: macdbg's client library `client/macdbg.c` (MDB_Log,
MDB_Checkpoint, MDB_VAR, live log, crash detection, profiler) and JSON
scenarios (`project_test`). The port's own runner
(`retro68/Platform/mana_autotest.c`, `autotest=` in `options.cfg`) stays the
main way to script tests.

## 5. Report

State what was verified on hardware and what was not. A feature counts as
working only when the log and the screenshots/captured frames both confirm it.

## Status

- 2026-10-29: copied from JA2 PPC.
- 2026-11-28: switched from classic-mac-hardware (RumpusFTP +
  LaunchAPPLServer) to macdbg (MacDbgAgent).
