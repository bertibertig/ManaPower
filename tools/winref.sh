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
#   tools/winref.sh demo              play it in the foreground: gamescope
#                                     fullscreen on the desktop, with sound
#                                     (WINREF_DEMO_SIZE=1920x1080, default
#                                     game mode 800x600, WINREF_DEMO_FILTER=
#                                     linear|nearest|pixel, WINREF_DEMO_OUTPUT=
#                                     connector like DP-2 (moved there by a
#                                     KWin script), WINREF_DEMO_FLAGS=extra
#                                     gamescope options)
#   tools/winref.sh status|stop|reset
#
# Variables: WINREF_DIR (default $EMU_WORK_DIR/mana-winref), WINREF_DISPLAY
# (default :78), WINREF_RES (640x480 default, or 800x600: sets IsHighRes
# in the game copy's CFG/prefs.cfg to match), WINREF_CD=cdemu|dir, WINREF_AUDIO=1 to hear the game (default:
# PulseAudio null sink winref_null, record its monitor to capture audio).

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
# Native DirectShow 5.2 from the game CD (setup_dshow): Wine's own quartz
# cannot demultiplex the Indeo 4 (IV41) FMVs.
export WINEDLLOVERRIDES="quartz,amstream,devenum=n;ddraw=b;dsound=b;mscoree,mshtml="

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
    # The game has two modes (IsHighRes, read at 0x005364D0): 640x480 and
    # 800x600, both 16 bpp. Match the private screen size.
    local hr=FALSE
    [[ "$RES" == 800x600 ]] && hr=TRUE
    [[ "$RES" == 640x480 || "$RES" == 800x600 ]] || die "WINREF_RES must be 640x480 or 800x600"
    sed -i "s/^IsHighRes=.*/IsHighRes=$hr\r/" "$GAME/CFG/prefs.cfg"
}

setup_prefix() {
    [[ -f "$PREFIX/system.reg" ]] && return 0
    echo "winref: creating Wine prefix $PREFIX"
    DISPLAY="$DISP" wineboot -i >"$WORK/wineboot.log" 2>&1
    DISPLAY="$DISP" wineserver -w
}

cdemu_device() {
    # "0   /dev/sr1   /dev/sg5" (DEV, SCSI CD-ROM, SCSI generic) -> /dev/sr1.
    cdemu device-mapping 2>/dev/null | awk '$1 == "0" { print $2 }'
}

