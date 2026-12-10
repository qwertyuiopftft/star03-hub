#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
echo "Star03 HUB: http://127.0.0.1:8799/"
exec python3 -m http.server 8799 --bind 127.0.0.1
