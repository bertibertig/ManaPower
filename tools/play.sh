#!/usr/bin/env bash
set -euo pipefail

# Play the original Windows game in the foreground: fullscreen on one
# monitor, scaled with the aspect kept, with sound, without changing the
# desktop resolution (tools/winref.sh demo: Wine in gamescope, CD image in
# CDEmu). For playing and showing only; tests and comparisons use the
# invisible 'tools/winref.sh start'.
#
#   tools/play.sh            start (800x600 game mode)
#   tools/play.sh low        start in the original 640x480 mode
#   tools/play.sh stop       end it (or quit in the game)
#
# local.env: MANA_PLAY_OUTPUT (monitor connector, e.g. DP-2; see
# 'kscreen-doctor -o'), MANA_PLAY_SIZE (that monitor's resolution, e.g.
# 1920x1080), MANA_PLAY_FILTER (linear, nearest or pixel).

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"

case "${1:-}" in
    stop) exec "$ROOT_DIR/tools/winref.sh" stop ;;
    low) res=640x480 ;;
    "") res=800x600 ;;
    *) sed -n '4,16p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac

if pgrep -x Chaos.exe -U "$UID" >/dev/null; then
    echo "play: the game is already running (a test run?); 'tools/play.sh stop' first" >&2
    exit 1
fi
# A test run's private Xvfb holds the same Wine prefix and CD drive.
"$ROOT_DIR/tools/winref.sh" stop >/dev/null 2>&1 || true

WINREF_RES=$res \
WINREF_DEMO_OUTPUT="${MANA_PLAY_OUTPUT:-}" \
WINREF_DEMO_SIZE="${MANA_PLAY_SIZE:-1920x1080}" \
WINREF_DEMO_FILTER="${MANA_PLAY_FILTER:-linear}" \
    exec "$ROOT_DIR/tools/winref.sh" demo
