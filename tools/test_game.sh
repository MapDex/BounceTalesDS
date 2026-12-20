#!/bin/bash
ROM="${1:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}"
OUT="${2:-/mnt/d/BounceTalesDS/analysis/game.png}"
WAIT="${3:-6}"
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null; pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
sleep 1
cd "$(dirname "$ROM")"
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom "$(basename "$ROM")" >/tmp/ds.log 2>&1 &
sleep 4
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
click_btn() {
  local x=$1
  DISPLAY=:99 xdotool mousemove --window "$WID" "$x" 349
  DISPLAY=:99 xdotool mousedown 1
  sleep 0.15
  DISPLAY=:99 xdotool mouseup 1
  sleep 0.8
}
# title: JUMP = select -> level select
click_btn 127
# level select: JUMP = select -> enter level
click_btn 127
sleep "$WAIT"
DISPLAY=:99 import -window "$WID" "$OUT"
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
