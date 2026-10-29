#!/usr/bin/env bash
set -euo pipefail

# Windows reference: runs the original Chaos.exe (Mana - Der Weg der
# schwarzen Macht, German retail CD 1998) under Wine on a private X server, so
# it never covers the user's desktop, and drives it with xdotool. The install
# tree (MANA_INSTALL_DIR) is never written to: the game runs from a symlink
# copy whose writable parts (CFG/, AI/, Save/, CDROMDrive.cfg) are real files
# in WINREF_DIR.
#
# The game checks for its CD and streams the music as Redbook audio through
# MCI "cdaudio". By default the CD image (MANA_CD_IMAGE, .cue/.ccd) is loaded
# into a CDEmu virtual drive and Wine's drive D: points at the extracted data
# track (MANA_CD_DIR) with the CDEmu device behind it, so the CD check passes
# and MCI plays the real audio tracks. WINREF_CD=dir skips CDEmu: the CD
# check still passes (D: is a CD-ROM drive), but there is no music.
#
#   tools/winref.sh start             set up (once) and launch the game
#   tools/winref.sh shot [file.png]   screenshot of the game screen only
#   tools/winref.sh click X Y [btn]   click at game coordinates
#   tools/winref.sh move X Y          move the mouse
#   tools/winref.sh key KEY...        xdotool key names (Escape, Return, F1, ctrl+s)
#   tools/winref.sh type TEXT         type text
#   tools/winref.sh view              live read-only window for watching
#   tools/winref.sh status|stop|reset
#
# Variables: WINREF_DIR (default $EMU_WORK_DIR/mana-winref), WINREF_DISPLAY
# (default :78), WINREF_RES (default 640x480; 800x600 for the high-res
# mode), WINREF_CD=cdemu|dir, WINREF_AUDIO=1 to keep Wine sound on.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GAME_SRC="${MANA_INSTALL_DIR:?set MANA_INSTALL_DIR in local.env (see local.env.example)}"
CD_DIR="${MANA_CD_DIR:?set MANA_CD_DIR in local.env (tools/extract_cd.py writes it)}"
CD_IMAGE="${MANA_CD_IMAGE:-}"
WORK="${WINREF_DIR:-${EMU_WORK_DIR:?set EMU_WORK_DIR in local.env}/mana-winref}"
DISP="${WINREF_DISPLAY:-:78}"
RES="${WINREF_RES:-640x480}"
CD_MODE="${WINREF_CD:-cdemu}"
OUT_DIR="${WINREF_OUT_DIR:-$ROOT_DIR/.winref-out}"
PREFIX="$WORK/prefix"
GAME="$WORK/game"
export WINEPREFIX="$PREFIX" WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="ddraw=b;dsound=b;mscoree,mshtml="

die() { echo "winref: $*" >&2; exit 1; }
xd() { DISPLAY="$DISP" xdotool "$@"; }
xvfb_pid() { cat "$WORK/xvfb.pid" 2>/dev/null || true; }
running() { local p; p=$(xvfb_pid); [[ -n "$p" ]] && kill -0 "$p" 2>/dev/null; }

