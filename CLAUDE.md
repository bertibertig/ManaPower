# Mana PPC — Claude Code

@AGENTS.md

Status, findings, plan and open work: `docs/` (plan.md, findings.md,
todo.md). Keep todo.md current when finishing or discovering work.

Sister project and template: JA2 PPC (`../JA2-PPC/ja2`). Its platform
layer (`retro68/Standard Gaming Platform/sgp_*.c`), autotest, profiler and
host build are the starting point for `retro68/Platform/`; check there
before writing a Windows API shim from scratch.

## Tooling

- Skills in `.claude/skills/`: `mana-re` (Ghidra/REA reconstruction),
  `mana-build`, `winref` (original under Wine + CDEmu), `mac-hw-test`,
  `os9-emu`, `mana-profile`.
- MCPs: `macdbg` (`.mcp.json`, PowerBook G3 deploy/test via MacDbgAgent,
  setup in `MAC_HARDWARE.md`) and REA
  (`mcp__rea__*`, user-level) for reverse engineering.
- Machine-specific paths (toolchain, game data, CD image, emulator images)
  live only in the git-ignored `local.env` (template `local.env.example`).
- `game_files/` and `game_img/` are copyrighted and must never be
  committed; the pre-commit hook (`git config core.hooksPath tools/hooks`)
  enforces it.
- Commit author email: sascha.bertleff@proton.me (set in the repo config).
