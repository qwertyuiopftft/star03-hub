#!/usr/bin/env bash
# Serve a full copy directly on Workers, independent of Pages.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$ROOT/site/version.json")"
python3 "$ROOT/site/tools/check_release.py" "v$VERSION"
node --check "$ROOT/site/app.js"

echo "Deploying v$VERSION Workers mirror..."
cd "$ROOT"
bash site/tools/build_site.sh
npx --yes wrangler@latest deploy --config site/wrangler.jsonc
echo "Mirror: https://star03-hub.akmoy44.workers.dev/"
