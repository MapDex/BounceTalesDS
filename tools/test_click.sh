#!/bin/bash
ROM="${1:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}"
OUTDIR="${2:-/mnt/d/BounceTalesDS/analysis/clicktest}"
mkdir -p "$OUTDIR"
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd "$(dirname "$ROM")"
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom "$(basename "$ROM")" >/tmp/ds.log 2>&1 &
sleep 4
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
echo "WID=$WID"
# click JUMP button (select) at window x=127, y=192+157=349
DISPLAY=:99 xdotool mousemove --window "$WID" 127 349
DISPLAY=:99 xdotool mousedown 1
sleep 0.15
DISPLAY=:99 xdotool mouseup 1
sleep 1.0
DISPLAY=:99 import -window "$WID" "$OUTDIR/01_jump.png"
# click LEFT button at x=25, y=349
DISPLAY=:99 xdotool mousemove --window "$WID" 25 349
DISPLAY=:99 xdotool mousedown 1
sleep 0.15
DISPLAY=:99 xdotool mouseup 1
sleep 1.0
DISPLAY=:99 import -window "$WID" "$OUTDIR/02_left.png"
# click RIGHT button x=73
DISPLAY=:99 xdotool mousemove --window "$WID" 73 349
DISPLAY=:99 xdotool mousedown 1
sleep 0.15
DISPLAY=:99 xdotool mouseup 1
sleep 1.0
DISPLAY=:99 import -window "$WID" "$OUTDIR/03_right.png"
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
