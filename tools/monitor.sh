#!/usr/bin/env bash
# Opens a board's serial monitor and logs it to a FIXED place, so nobody has to
# search for log files.   Usage: tools/monitor.sh gateway|vegeta|goku
# Logs: ~/dev/NeuroEvo-logs/<name>/  (file name set by PlatformIO; tools look in the whole folder)
# Each board is found by its USB id (see doc/hardware.md, COMMANDS.md).
set -eu
name="${1:-}"
case "$name" in
  gateway) id="F8:5B:1B:8B:BA:D4" ;;
  vegeta)  id="8C:45:98:0C:1B:88" ;;
  goku)    id="8C:45:98:0C:10:24" ;;
  *) echo "usage: $0 gateway|vegeta|goku"; exit 1 ;;
esac
port="/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_${id}-if00"
dir="$HOME/dev/NeuroEvo-logs/$name"
mkdir -p "$dir"
cd "$dir"
echo "Logging $name to $dir (PlatformIO may put the file in a logs/ subfolder, any name)"
echo "Summary later: python3 ~/dev/NeuroEvo/tools/tournament_log.py $dir"
# log2file writes in the current folder; the summary tool searches the whole folder,
# so the exact file name does not matter.
exec pio device monitor -p "$port" -b 115200 -f time -f log2file
