# Board table shared by tools/flash.sh and tools/monitor.sh (sourced, not run).
# One line per board: ID  MAC  DEFAULT_ENV  ROLE
# For a board on a USB-to-serial chip (CH340/CH343, port marked COM/UART) the MAC column holds its by-id
# name instead, starting with usb- (no MAC is in that name); see board_port below.
# ID = last 4 hex digits of the MAC, printed on the board's label. A new board = one new line.
# The MAC gives the Deck's fixed port name, so it survives replugging (ttyACMx numbers do not).
BOARDS="
BAD4 F8:5B:1B:8B:BA:D4 gateway_headless N16R8 gateway (env gateway = with screen)
1B88 8C:45:98:0C:1B:88 node             SuperMini player node
1024 8C:45:98:0C:10:24 node             SuperMini player node
E170 B8:1F:3F:6F:E1:70 cardputer_ttt    Cardputer ADV (gateway_cardputer = stand-in gateway)
1434 8C:45:98:08:14:34 node             SuperMini player node
6374 8C:45:98:0D:63:74 node             SuperMini player node (was espnow_stress partner of 1434)
6324 8C:45:98:0D:63:24 node             SuperMini player node (fifth SuperMini)
C2E8 F8:5B:1B:8B:C2:E8 espnow_stress_n16r8 N16R8, ESP-NOW stress-test sender only (gateway-like build; not a project gateway)
8870 usb-1a86_USB_Single_Serial_5CF7038870-if00 gateway_uart N16R8 gateway with the 2.8 inch screen, on its COM/UART port (env gateway_uart: serial over UART)
ADAC DC:0A:69:4D:AD:AC gateway          N16R8 for the 2.8 inch screen, native USB port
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

# Most boards are native USB-JTAG, so the port name is built from the MAC. A board on a
# USB-to-serial chip (COM/UART port) has no MAC in its name: its table entry is the whole
# by-id name (usb-1a86_...), used as is.
board_port() {
  case "$BOARD_MAC" in
    usb-*) echo "/dev/serial/by-id/${BOARD_MAC}" ;;
    *) echo "/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_${BOARD_MAC}-if00" ;;
  esac
}

board_usage() {
  echo "known boards:"
  printf '%s\n' "$BOARDS" | while read -r id mac env role; do
    [ -n "$id" ] && echo "  $id  (default env $env)  $role"
  done
}
