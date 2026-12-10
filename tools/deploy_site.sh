#!/usr/bin/env bash
# Deploy site/ to Cloudflare Pages with a clean staging directory.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT="${STAR03_PAGES_PROJECT:-star03-hub}"
BRANCH="${STAR03_PAGES_BRANCH:-main}"

VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$ROOT/site/version.json")"
python3 "$ROOT/tools/check_release.py" "v$VERSION"
node --check "$ROOT/site/app.js"

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/star03-pages.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

rsync -a \
  --exclude='.hallmark' \
  --exclude='.wrangler' \
  --exclude='README.md' \
  --exclude='README_RU.md' \
  --exclude='serve.sh' \
  "$ROOT/site/" "$STAGE/"

echo "Deploying v$VERSION to Cloudflare Pages project '$PROJECT' (branch '$BRANCH')..."
npx --yes wrangler@latest pages deploy "$STAGE" \
  --project-name "$PROJECT" \
  --branch "$BRANCH" \
  --commit-dirty=true

echo "Production: https://$PROJECT.pages.dev/"