setup_game() {
    [[ -f "$GAME_SRC/Chaos.exe" ]] || die "no Chaos.exe in $GAME_SRC"
    mkdir -p "$GAME"
    local f n
    for f in "$GAME_SRC"/*; do
        n=$(basename "$f")
        case "$n" in
            CFG|AI|Save|CDROMDrive.cfg|Uninst.isu) ;;
            *) [[ -e "$GAME/$n" ]] || ln -s "$f" "$GAME/$n" ;;
        esac
    done
    # The game writes its preferences (CFG/prefs.cfg), the learning AI
    # (AI/Experien.dat) and save games; those are real copies.
    for n in CFG AI; do
        [[ -e "$GAME/$n" ]] || cp -r "$GAME_SRC/$n" "$GAME/$n"
    done
    mkdir -p "$GAME/Save"
    printf '[CDROM Drive Letter With Colon]\r\nCDROMDrive=D:\r\n' >"$GAME/CDROMDrive.cfg"
}

setup_prefix() {
    [[ -f "$PREFIX/system.reg" ]] && return 0
    echo "winref: creating Wine prefix $PREFIX"
    DISPLAY="$DISP" wineboot -i >"$WORK/wineboot.log" 2>&1
    DISPLAY="$DISP" wineserver -w
}

cdemu_device() {
    # "0   /dev/sg4   /dev/sr1" -> /dev/sr1 for the device in slot 0.
    cdemu device-mapping 2>/dev/null | awk '$1 == "0" { print $3 }'
}

setup_cd() {
    [[ -d "$CD_DIR" ]] || die "missing $CD_DIR; run tools/extract_cd.py first"
    local dev=""
    if [[ "$CD_MODE" == cdemu ]]; then
        [[ -n "$CD_IMAGE" ]] || die "set MANA_CD_IMAGE in local.env (or WINREF_CD=dir)"
        command -v cdemu >/dev/null || die "cdemu not installed (or WINREF_CD=dir)"
        if ! cdemu status 2>/dev/null | awk '$1 == "0" { exit $2 != "True" }'; then
            cdemu load 0 "$CD_IMAGE" >/dev/null || die "cdemu could not load $CD_IMAGE"
        fi
        dev=$(cdemu_device)
        [[ -n "$dev" ]] || die "no device for CDEmu slot 0 (is vhba loaded?)"
    fi
    mkdir -p "$PREFIX/dosdevices"
    ln -sfn "$CD_DIR" "$PREFIX/dosdevices/d:"
    if [[ -n "$dev" ]]; then
        ln -sfn "$dev" "$PREFIX/dosdevices/d::"
    else
        rm -f "$PREFIX/dosdevices/d::"
    fi
    cat >"$WORK/drives.reg" <<EOF
REGEDIT4

[HKEY_LOCAL_MACHINE\\Software\\Wine\\Drives]
"d:"="cdrom"
EOF
    DISPLAY="$DISP" wine regedit /S "$WORK/drives.reg" >/dev/null 2>&1 || true
}

set_audio() {
    local drv='""'
    [[ "${WINREF_AUDIO:-0}" == 1 ]] && drv='"pulse,alsa"'
    cat >"$WORK/audio.reg" <<EOF
REGEDIT4

[HKEY_CURRENT_USER\\Software\\Wine\\Drivers]
"Audio"=$drv
EOF
    DISPLAY="$DISP" wine regedit /S "$WORK/audio.reg" >/dev/null 2>&1 || true
}

start_x() {
    running && return 0
    Xvfb "$DISP" -screen 0 "${RES}x24" -nolisten tcp >"$WORK/xvfb.log" 2>&1 &
    echo $! >"$WORK/xvfb.pid"
    for _ in $(seq 50); do xd getmouselocation >/dev/null 2>&1 && return 0; sleep 0.1; done
    die "Xvfb on $DISP did not come up (see $WORK/xvfb.log)"
}

cmd_start() {
    mkdir -p "$WORK" "$OUT_DIR"
    start_x
    setup_game
    setup_prefix
    setup_cd
    set_audio
    if pgrep -f '[Cc]haos\.exe' -U "$UID" >/dev/null; then
        echo "winref: Chaos.exe already running on $DISP"; return 0
    fi
    (cd "$GAME" && DISPLAY="$DISP" setsid wine Chaos.exe >"$WORK/wine.log" 2>&1 &)
    echo "winref: started on $DISP ($RES, CD mode $CD_MODE, log $WORK/wine.log)."
    echo "        Use 'shot' to see the screen, 'view' to watch live."
}

cmd_shot() {
    running || die "not running"
    local file="${1:-$OUT_DIR/shot-$(date +%H%M%S).png}"
    mkdir -p "$(dirname "$file")"
    import -display "$DISP" -window root "$file"
    echo "$file"
}

cmd_view() {
    running || die "not running"
    setsid ffplay -loglevel error -window_title "Mana Windows-Referenz (nur Ansicht)" \
        -f x11grab -framerate 15 -video_size "$RES" -i "$DISP" \
        >/dev/null 2>&1 &
    echo "winref: viewer started (pid $!)"
}

cmd_stop() {
    pkill -f "^ffplay .*-i $DISP\$" 2>/dev/null || true
    WINEPREFIX="$PREFIX" wineserver -k 2>/dev/null || true
    local p; p=$(xvfb_pid)
    [[ -n "$p" ]] && kill "$p" 2>/dev/null || true
    rm -f "$WORK/xvfb.pid"
    [[ "$CD_MODE" == cdemu ]] && cdemu unload 0 >/dev/null 2>&1 || true
    echo "winref: stopped"
}

case "${1:-}" in
    start) cmd_start ;;
    shot) shift; cmd_shot "$@" ;;
    click) running || die "not running"
           xd mousemove --sync "$2" "$3" click "${4:-1}" ;;
    move) running || die "not running"; xd mousemove --sync "$2" "$3" ;;
    key) running || die "not running"; shift; xd key --delay 80 "$@" ;;
    type) running || die "not running"; shift; xd type --delay 60 -- "$*" ;;
    view) cmd_view ;;
    status) if running; then echo "Xvfb $DISP up"; pgrep -af '[Cc]haos\.exe' || echo "Chaos.exe not running"; else echo "stopped"; fi ;;
    stop) cmd_stop ;;
    reset) cmd_stop; rm -rf "$GAME"; echo "winref: game copy removed (prefix kept)" ;;
    *) sed -n '4,29p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
