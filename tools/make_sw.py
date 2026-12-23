#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
"""Writes sw.js, the site's service worker: the site as an app that also works offline (the web flasher above all).

  python3 tools/make_sw.py        after any change to the site; tools/make_site.py release runs it too

The worker keeps a copy of every file of the site (not the firmware images: a radio is flashed with the image the
flasher downloads, or with a file of one's own). Online it always asks the network first, so the site is never older
than on GitHub; offline it answers from its copy. Its version is a hash of those files: any change makes the browser
install the new worker, which fetches the files again.
"""
import hashlib, json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FILES = ["index.html", "manifest.webmanifest"]
DIRS = ["site", "flasher", "docs/images", "docs/icons"]
SKIP = {".md", ".txt", ".py"}


def files():
    out = list(FILES)
    for d in DIRS:
        for p in sorted((ROOT / d).rglob("*")):
            if p.is_file() and p.suffix not in SKIP and p.name != "LICENSE":
                out.append(p.relative_to(ROOT).as_posix())
    return out


def main():
    names = files()
    h = hashlib.sha256()
    for n in names:
        h.update(n.encode()); h.update((ROOT / n).read_bytes())
    version = h.hexdigest()[:12]
    js = (ROOT / "tools/sw.template.js").read_text()
    js = js.replace("__VERSION__", version).replace("__FILES__", json.dumps(["./"] + names, indent=1))
    (ROOT / "sw.js").write_text(js)
    size = sum((ROOT / n).stat().st_size for n in names)
    print(f"sw.js: version {version}, {len(names)} files, {size // 1024} KB")


if __name__ == "__main__":
    main()
