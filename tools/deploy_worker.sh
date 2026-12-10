#!/usr/bin/env bash
# Deploy the static site as a Workers.dev mirror (works where *.pages.dev is blocked).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$ROOT/site/version.json")"
python3 "$ROOT/tools/check_release.py" "v$VERSION"
node --check "$ROOT/site/app.js"

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/star03-worker.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

bash "$ROOT/tools/build_site.sh" "$STAGE/site"
cat > "$STAGE/wrangler.jsonc" <<'EOF'
{
  "name": "star03-hub",
  "compatibility_date": "2026-12-11",
  "assets": {
    "directory": "./site"
  }
}
EOF

echo "Deploying v$VERSION Worker mirror..."
(cd "$STAGE" && npx --yes wrangler@latest deploy)
echo "Mirror: https://star03-hub.akmoy44.workers.dev/"
