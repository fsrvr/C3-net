#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORT="${1:-8000}"

echo "C3-net flasher: http://localhost:${PORT}"
echo "Press Ctrl+C to stop."
cd "$DIR"
exec python3 -m http.server "$PORT" --bind 127.0.0.1
