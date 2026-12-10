#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

if command -v python3 >/dev/null 2>&1; then
  exec python3 star03_flasher.py "$@"
elif command -v python >/dev/null 2>&1; then
  exec python star03_flasher.py "$@"
else
  echo "Python 3.8+ is required. Install it from https://www.python.org/downloads/ and retry."
  exit 1
fi
