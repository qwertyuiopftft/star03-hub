#!/usr/bin/env bash
# Build a clean static site tree for Cloudflare Pages / any static host.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/site-dist}"

rm -rf "$OUT"
mkdir -p "$OUT"
cp -a "$ROOT/site/." "$OUT/"
rm -rf "$OUT/.hallmark" "$OUT/.wrangler"
rm -f "$OUT/README.md" "$OUT/README_RU.md" "$OUT/serve.sh"

# Keep legacy URLs online but ship only the current installers offline.
# Build the offline copy separately to avoid including itself.
TEMP=$(mktemp -d)
trap 'rm -rf "$TEMP"' EXIT
cp -a "$OUT/." "$TEMP/"
cp "$ROOT/tools/serve_local.py" "$TEMP/"
printf '@echo off\r\ncd /d "%%~dp0"\r\npy -3 serve_local.py\r\nif errorlevel 1 pause\r\n' > "$TEMP/start.bat"
rm -f "$TEMP/downloads/star03-offline.zip"
rm -f "$TEMP"/downloads/*v0.5.1-*
sed -i '/href="downloads\/star03-offline.zip"/d' "$TEMP/index.html"
printf 'Extract the entire archive. Windows: run start.bat. Linux: python3 serve_local.py. Keep the terminal open. Requires Python 3.8 or later.\n' > "$TEMP/START.txt"
OUT=$(realpath "$OUT")
(cd "$TEMP" && zip -qr "$OUT/downloads/star03-offline.zip" .)
echo "site build: $OUT"
