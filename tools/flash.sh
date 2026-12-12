#!/usr/bin/env bash
# One command per board: build, flash, wait for you to press reset, then monitor + log.
#   tools/flash.sh <ID> [--env ENV] [--no-monitor] [--dry-run]
#   e.g. tools/flash.sh BAD4      (gateway)    tools/flash.sh 1B88   (node)
# --env ENV      use another PlatformIO env than the board's default (see tools/boards.sh)
# --no-monitor   stop after flashing
# --dry-run      only print what would run (nothing built, flashed or opened)
set -eu
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=boards.sh
. "$here/boards.sh"

id="" env_override="" monitor=1 dry=0
while [ $# -gt 0 ]; do
  case "$1" in
    --env) [ $# -ge 2 ] || { echo "--env needs a value"; exit 1; }; env_override="$2"; shift ;;
    --no-monitor) monitor=0 ;;
    --dry-run) dry=1 ;;
    -h|--help) sed -n '2,8p' "$0"; board_usage; exit 0 ;;
    -*) echo "unknown option $1"; exit 1 ;;
    *) id="$1" ;;
  esac
  shift
done
if [ -z "$id" ] || ! board_lookup "$id"; then
  echo "unknown board '${id}'"; board_usage; exit 1
fi
env="${env_override:-$BOARD_ENV}"
port="$(board_port)"
root="$(cd "$here/.." && pwd)"

run() { if [ "$dry" = 1 ]; then echo "[dry-run] $*"; else "$@"; fi; }

echo "== $BOARD_ID: env $env, port $port"
if [ "$dry" = 0 ] && [ ! -e "$port" ]; then
  echo "port missing: $port"
  echo "Board unplugged? Check: ls /dev/serial/by-id/"
  echo "Permission denied later? On the host (not in the box): sudo chmod a+rw /dev/ttyACM*"
  exit 1
fi

cd "$root"
# Build first, on its own: a compile error must stop here, before anything touches the board.
run pio run -e "$env" || { echo "BUILD FAILED, nothing flashed"; exit 1; }
# LA86 (CH340 chip, no native USB-JTAG): esptool normally resets it by itself through the DTR/RTS
# lines, so BOOT is usually not needed, and after an upload it restarts alone. If the upload
# cannot connect, hold BOOT while pressing RESET. Not yet tested on this board.
run pio run -e "$env" -t upload --upload-port "$port" || {
  echo "UPLOAD FAILED. Hold BOOT while replugging the board (CH340 boards such as LA86: hold BOOT, tap RESET), then run again."
  echo "Permission denied? On the host: sudo chmod a+rw /dev/ttyACM*"; exit 1; }

[ "$monitor" = 1 ] || exit 0
# After an upload the board can stay in download mode: it only runs the new firmware after a reset.
if [ "$dry" = 1 ]; then
  echo "[dry-run] (wait for Enter after you press reset)"
else
  read -r -p "Press the board's RESET button, then Enter to start the monitor... " _
  sleep 1   # the USB port disappears for a moment while the board restarts
fi
if [ "$dry" = 1 ]; then echo "[dry-run] $here/monitor.sh $BOARD_ID"; else exec "$here/monitor.sh" "$BOARD_ID"; fi
