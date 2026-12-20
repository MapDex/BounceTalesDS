#!/bin/bash
ROM=/mnt/d/BounceTalesDS/BounceTalesDS.nds
OUT=/mnt/d/BounceTalesDS/analysis/keytest
mkdir -p $OUT
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd $(dirname $ROM)
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom $(basename $ROM) >/tmp/ds.log 2>&1 &
sleep 4
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
echo "WID=$WID"
DISPLAY=:99 xdotool windowfocus --sync $WID
sleep 0.3
echo "focus=$(DISPLAY=:99 xdotool getwindowfocus)"
DISPLAY=:99 import -window $WID $OUT/k0.png
for k in Down Down Down Return; do
  DISPLAY=:99 xdotool key --window $WID --clearmodifiers $k
  sleep 0.8
  DISPLAY=:99 import -window $WID $OUT/k_$k.png
done
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
exit 0
