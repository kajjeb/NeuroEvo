#!/usr/bin/env bash
# Opens a board's serial monitor and logs it to a FIXED place, so nobody has to
# search for log files.   Usage: tools/monitor.sh <ID>      e.g. BAD4, 1B88, 1024, 1434, 6374, E170 (LA86 is parked)
# Old names still work as aliases: gateway=BAD4, vegeta=1B88, goku=1024.
# Logs: ~/dev/NeuroEvo-logs/<ID>/  (file name set by PlatformIO; the summary tool searches the whole folder)
# Boards and ports come from tools/boards.sh.
set -eu
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=boards.sh
. "$here/boards.sh"

arg="${1:-}"
case "$arg" in    # old nicknames -> ids
  gateway) arg=BAD4 ;;
  vegeta)  arg=1B88 ;;
  goku)    arg=1024 ;;
esac
if [ -z "$arg" ] || ! board_lookup "$arg"; then
  echo "unknown board '${1:-}'"; board_usage; exit 1
fi
port="$(board_port)"
if [ ! -e "$port" ]; then
  echo "port missing: $port"
  echo "Board unplugged, or the Deck has not given you access? Check: ls /dev/serial/by-id/"
  echo "Permission problem: run on the host (not in the box): sudo chmod a+rw /dev/ttyACM*"
  exit 1
fi
dir="$HOME/dev/NeuroEvo-logs/$BOARD_ID"
mkdir -p "$dir"
cd "$dir"
echo "Logging $BOARD_ID to $dir"
echo "Summary later: python3 $here/tournament_log.py $dir"
# log2file writes in the current folder, so we cd there first.
exec pio device monitor -p "$port" -b 115200 -f time -f log2file
