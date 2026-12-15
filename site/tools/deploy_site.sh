#!/usr/bin/env bash
# Deploy site/ to Cloudflare Pages with a clean staging directory.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PROJECT="${STAR03_PAGES_PROJECT:-star03-hub}"
BRANCH="${STAR03_PAGES_BRANCH:-main}"

VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$ROOT/site/version.json")"
python3 "$ROOT/site/tools/check_release.py" "v$VERSION"
node --check "$ROOT/site/app.js"

STAGE="$ROOT/site-dist"
bash "$ROOT/site/tools/build_site.sh"
echo "Deploying v$VERSION to Cloudflare Pages project '$PROJECT' (branch '$BRANCH')..."
npx --yes wrangler@latest pages deploy "$STAGE" \
  --project-name "$PROJECT" \
  --branch "$BRANCH" \
  --commit-dirty=true

echo "Production: https://$PROJECT.pages.dev/"
