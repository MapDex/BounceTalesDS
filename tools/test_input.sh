#!/bin/bash
ROM="${1:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}"
OUTDIR="${2:-/mnt/d/BounceTalesDS/analysis/inputtest}"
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
# Move mouse over top screen (no click) so PointerRoot focus points to window
DISPLAY=:99 xdotool mousemove --window "$WID" 128 100
sleep 0.2
DISPLAY=:99 import -window "$WID" "$OUTDIR/00_start.png"
DISPLAY=:99 xdotool key Down
sleep 0.3
DISPLAY=:99 import -window "$WID" "$OUTDIR/01_down.png"
DISPLAY=:99 xdotool key x
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUTDIR/02_x.png"
DISPLAY=:99 xdotool key z
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUTDIR/03_z.png"
DISPLAY=:99 xdotool key Return
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUTDIR/04_return.png"
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
