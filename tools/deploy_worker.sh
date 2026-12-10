#!/usr/bin/env bash
# Deploy the Workers.dev mirror that proxies the current Pages production site.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$ROOT/site/version.json")"
python3 "$ROOT/tools/check_release.py" "v$VERSION"
node --check "$ROOT/site/app.js"

echo "Deploying v$VERSION Workers mirror..."
cd "$ROOT"
npx --yes wrangler@latest deploy --config worker/wrangler.jsonc
echo "Mirror: https://star03-hub.akmoy44.workers.dev/"