setup_dshow() {
    # The CD's DirectX Media 5.2 runtime (what the Windows installer offers):
    # Quartz/AMStream/DevEnum plus Intel's Indeo 4 filter ir41_32.ax, copied
    # into the prefix's 32-bit system dir and registered once.
    local stamp="$PREFIX/.mana-dshow" redist="$CD_MOUNT/Dxmedia/Redist/DXMEDIA.EXE" tmp f
    [[ -f "$stamp" ]] && return 0
    [[ -f "$redist" ]] || redist="$CD_DIR/Dxmedia/Redist/DXMEDIA.EXE"
    [[ -f "$redist" ]] || die "DXMEDIA.EXE not found on the CD"
    tmp=$(mktemp -d)
    7z e -y -o"$tmp" "$redist" Quartz.dll Amstream.dll Devenum.dll ir41_32.ax \
        ir41_qc.dll ir41_qcx.dll >/dev/null || die "could not unpack $redist"
    for f in "$tmp"/*; do
        cp "$f" "$PREFIX/drive_c/windows/syswow64/$(basename "$f" | tr A-Z a-z)"
    done
    rm -rf "$tmp"
    for f in quartz.dll amstream.dll devenum.dll ir41_32.ax; do
        DISPLAY="$DISP" wine 'C:\windows\syswow64\regsvr32.exe' /s "C:\\windows\\syswow64\\$f" \
            >/dev/null 2>&1 || die "regsvr32 $f failed"
    done
    touch "$stamp"
    echo "winref: DirectShow 5.2 + Indeo 4 from the CD installed"
}

setup_cd() {
    # cdemu: fresh load (a stale slot reports "no medium"), mount through
    # udisks like a real CD, and let Wine's mountmgr pick the drive letter;
    # CDROMDrive.cfg gets that letter. A hand-made d: link next to a CD
    # device is removed by mountmgr at startup. dir: D: = extracted files,
    # type cdrom, no device (CD check of files only, no music).
    local dev="" letter="" mnt="" l
    CD_MOUNT=""
    if [[ "$CD_MODE" == cdemu ]]; then
        [[ -n "$CD_IMAGE" ]] || die "set MANA_CD_IMAGE in local.env (or WINREF_CD=dir)"
        command -v cdemu >/dev/null || die "cdemu not installed (or WINREF_CD=dir)"
        dev=$(cdemu_device)
        [[ -n "$dev" ]] || die "no device for CDEmu slot 0 (is vhba loaded?)"
        if ! findmnt -n "$dev" >/dev/null; then
            cdemu unload 0 >/dev/null 2>&1 || true
            for _ in $(seq 20); do
                cdemu status 2>/dev/null | awk '$1 == "0" { exit $2 == "True" }' && break
                sleep 0.5
            done
            cdemu load 0 "$CD_IMAGE" >/dev/null || die "cdemu could not load $CD_IMAGE"
            # udisks probes the new medium a moment after the load.
            for _ in $(seq 40); do
                udisksctl mount -b "$dev" >/dev/null 2>&1 && break
                sleep 0.5
            done
            findmnt -n "$dev" >/dev/null || die "udisksctl could not mount $dev"
        fi
        mnt=$(findmnt -n -o TARGET "$dev")
        CD_MOUNT=$mnt
        rm -f "$PREFIX/dosdevices/d:" "$PREFIX/dosdevices/d::"
        DISPLAY="$DISP" wineboot -r >/dev/null 2>&1 || true
        for l in "$PREFIX"/dosdevices/?:; do
            [[ "$(readlink "$l")" == "$mnt" ]] && letter=$(basename "$l" | tr a-z A-Z)
        done
        [[ -n "$letter" ]] || die "Wine assigned no drive letter to $mnt"
    else
        [[ -d "$CD_DIR" ]] || die "missing $CD_DIR; run tools/extract_cd.py first"
        ln -sfn "$CD_DIR" "$PREFIX/dosdevices/d:"
        rm -f "$PREFIX/dosdevices/d::"
        printf 'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Software\\Wine\\Drives]\n"d:"="cdrom"\n' >"$WORK/drives.reg"
        DISPLAY="$DISP" wine regedit /S "$WORK/drives.reg" >/dev/null 2>&1 || true
        letter=D:
    fi
    CD_LETTER=$letter
    printf '[CDROM Drive Letter With Colon]\r\nCDROMDrive=%s\r\n' "$letter" >"$GAME/CDROMDrive.cfg"
    echo "winref: CD at $letter ($CD_MODE)"
}

wait_cd_ready() {
    # Chaos.exe's CD check (0x0047BDC0) wants an MCI disc length of 75 or
    # 76 minutes. Right after mounting, Wine's mountmgr can cache a stale
    # TOC and the game shows "Bitte legen Sie die CD ein". Probe with the
    # same MCI calls (tools/wintest/mcicheck.c) until the length is right.
    local exe="$WORK/mcicheck.exe" out
    if [[ ! -f "$exe" || "$ROOT_DIR/tools/wintest/mcicheck.c" -nt "$exe" ]]; then
        i686-w64-mingw32-gcc -O2 -o "$exe" "$ROOT_DIR/tools/wintest/mcicheck.c" -lwinmm ||
            die "could not build mcicheck.exe (needs i686-w64-mingw32-gcc)"
    fi
    for _ in $(seq 10); do
        out=$(DISPLAY="$DISP" wine "$exe" "$CD_LETTER" 2>/dev/null | tr -d '\r')
        if grep -qE '^LENGTH: err 0, [0-9a-f]+ = 7[56]:' <<<"$out"; then
            grep '^LENGTH' <<<"$out" | sed 's/^/winref: CD /'
            return 0
        fi
        sleep 2
    done
    printf '%s\n' "$out" >&2
    die "the CD in $CD_LETTER does not report 75-76 minutes; the game's CD check would fail"
}

set_audio() {
    # Wine 11 asserts in mmdevapi when no audio driver is configured, so the
    # game always gets winepulse. Unless WINREF_AUDIO=1 its output goes to a
    # private null sink: silent on the desktop, and the sink's monitor
    # (winref_null.monitor) can be recorded to compare music and sound.
    cat >"$WORK/audio.reg" <<EOF
REGEDIT4

[HKEY_CURRENT_USER\\Software\\Wine\\Drivers]
"Audio"="pulse"
EOF
    DISPLAY="$DISP" wine regedit /S "$WORK/audio.reg" >/dev/null 2>&1 || true
    if [[ "${WINREF_AUDIO:-0}" != 1 ]]; then
        pactl list short sinks 2>/dev/null | grep -q '\bwinref_null\b' ||
            pactl load-module module-null-sink sink_name=winref_null \
                sink_properties=device.description=winref_null >/dev/null ||
            die "could not create the PulseAudio null sink (pactl)"
        export PULSE_SINK=winref_null
    fi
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
    setup_dshow
    set_virtual_desktop ""
    set_renderer "${WINREF_RENDERER:-}"
    set_mouse_warp ""
    [[ "$CD_MODE" == cdemu ]] && wait_cd_ready
    if pgrep -x Chaos.exe -U "$UID" >/dev/null; then
        echo "winref: Chaos.exe already running on $DISP"; return 0
    fi
    (cd "$GAME" && DISPLAY="$DISP" setsid wine Chaos.exe >"$WORK/wine.log" 2>&1 &)
    echo "winref: started on $DISP ($RES, CD mode $CD_MODE, log $WORK/wine.log)."
    echo "        Use 'shot' to see the screen, 'view' to watch live."
}

set_virtual_desktop() {
    # $1 = WxH: every Wine program of the prefix runs in a virtual desktop
    # of that size; empty = off (the default for the Xvfb runs).
    {
        printf 'REGEDIT4\n\n[HKEY_CURRENT_USER\\Software\\Wine\\Explorer]\n'
        if [[ -n "$1" ]]; then
            printf '"Desktop"="Default"\n\n[HKEY_CURRENT_USER\\Software\\Wine\\Explorer\\Desktops]\n"Default"="%s"\n' "$1"
        else
            printf '"Desktop"=-\n'
        fi
    } >"$WORK/desktop.reg"
    DISPLAY="$DISP" wine regedit /S "$WORK/desktop.reg" >/dev/null 2>&1 || true
}

set_renderer() {
    # $1 = gdi or empty (Wine's default, OpenGL). Under gamescope Wine's GL
    # falls back to Mesa software rendering on this NVIDIA machine and the
    # game stutters; the GDI renderer handles 2D DirectDraw on the CPU.
    {
        printf 'REGEDIT4\n\n[HKEY_CURRENT_USER\\Software\\Wine\\Direct3D]\n'
        if [[ -n "$1" ]]; then printf '"renderer"="%s"\n' "$1"; else printf '"renderer"=-\n'; fi
    } >"$WORK/renderer.reg"
    DISPLAY="$DISP" wine regedit /S "$WORK/renderer.reg" >/dev/null 2>&1 || true
}

set_mouse_warp() {
    # $1 = enable|disable|force or empty (Wine default). The game reads the
    # mouse through DirectInput; Wine re-centres the X pointer for that,
    # which stutters in gamescope's nested Xwayland.
    {
        printf 'REGEDIT4\n\n[HKEY_CURRENT_USER\\Software\\Wine\\DirectInput]\n'
        if [[ -n "$1" ]]; then printf '"MouseWarpOverride"="%s"\n' "$1"; else printf '"MouseWarpOverride"=-\n'; fi
    } >"$WORK/mousewarp.reg"
    DISPLAY="$DISP" wine regedit /S "$WORK/mousewarp.reg" >/dev/null 2>&1 || true
}

move_window_to_output() {
    # $1 = resource class (part), $2 = output name (DP-2). KDE Plasma 6 only.
    command -v qdbus6 >/dev/null || { echo "winref: no qdbus6, window stays where it opened"; return 0; }
    local js="$WORK/move-to-output.js" id
    sed -e "s/\"OUTPUT\"/\"$2\"/" -e "s/\"CLASS\"/\"$1\"/" \
        "$ROOT_DIR/tools/kwin/move-to-output.js" >"$js"
    sleep "${WINREF_DEMO_MOVE_DELAY:-5}"
    id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$js" mana-move) || return 0
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null
    sleep 1
    qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript mana-move >/dev/null
}

cmd_demo() {
    # Foreground showcase on the user's desktop (only when asked for): the
    # game in gamescope, a fullscreen window that gives the game its own
    # WxH X screen and scales it with the aspect kept ("fit") onto the
    # monitor. The desktop resolution never changes. Sound on the default
    # output. Setup (CD, DirectShow, CD probe) still uses the private Xvfb.
    # Wine cannot change the display mode of gamescope's Xwayland
    # (ChangeDisplaySettings returns -2, the game says "Action not
    # supported"), so the game runs in a Wine virtual desktop of its own
    # size (set_virtual_desktop, registry; 'start' turns it off again),
    # where Wine emulates the DirectDraw mode switch.
    export WINREF_AUDIO=1
    command -v gamescope >/dev/null || die "gamescope not installed"
    [[ -n "${WAYLAND_DISPLAY:-}${DISPLAY:-}" ]] || die "no desktop session"
    mkdir -p "$WORK" "$OUT_DIR"
    pgrep -x Chaos.exe -U "$UID" >/dev/null && die "Chaos.exe is already running ('stop' first)"
    start_x
    setup_game
    setup_prefix
    # One wineserver for setup, probe and game: a restarted server (and its
    # mountmgr) serves a stale CD TOC again and the CD check fails.
    DISPLAY="$DISP" wineserver -p
    setup_cd
    set_audio
    setup_dshow
    set_virtual_desktop "$RES"
    # Tested 2026-10-29 on KDE Plasma 6.8 Wayland, NVIDIA: gamescope's SDL
    # backend + Wine's OpenGL renderer shows intro and menu smoothly (the
    # Wayland backend shows nothing with OpenGL and stutters with GDI);
    # forced DirectInput mouse warp keeps the game's cursor clickable.
    set_renderer "${WINREF_DEMO_RENDERER:-gl}"
    set_mouse_warp "${WINREF_DEMO_MOUSEWARP:-force}"
    [[ "$CD_MODE" == cdemu ]] && wait_cd_ready
    local size="${WINREF_DEMO_SIZE:-1920x1080}" filter="${WINREF_DEMO_FILTER:-linear}"
    local want="${WINREF_DEMO_OUTPUT:-}" flags=()
    # --force-grab-cursor: relative mouse, hides the desktop pointer over
    # the game's own cursor.
    read -r -a flags <<<"${WINREF_DEMO_FLAGS:---backend sdl --force-grab-cursor}"
    (cd "$GAME" && setsid gamescope -w "${RES%x*}" -h "${RES#*x}" \
        -W "${size%x*}" -H "${size#*x}" -f -S fit -F "$filter" "${flags[@]}" \
        -- wine Chaos.exe >"$WORK/demo.log" 2>&1 &)
    # gamescope opens where the mouse is and ignores --display-index under
    # KWin; a KWin script moves it to the wanted output.
    [[ -n "$want" ]] && move_window_to_output gamescope "$want"
    echo "winref: demo started in gamescope (game $RES -> $size, filter $filter, log $WORK/demo.log)"
    echo "        Quit in the game, or: tools/winref.sh stop"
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
    pkill -f "^gamescope .*-- wine Chaos.exe" 2>/dev/null || true
    WINEPREFIX="$PREFIX" wineserver -k 2>/dev/null || true
    local p; p=$(xvfb_pid)
    [[ -n "$p" ]] && kill "$p" 2>/dev/null || true
    rm -f "$WORK/xvfb.pid"
    if [[ "$CD_MODE" == cdemu ]]; then
        local dev; dev=$(cdemu_device)
        [[ -n "$dev" ]] && findmnt -n "$dev" >/dev/null && udisksctl unmount -b "$dev" >/dev/null 2>&1
        cdemu unload 0 >/dev/null 2>&1 || true
    fi
    local m; m=$(pactl list short modules 2>/dev/null | awk '/sink_name=winref_null/ { print $1 }')
    [[ -n "$m" ]] && pactl unload-module "$m" 2>/dev/null || true
    echo "winref: stopped"
}

case "${1:-}" in
    start) cmd_start ;;
    demo) RES="${WINREF_RES:-800x600}"; cmd_demo ;;
    shot) shift; cmd_shot "$@" ;;
    click) running || die "not running"
           xd mousemove --sync "$2" "$3" click "${4:-1}" ;;
    move) running || die "not running"; xd mousemove --sync "$2" "$3" ;;
    key) running || die "not running"; shift; xd key --delay 80 "$@" ;;
    type) running || die "not running"; shift; xd type --delay 60 -- "$*" ;;
    view) cmd_view ;;
    status) if running; then echo "Xvfb $DISP up"; pgrep -ax Chaos.exe || echo "Chaos.exe not running"; else echo "stopped"; fi ;;
    stop) cmd_stop ;;
    reset) cmd_stop; rm -rf "$GAME"; echo "winref: game copy removed (prefix kept)" ;;
    *) sed -n '4,35p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
