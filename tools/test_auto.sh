#!/bin/bash
ROM=/mnt/d/BounceTalesDS/analysis/test_auto.nds
OUT=/mnt/d/BounceTalesDS/analysis/autotest
mkdir -p "$OUT"
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd "$(dirname "$ROM")"
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom "$(basename "$ROM")" >/tmp/ds.log 2>&1 &
sleep 3
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
echo "WID=$WID"
sleep 20
DISPLAY=:99 import -window "$WID" "$OUT/00_level.png"
# Touch right half of bottom screen and hold
DISPLAY=:99 xdotool mousemove --window "$WID" 200 288
DISPLAY=:99 xdotool mousedown 1
sleep 1.2
DISPLAY=:99 import -window "$WID" "$OUT/01_touch_right.png"
DISPLAY=:99 xdotool mouseup 1
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUT/02_right_released.png"
# Touch left half of bottom screen and hold
DISPLAY=:99 xdotool mousemove --window "$WID" 56 288
DISPLAY=:99 xdotool mousedown 1
sleep 1.8
DISPLAY=:99 import -window "$WID" "$OUT/03_touch_left.png"
DISPLAY=:99 xdotool mouseup 1
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUT/04_left_released.png"
# Double tap on bottom screen to jump
sleep 0.5
DISPLAY=:99 import -window "$WID" "$OUT/05_before_dtap.png"
DISPLAY=:99 xdotool mousemove --window "$WID" 200 288
DISPLAY=:99 xdotool mousedown 1
sleep 0.03
DISPLAY=:99 xdotool mouseup 1
sleep 0.08
DISPLAY=:99 xdotool mousedown 1
sleep 0.03
DISPLAY=:99 xdotool mouseup 1
sleep 0.06
DISPLAY=:99 import -window "$WID" "$OUT/06_dtap_a.png"
sleep 0.15
DISPLAY=:99 import -window "$WID" "$OUT/07_dtap_b.png"
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
