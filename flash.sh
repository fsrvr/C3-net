#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORT="${1:-/dev/ttyACM0}"
FW="$DIR/firmware/c3-net.bin"

# Loads the ESP-IDF Python environment, which provides esptool.
if [ -f /opt/esp-idf/export.sh ]; then
  # shellcheck disable=SC1091
  . /opt/esp-idf/export.sh >/dev/null 2>&1
fi

if [ ! -f "$FW" ]; then
  echo "Firmware image not found: $FW" >&2
  exit 1
fi

if command -v python >/dev/null 2>&1; then
  PY=python
else
  PY=python3
fi

echo "Flashing C3-net to $PORT ..."
"$PY" -m esptool --chip esp32c3 --port "$PORT" --baud 460800 \
  --before default-reset --after hard-reset \
  write-flash 0x0 "$FW"
echo "Done. The board should reset into C3-net."
