#!/usr/bin/env bash
# Build a clean static site tree for Cloudflare Pages / any static host.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$ROOT/site-dist"
rm -rf "$OUT"
mkdir -p "$OUT"
cd "$ROOT/site"
cp -a index.html *.css *.js version.json downloads fonts media "$OUT/"
mkdir -p "$OUT/firmware"
cp firmware/{manifest.json,g6n4.b64,g6speed.b64} "$OUT/firmware/"
(cd "$OUT/downloads" && sha256sum -c SHA256SUMS.txt)
echo "site build: $OUT"
