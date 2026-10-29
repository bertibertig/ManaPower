# Mana PPC

A native Mac OS 8.6–9.2.2 (PowerPC) port of **Mana – Der Weg der schwarzen
Macht** (Mythos Games / Virgin Interactive, 1998; English: *Magic &
Mayhem*), reconstructed from the Windows executable. Goal: looks and plays
1:1 like the Windows original. German first, English second.

> This repository contains **no game code and no game data**. You need your
> own copy of the game (installed files + CD image). Everything taken from
> it stays outside the repository.

## Status

Phase 0 (foundations) — see [docs/plan.md](docs/plan.md) and
[docs/todo.md](docs/todo.md).

## Setup

```sh
cp local.env.example local.env          # fill in your paths
git config core.hooksPath tools/hooks   # refuses commits of game data
python3 -I tools/extract_cd.py /path/to/CD01.cue /path/to/extracted
tools/ghidra_headless.sh import         # analysis database in re/ghidra/
tools/winref.sh start                   # original under Wine (private display, for tests)
tools/play.sh                           # play the original fullscreen with sound
```

## Layout

| Path | Content |
|---|---|
| `retro68/` | PPC target: `Chaos/` reconstructed game, `Platform/` Windows API layer (from Phase 1) |
| `re/` | `symbols/` names and types, `formats/` data formats, `scripts/` Ghidra scripts |
| `tools/` | Reference under Wine, CD extraction, emulator and hardware test drivers |
| `tests/autotest/` | Scripted test runs (same scripts for Mac, emulator, host) |
| `docs/` | Plan, findings, todo |
