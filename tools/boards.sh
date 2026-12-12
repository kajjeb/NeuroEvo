# Board table shared by tools/flash.sh and tools/monitor.sh (sourced, not run).
# One line per board: ID  MAC  DEFAULT_ENV  ROLE
# ID = last 4 hex digits of the MAC, printed on the board's label. A new board = one new line.
# The MAC gives the Deck's fixed port name, so it survives replugging (ttyACMx numbers do not).
BOARDS="
BAD4 F8:5B:1B:8B:BA:D4 gateway_headless N16R8 gateway (env gateway = with screen)
1B88 8C:45:98:0C:1B:88 node             SuperMini player node
1024 8C:45:98:0C:10:24 node             SuperMini player node
E170 B8:1F:3F:6F:E1:70 cardputer_ttt    Cardputer ADV (gateway_cardputer = stand-in gateway)
1434 8C:45:98:08:14:34 node             SuperMini player node (espnow_stress partner: 6374)
6374 8C:45:98:0D:63:74 espnow_stress    SuperMini, espnow_stress partner of 1434
LA86 -                 espnow_stress    PARKED (set aside 2026-12-12, not in use): extra N16R8 from Lonely Binary (CH340 USB chip); not a project gateway
"

# board_lookup ID -> sets BOARD_MAC, BOARD_ENV; returns 1 if unknown. Case does not matter.
board_lookup() {
  local want line id mac env
  want=$(printf '%s' "$1" | tr '[:lower:]' '[:upper:]')
  while read -r id mac env _; do
    [ -n "$id" ] || continue
    if [ "$id" = "$want" ]; then BOARD_ID=$id; BOARD_MAC=$mac; BOARD_ENV=$env; return 0; fi
  done <<EOT
$BOARDS
EOT
  return 1
}

# LA86 is parked (not in use). It has a CH340-type USB serial chip (no native USB-JTAG), so its port name has no MAC in it:
# "usb-1a86_USB_Serial-if00-port0" only says "a 1a86 chip". If a SECOND 1a86 board is plugged in
# at the same time, the names clash and this script cannot tell them apart: plug in one at a time.
# MAC for LA86 is unknown until its first flash (esptool chip_id); then put it in the table above
# (the MAC column is only used for the port name of native-USB boards).
board_port() {
  case "$BOARD_ID" in
    LA86) echo "/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0" ;;
    *)    echo "/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_${BOARD_MAC}-if00" ;;
  esac
}

board_usage() {
  echo "known boards:"
  printf '%s\n' "$BOARDS" | while read -r id mac env role; do
    [ -n "$id" ] && echo "  $id  (default env $env)  $role"
  done
}
