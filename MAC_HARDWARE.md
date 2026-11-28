# Real PowerBook G3 Test Workflow

Real-hardware tests go through
[macdbg](https://github.com/bertibertig/macppc-debug-interface)
(macppc-debug-interface). It has two parts:

- **macdbg** on the Linux build machine: MCP server (`.mcp.json`) and CLI
  (`python3 -m macdbg <cmd>`; MCP tool names = CLI commands).
- **MacDbgAgent** on the PowerBook: its own FTP server (port 2121, with
  extensions for processes, screenshots, mouse/keyboard, system info,
  self-update) and a LaunchAPPL-compatible listener (port 1984) that puts
  uploaded apps into the selected project's folder.

RumpusFTP and LaunchAPPLServer are no longer needed. There is no run time
limit and no port lock.

macdbg is not a source-level debugger: it cannot set breakpoints or inspect
PPC registers. Use the debug window, `ManaPPC-Debug.log` and the autotest
runner for diagnostics; MacsBug is a separate optional tool.

## Modern Machine

- A working Retro68 `powerpc-apple-macos` toolchain (see `mana-build`).
- CMake, Ninja, Python 3.10+, FFmpeg (intro video conversion, Cam Link
  capture).
- A macdbg checkout, by default `~/Coding/macppc-debug-interface`
  (`git clone https://github.com/bertibertig/macppc-debug-interface`).
  `tools/machw.py` and `tools/upload_bundle.py` look for it there or in
  `$MACDBG_HOME`.
- An MCP client. The checked-in `.mcp.json` starts
  `python3 -m macdbg mcp` with `PYTHONPATH=${HOME}/Coding/macppc-debug-interface`.
- A legally owned Mana installation and CD image (paths in `local.env`).
- A private, trusted LAN shared with the PowerBook.

### Target and project

The PowerBook is a macdbg target in `~/.config/macdbg/targets.json`
(outside the repo; example in the macdbg checkout,
`examples/targets.example.json`). Passwords are written as `${VAR}` and
taken from the environment; never put the file or a password into this
repository.

The port is the macdbg project `mana`:

| project | target | app | Mac folder |
|---|---|---|---|
| mana | powerbook-g3-mana | ManaPPC | /Powerbook G3 OS922/Coding/MagicMac |

```sh
export PYTHONPATH=~/Coding/macppc-debug-interface
python3 -m macdbg project_add --name mana --target powerbook-g3-mana \
  --mac-dir "/Powerbook G3 OS922/Coding/MagicMac" --app ManaPPC \
  --repo ~/Coding/ManaPower --build retro68/build-german-debug/ManaPPC.bin \
  --logs ManaPPC-Debug.log MANAAUTOTEST.log
python3 -m macdbg projects          # list + current project
python3 -m macdbg project_select --name mana
python3 -m macdbg status            # is the Mac / agent up?
```

## PowerBook G3

The G3 runs Mac OS 9.2.2 with Open Transport TCP/IP and MacDbgAgent. It
does not run Python, MCP or the build tools.

1. Enable Open Transport TCP/IP in the TCP/IP control panel and give the
   PowerBook a stable address (DHCP reservation or manual); the address goes
   into the target in `targets.json`.
2. Install MacDbgAgent (macdbg README: `macdbg agent_deploy`, or transfer
   the `.bin` from macdbg's `dist/` and open it with StuffIt Expander), then
   put it into the Startup Items folder ("Startobjekte" in the German System
   Folder) so it starts with the Mac. macdbg keeps it up to date by itself.
3. On first start it creates `MacDbgAgent Prefs` (port 2121, passive ports
   2122-2129, optional password; if set, put it into the target as `${VAR}`).
4. Quit LaunchAPPLServer and remove it (and any old copy in the Mana folder)
   from Startup Items: it wants port 1984 as well.
5. Upload the game data once into the Mac folder:
   `python3 tools/upload_bundle.py` (resumes, skips files whose size already
   matches, writes HFS short names for names over 31 characters).

## Build and Run

Build the debug application (details in `.claude/skills/mana-build`):

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DMANA_INSTALL_DIR="$MANA_INSTALL_DIR" \
  -DMANA_CD_DIR="$MANA_CD_DIR" -DMANA_MUSIC_DIR="$MANA_MUSIC_DIR" \
  -DMANA_LANGUAGE=german -DMANA_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

The artifact is `retro68/build-german-debug/ManaPPC.bin`.

Scripted test (preferred; script format in
`retro68/Platform/mana_autotest.c`, scripts in `tests/autotest/`):

```sh
python3 tools/machw.py autotest tests/autotest/phase1.txt \
  --build retro68/build-german-debug --out .hw-out/phase1 [--capture 75]
```

It uploads the script and an `options.cfg` naming it, uploads and launches
the build, waits for the app to quit and downloads `MANAAUTOTEST.log`,
`ManaPPC-Debug.log`, `MANAPROF.csv` and the screenshots (PNG) into `--out`
(default `.hw-out/`). Exit code 0 means `result=pass`. The MCP equivalent is
`project_autotest` (background job, `job_wait`).

Manual run: `python3 -m macdbg project_run` uploads the build into the Mac
folder, launches it, waits for the end and collects the logs into a run
record (`project_logs`). Other tools: `ls`, `get`, `put`, `rm`, `tail`
(absolute agent paths, `/Powerbook G3 OS922/Coding/MagicMac/...`), `ps`,
`screenshot`, `click`/`key`/`type_text`, `app_quit`,
`video_start`/`video_stop`, `run_mark` + `commit` (Tested-on trailer).
The workflow for Claude is in `.claude/skills/mac-hw-test`.

## Troubleshooting

- `status` gets no answer: the PowerBook is off, asleep or the agent did not
  start. If it stays at the Finder after booting, it usually waits for a
  server volume (AFP) password: move the aliases from
  `Systemordner/Server` out of the System Folder.
- Launch fails, port 1984 busy: LaunchAPPLServer is still running; quit it.
- The app launches but data is missing: check the Mac folder with `ls`
  (game data beside `ManaPPC`, `Data/`, names and case as expected by the
  port; long names as HFS short names) and re-run `tools/upload_bundle.py`.
- The app hangs: `app_quit`; if that fails, Cmd-Opt-Esc on the PowerBook.
  Then fetch `ManaPPC-Debug.log` (`project_logs` or `get`).
- Breakpoints or register inspection: MacsBug or a compatible classic
  debugger, separately.

## Security

MacDbgAgent's FTP and LaunchAPPL services use plain, by default
unauthenticated TCP and run any application they receive. Use them only on
a trusted LAN or isolated network segment and never expose ports 1984 or
2121-2129 to the Internet.

## References

- macdbg: `~/Coding/macppc-debug-interface/README.en.md`
- Repository build instructions: `README.md` and `retro68/README.md`
