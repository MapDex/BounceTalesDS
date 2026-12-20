#!/bin/bash
ROM=${1:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd $(dirname $ROM)
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom $(basename $ROM) >/tmp/ds.log 2>&1 &
sleep 3
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
echo "WID=$WID"
for i in 1 2 3 4; do
  echo "--- iter $i"
  DISPLAY=:99 xdotool getwindowname $WID
  DISPLAY=:99 xprop -id $WID WM_NAME _NET_WM_NAME 2>/dev/null
  top -b -n 1 -p $(pgrep desmume-cli) | tail -3
  sleep 1
done
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
