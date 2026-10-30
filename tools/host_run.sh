#!/usr/bin/env bash
set -euo pipefail

# Builds the port (the same sources as retro68/CMakeLists.txt) as a 32-bit
# headless Linux program with Platform/host.c instead of the SDL shell, and
# runs it against a host bundle: symlinks to the installed game, the CD's
# FMV folder and the Music folder, with private copies of the folders the
# game writes (CFG, Save, AI). A debugging aid (gdb, fast turnaround); the
# Mac stays the reference. See Platform/host.c for the MANA_* variables.
#
#   tools/host_run.sh [--gdb] [--build-only]

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
GDB=0
BUILD_ONLY=0
for arg in "$@"; do
    case "$arg" in
        --gdb) GDB=1 ;;
        --build-only) BUILD_ONLY=1 ;;
        *) sed -n '4,13p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
    esac
done
OUT="${MANA_HOST_BUILD:-$ROOT/.host-out}"
P="$ROOT/retro68"
mkdir -p "$OUT/obj"

INC=(-iquote "$P/Chaos" -iquote "$P/Platform" -idirafter "$P/Platform/win32-include")
DEFS=(-DMANA_LANGUAGE_GERMAN=1 -DMANA_DEBUG_BUILD=1)
CFLAGS=(-m32 -g -O0 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-parameter)
CXXFLAGS=(-m32 -g -O0 -std=gnu++98 -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter)

# Source lists from CMakeLists.txt.
mapfile -t PLATFORM < <(sed -n '/^set(MANA_PLATFORM_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')
mapfile -t GAME < <(sed -n '/^set(MANA_GAME_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')

OBJS=()
compile() { # compiler flags-array-name source
    local cc=$1 src=$2 obj="$OUT/obj/$(echo "$2" | tr '/' '_').o"
    shift 2
    if [ ! -f "$obj" ] || [ "$P/$src" -nt "$obj" ] || [ -n "$(find "$P/Chaos" "$P/Platform" -name '*.h' -newer "$obj" -print -quit)" ]; then
        "$cc" "$@" "${DEFS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    fi
    OBJS+=("$obj")
}
for f in "${PLATFORM[@]}" Platform/host.c; do
    case "$f" in
        third_party/libjpeg/*) compile gcc "$f" -m32 -g -O2 -std=gnu99 -w -I"$P/third_party/libjpeg" ;;
        Platform/jpeg.c) compile gcc "$f" "${CFLAGS[@]}" -I"$P/third_party/libjpeg" ;;
        third_party/indeo4/*) compile gcc "$f" -m32 -g -O2 -std=gnu99 -w -I"$P/third_party/indeo4/compat" -I"$P/third_party/indeo4" -iquote "$P/Platform" ;;
        *.cpp) compile g++ "$f" "${CXXFLAGS[@]}" -Wextra -iquote "$P/third_party/indeo4" ;;
        *) compile gcc "$f" "${CFLAGS[@]}" ;;
    esac
done
for f in "${GAME[@]}"; do compile g++ "$f" "${CXXFLAGS[@]}"; done
g++ -m32 -g -o "$OUT/manahost" "${OBJS[@]}" -lm
[ "$BUILD_ONLY" = 1 ] && exit 0

BUNDLE="$OUT/bundle"
if [ ! -e "$BUNDLE/.complete" ]; then
    mkdir -p "$BUNDLE"
    for entry in "${MANA_INSTALL_DIR:?set MANA_INSTALL_DIR in local.env}"/*; do
        name=$(basename "$entry")
        case "$name" in
            CFG|Save|AI) cp -r "$entry" "$BUNDLE/$name" ;;
            Chaos.exe|jpeg.dll|Uninst.isu) ;;
            *) ln -sfn "$entry" "$BUNDLE/$name" ;;
        esac
    done
    ln -sfn "${MANA_CD_DIR:?}/FMV" "$BUNDLE/FMV"
    ln -sfn "${MANA_MUSIC_DIR:?}" "$BUNDLE/Music"
    touch "$BUNDLE/.complete"
fi

if [ "$GDB" = 1 ]; then
    exec env MANA_ROOT="$BUNDLE" gdb -batch -ex run -ex bt --args "$OUT/manahost"
fi
exec env MANA_ROOT="$BUNDLE" "$OUT/manahost"
