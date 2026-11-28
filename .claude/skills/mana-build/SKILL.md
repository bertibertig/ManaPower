---
name: mana-build
description: Configure and build the Mana PPC Retro68 targets (German/English, debug/release) and the 32-bit Linux host build, and locate the deployable ManaPPC.bin, .dsk and bundle. Use before any hardware or emulator test, after every code change, and when switching toolchains.
---

# Building Mana PPC

All paths relative to the repo root. Machine-specific paths live in the
git-ignored `local.env` (template `local.env.example`).

## Toolchain

Same as JA2 PPC: Retro68 `powerpc-apple-macos` (GCC 16.1, universal
interfaces) from `RETRO68_TOOLCHAIN`; toolchain file
`$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake`.
The game is C++ (MSVC 6 dialect): build with `-std=gnu++98`
`-fno-exceptions` only if the original does not use exceptions (to be
confirmed in Phase 0), `-fshort-wchar`, Latin-1 input. A build dir is bound
to its toolchain.

SDL2 (`retro68/third_party/sdl2macos9`, submodule) and its port patches are
taken over from JA2 PPC (`retro68/cmake/SDL2Classic.cmake`,
`retro68/patches/sdl2macos9/`).

## Configurations (planned, Phase 1)

| Dir | Flags |
|---|---|
| `retro68/build-german-debug` (default for validation) | `-DMANA_LANGUAGE=german -DMANA_DEBUG_BUILD=ON` |
| `retro68/build-german-release` | `-DMANA_LANGUAGE=german -DMANA_DEBUG_BUILD=OFF` |
| `retro68/build-english-debug` | `-DMANA_LANGUAGE=english -DMANA_DEBUG_BUILD=ON` (Phase 9) |
| `retro68/build-profile` | German + `-DMANA_PROFILE=ON` (see `mana-profile`) |

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DMANA_INSTALL_DIR="$MANA_INSTALL_DIR" \
  -DMANA_CD_DIR="$MANA_CD_DIR" -DMANA_MUSIC_DIR="$MANA_MUSIC_DIR" \
  -DMANA_LANGUAGE=german -DMANA_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

Host build (logic debugging, 32-bit like the original; headless, log on
stderr, `MANA_HOST_SECONDS=N` closes the window after N s,
`MANA_MCI_DUMP=file` records the CD audio):
`tools/host_run.sh [--gdb] [--build-only]`.

## Outputs

- `ManaPPC.bin` — MacBinary for macdbg (`project_run`, `machw.py autotest`).
- `ManaPPC.dsk` — HFS image for emulators.
- `ManaPPC Bundle/` — app + game data folders + `FMV/` + `Music/` +
  `options.cfg`. Built from local data; never committed.

## Checks after a build

- No new warnings in touched files; `ManaPPC.bin` newer than the sources.
- Never commit build dirs, game data, logs or emulator images (the
  pre-commit hook in `tools/hooks/` refuses game data).
