#!/bin/bash
ROM=${ROM:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}
EXTRA="${EXTRA:---disable-sound --disable-limiter}"
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd $(dirname $ROM)
DISPLAY=:99 /usr/games/desmume-cli $EXTRA --nojoy --preload-rom $(basename $ROM) >/tmp/ds.log 2>&1 &
sleep 3
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
click_btn() {
  local x=$1
  DISPLAY=:99 xdotool mousemove --window "$WID" "$x" 349
  DISPLAY=:99 xdotool mousedown 1
  sleep 0.15
  DISPLAY=:99 xdotool mouseup 1
  sleep 0.8
}
echo "title: $(DISPLAY=:99 xdotool getwindowname $WID)"
# click JUMP -> book
click_btn 127
echo "book: $(DISPLAY=:99 xdotool getwindowname $WID)"
# click JUMP -> enter level
click_btn 127
for i in 1 2 3 4 5 6; do
  sleep 1
  echo "level t+$i: $(DISPLAY=:99 xdotool getwindowname $WID)"
done
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
exit 0
