#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
OUT="$ROOT/site-dist"
stage=$(mktemp -d "$ROOT/.site-dist.XXXXXX")
mkdir -p "$stage"/{downloads,firmware,fonts,media}
cd site
cp index.html app.js backup.js hero.js version.json base.css styles.css hub.css tokens.css "$stage/"
cp downloads/{SHA256SUMS.txt,Star03-Hub-x64.exe,Star03-Check.exe} "$stage/downloads/"
cp firmware/{manifest.json,g6n4.b64,g6speed.b64} "$stage/firmware/"
cp fonts/{OFL-Tektur.txt,star03-cjk-v7.woff,tektur-cyrillic.woff2,tektur-latin.woff2} "$stage/fonts/"
cp media/{board.webp,setup.mp4,setup.webp,still.webp,stylus.webp} "$stage/media/"
(cd "$stage/downloads" && sha256sum -c SHA256SUMS.txt)
if [[ -e "$OUT" ]]; then
  mv "$OUT" "$stage.previous"
fi
mv "$stage" "$OUT"
echo "site build: $OUT"
