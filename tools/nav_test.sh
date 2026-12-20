#!/bin/bash
# Usage: nav_test.sh <outdir> <script...>  items: "press:BTN[:holdms]", "down:BTN", "up", "wait:ms", "shot:name", "key:KEY", "click:x:y"
ROM="${ROM:-/mnt/d/BounceTalesDS/BounceTalesDS.nds}"
OUTDIR="$1"; shift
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
btn_x() {
  case "$1" in
    LEFT) echo 25;; RIGHT) echo 73;; JUMP) echo 127;; FORM) echo 171;; PAUSE) echo 219;;
  esac
}
secs() { awk "BEGIN{print $1/1000}"; }
for step in "$@"; do
  IFS=: read -r kind a b <<< "$step"
  case "$kind" in
    down)
      x=$(btn_x "$a")
      DISPLAY=:99 xdotool mousemove --window "$WID" "$x" 349
      DISPLAY=:99 xdotool mousedown 1
      ;;
    up)
      DISPLAY=:99 xdotool mouseup 1
      ;;
    press)
      x=$(btn_x "$a"); hold="${b:-300}"
      DISPLAY=:99 xdotool mousemove --window "$WID" "$x" 349
      DISPLAY=:99 xdotool mousedown 1
      sleep "$(secs "$hold")"
      DISPLAY=:99 xdotool mouseup 1
      ;;
    key)
      DISPLAY=:99 xdotool key "$a"
      ;;
    wait)
      sleep "$(secs "$a")"
      ;;
    shot)
      DISPLAY=:99 import -window "$WID" "$OUTDIR/$a.png"
      ;;
  esac
done
pkill -9 desmume-cli 2>/dev/null
pkill -9 Xvfb 2>/dev/null
exit 0
