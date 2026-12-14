#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
v=$(node -p "require('./site/version.json').version")
name="star03-osu-cfw-v$v"
out="$PWD/site/downloads"
python3 tools/check_release.py "v$v"
python3 tools/test_native.py
node --check site/app.js
node tools/test_hub.cjs
mkdir -p "$out"
cd "dist/$name"
shared=(README.md BUILD_INFO.txt LICENSE star03_flasher.py hub.py presets firmware)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
zip -q -r "$stage/$name-windows.zip" "${shared[@]}" flash.bat bin/windows-x64
zip -q -r "$stage/$name-universal.zip" "${shared[@]}" flash.bat flash.sh bin
tar -czf "$stage/$name-linux.tar.gz" "${shared[@]}" flash.sh bin/linux-x64
tar -czf "$stage/$name-macos.tar.gz" "${shared[@]}" flash.sh bin/macos-universal
(cd "$stage" && sha256sum "$name"-* > SHA256SUMS.txt)
cp "$stage"/* "$out/"
