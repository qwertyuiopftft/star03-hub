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

# Only the Windows loader is distributed. Linux uses the browser.
(cd "$OUT/downloads" && sha256sum -c SHA256SUMS.txt)
echo "site build: $OUT"
