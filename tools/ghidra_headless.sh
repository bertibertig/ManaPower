#!/usr/bin/env bash
set -euo pipefail

# Ghidra headless wrapper for the Chaos.exe project in re/ghidra/ (git-ignored:
# the database contains the disassembled game).
#
#   tools/ghidra_headless.sh import            (re)import + auto-analysis
#   tools/ghidra_headless.sh run Script.java [args]   run a re/scripts post-script
#
# Scripts in re/scripts/ only read the program or apply names/types that are
# also recorded in re/symbols/ (tracked), so the database can be rebuilt.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GH="${GHIDRA_HOME:-/opt/ghidra}/support/analyzeHeadless"
EXE="${MANA_INSTALL_DIR:?set MANA_INSTALL_DIR in local.env}/Chaos.exe"
PROJ="$ROOT_DIR/re/ghidra"
mkdir -p "$PROJ"

case "${1:-}" in
    import)
        "$GH" "$PROJ" Chaos -import "$EXE" -overwrite \
            -scriptPath "$ROOT_DIR/re/scripts" -postScript CountFunctions.java ;;
    run)
        shift; script=$1; shift
        "$GH" "$PROJ" Chaos -process Chaos.exe -noanalysis \
            -scriptPath "$ROOT_DIR/re/scripts" -postScript "$script" "$@" ;;
    *) sed -n '4,11p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
