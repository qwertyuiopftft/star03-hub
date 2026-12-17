#!/usr/bin/env python3
"""Fail a release build when the site version, app version and tag diverge."""

from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main() -> int:
    tag = (sys.argv[1] if len(sys.argv) > 1 else os.environ.get("GITHUB_REF_NAME", "")).strip()
    version = tag.lstrip("v")
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        print(f"release: bad tag {tag!r}; expected vMAJOR.MINOR.PATCH", file=sys.stderr)
        return 2

    data = json.loads((ROOT / "site" / "version.json").read_text())
    site_version = str(data.get("version", ""))
    app = (ROOT / "site" / "app.js").read_text()
    match = re.search(r'APP_VERSION\s*=\s*"([^"]+)"', app)
    app_version = match.group(1) if match else ""

    errors = []
    if site_version != version:
        errors.append(f"site/version.json is {site_version}, tag is {version}")
    if app_version != version:
        errors.append(f"site/app.js APP_VERSION is {app_version}, tag is {version}")
    manifest = json.loads((ROOT / "site/firmware/manifest.json").read_text())
    if manifest["version"] != version:
        errors.append("firmware catalog has a different version")
    html = (ROOT / "site/index.html").read_text()
    if set(re.findall(r">v(\d+\.\d+\.\d+)<", html)) != {version}:
        errors.append("site version labels differ from the release")
    for binary in ("Star03-Check.exe", "Star03-Hub-x64.exe"):
        if not (ROOT / "site/downloads" / binary).is_file() or f"downloads/{binary}" not in html:
            errors.append(f"missing download or link for {binary}")
    if errors:
        for error in errors:
            print(f"release: {error}", file=sys.stderr)
        return 1

    print(f"release: v{version} is consistent across tag, version.json and app.js")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
