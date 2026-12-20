#!/bin/bash
# Usage: run_emu.sh <rom> <out.png> [seconds] [key script?]
ROM="$1"
OUT="$2"
SECS="${3:-6}"
export PATH=/usr/games:/usr/local/bin:/usr/bin:/bin
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
rm -f /tmp/.X99-lock /tmp/.X11-unix/X99
Xvfb :99 -screen 0 1024x768x24 >/tmp/xvfb.log 2>&1 &
XVFB_PID=$!
sleep 1
cd "$(dirname "$ROM")"
DISPLAY=:99 /usr/games/desmume-cli --disable-sound --disable-limiter --nojoy --preload-rom "$(basename "$ROM")" >/tmp/ds.log 2>&1 &
DS_PID=$!
sleep "$SECS"
WID=$(DISPLAY=:99 xdotool search --name Desmume | head -1)
if [ -n "$WID" ]; then
  DISPLAY=:99 import -window "$WID" "$OUT"
else
  DISPLAY=:99 import -window root "$OUT"
fi
kill $DS_PID 2>/dev/null
pkill -9 desmume-cli 2>/dev/null
kill $XVFB_PID 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
