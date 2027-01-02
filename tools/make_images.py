#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the screens shown on the site and in the README with the host UI simulator.

usage: make_images.py path/to/uiSideSim     (made by "make uiSideSim" in the prepared tree's tests/host)
"""
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image

DOCS = pathlib.Path(__file__).resolve().parent.parent / "docs"
EDIT = "4 3 8 9 5 ok wait:4000 long:ok"
SHOTS = {
    "dmr": "wait:100",
    "dstar": "long:back wait:900 menu+ wait:900",
    "fm": "long:back wait:900 menu+ menu+ wait:900 4 3 8 9 5 ok wait:4000",
    "m17": "long:back wait:900 menu+ menu+ menu+ wait:900",
    "nxdn": "long:back wait:900 menu+ menu+ menu+ menu+ wait:900",
    "p25": "long:back wait:900 menu+ menu+ menu+ menu+ menu+ wait:900",
    "ysf": "long:back wait:900 menu- menu- menu- menu- menu- wait:900",
    "chan": "menu- menu- menu- menu- wait:900",
    "zones": "menu- menu- menu- wait:900",
    "setup": "menu- menu- wait:900",
    "mic-gain": "mic:62 menu- menu- wait:300 down down down ok down down 4 ok wait:300",
    "station": "rx:2320001,91,g,Q0AAA_Joe left left wait:300",
    "station-list": "rx:2320001,91,g,Q0AAA_Joe left left rxend wait:2500 rx:2320002,91,g,Q0BBB_Ann right rxend wait:2500 rx:9991234,91,g left rxend wait:2500 menu- menu- wait:300 down down down down down ok wait:100",
    "quick": "quick right wait:100",
    "dual": "long:back wait:900 menu+ menu+ wait:900 4 3 8 9 5 ok wait:900 long:back wait:900 quick 7 wait:4000",
    "radio": "bcast wait:900 long:2 wait:900 8 8 6 ok rds:KRONEHIT long:ok 9 9 9 ok rds:OE3 long:ok 1 0 3 8 ok rds:FM4 long:ok 9 2 0 ok rds:OE1 long:ok level:-60 wait:4000",
    "air": "am bcast wait:900 long:2 wait:900 long:2 wait:900 1 1 8 7 0 5 ok long:ok 9 wait:1200 4 4 4 wait:1200 3 3 wait:1200 6 6 wait:1200 0 wait:1200 8 wait:1200 9 wait:1200 7 7 7 ok up 1 2 1 9 7 ok long:ok 2 wait:1200 8 wait:1200 4 4 4 wait:1200 7 7 7 7 ok down 1 2 4 5 5 ok long:ok 2 wait:1200 7 wait:1200 7 wait:1200 ok down 1 1 8 7 0 5 ok wait:4000",
    "air-meter": "am bcast wait:900 long:2 wait:900 long:2 wait:900 1 1 8 7 0 5 ok long:ok 9 wait:1200 4 4 4 wait:1200 3 3 wait:1200 6 6 wait:1200 0 wait:1200 8 wait:1200 9 wait:1200 7 7 7 ok up 1 2 1 9 7 ok long:ok 2 wait:1200 8 wait:1200 4 4 4 wait:1200 7 7 7 7 ok down 1 2 4 5 5 ok long:ok 2 wait:1200 7 wait:1200 7 wait:1200 ok down 1 1 8 7 0 5 ok long:6 level:-78 wait:4000",
    "reverse": "long:back wait:900 menu+ menu+ wait:900 4 3 8 9 5 ok wait:100 long:ctx wait:4000",
    "fall": "long:back wait:900 menu+ menu+ wait:900 4 3 8 9 5 ok wait:100 long:6 long:6 level:-70 wait:6000",
    "meter": "wait:900 long:6 level:-96 wait:4000",
    "radio-meter": "bcast wait:900 long:2 wait:900 8 8 6 ok rds:KRONEHIT long:ok 9 9 9 ok rds:OE3 long:ok 1 0 3 8 ok rds:FM4 long:ok 9 2 0 ok rds:OE1 long:ok level:-60 long:6 wait:4000",
    "sat-passes": "sats:8 satgps wait:900 long:9 up up up up ok wait:1000",
    "sat-track": "sats:8 satgps satpass wait:900 long:9 up up up up ok wait:1000 ok wait:500",
    "sat-position": "sats:8 wait:900 long:9 up up up up ok ok 5 6 6 wait:1200 6 7 7 7 7 7 wait:1200 2 2 2 ok down down down down down 5 6 0 ok wait:100",
    "sat-utc": "sats:8 wait:900 long:9 up up up up ok down ok 2 0 1 2 2 6 ok 0 9 3 0",
    "hold-keys": "wait:900 long:5 wait:100",
    "tone-1750": "long:back wait:900 menu+ menu+ wait:900 4 3 8 9 5 ok wait:1500 pttdown wait:300",
    "vfo-step": "long:back wait:900 menu+ menu+ wait:1500 down down ok down down ok wait:300",
    "vfo-step-list": "long:back wait:900 menu+ menu+ wait:1500 down down ok down wait:200",
    "hearing-cc": "wait:900 rx:2320001,91,g,Q0AAA_Joe rxmeta:2,3 wait:300",
    "freq-scan": "wait:900 long:3 wait:200 ok wait:300 monhit:108000000 wait:200",
    "freq-scan-zone": "wait:900 long:3 wait:200 ok wait:300 monhit:108000000 wait:200 down down ok wait:200",
    "settings": "quick 0 wait:300",
    "tools": "wait:900 long:9 up wait:100",
    "aprs-radar": "wait:900 long:9 down ok wait:500",
    "aprs-radar-station": "wait:900 long:9 down ok wait:300 ok wait:500",
    "sstv-rx": "wait:900 long:9 up ok wait:300 sstvrx:2,100 wait:300",
    "sstv-tx": "wait:900 long:9 up ok wait:300 ctx wait:300",
    "bandscope": "wait:900 long:9 down down ok wait:45000 down down down",
    "messenger": "wait:900 msg:2320002,QRV_on_70cm_tonight?_Simplex_433.500 wait:500 ok wait:300 4 4 wait:1100 4 4 4 wait:1100 0 wait:1100 6 wait:1100 2 wait:1100 9 9 wait:1100 1 wait:1100 ok wait:300 msgsent:ok wait:300 aprsmsg:Q0ABC-7,Sure,_bring_the_yagi wait:500 quick wait:300 ctx wait:200 2 wait:200 ok wait:300 aprsack:ok wait:300",
    "messenger-list": "wait:900 msg:2320002,QRV_on_70cm_tonight? wait:500 back wait:300 aprsmsg:Q0XYZ-7,Arrived_at_the_hut,_73 wait:300 back wait:300 msg:2320001,Thanks_for_the_QSO wait:300 ok wait:300 ctx wait:200 2 wait:200 ok wait:200 msgsent:sent wait:200 back wait:300",
    "vox": "long:back wait:900 menu+ menu+ wait:900 down down down down down down down ok wait:200",
    "talk-to": "long:ctx wait:300",
    "recent": "call:2320001,232,g call:9991234,91,g call:9995678,3100,g long:0 wait:200",
    "recent-entry": "call:2320001,232,g long:0 ok wait:200",
    "theme-dark": "theme:high_contrast wait:100",
    "theme-light": "theme:light wait:100",
    "rx": "rx:9991234,91,g wait:300",
    "typing": "4 3 8 9",
    "save": EDIT,
    "save-zone": EDIT + " ok down",
    "start": "splash:boot",
    "auto": "menu- wait:900 4 3 8 9 5 ok wait:3000",
    "auto-heard": "menu- wait:900 4 3 8 9 5 ok wait:3000 autohear:ysf wait:1000",
    "auto-menu": "menu- wait:900 4 3 8 9 5 ok wait:3000 ok",
    "auto-ask": "menu- wait:900 4 3 8 9 5 ok wait:3000 ok down ok back autohear:ysf wait:2000",
    # only in the composed pictures
    "_saved": EDIT + " ok down ok wait:700",
    "_keys": "menu- menu- wait:300 down down down down ok down down wait:100",
}
SHEETS = {
    "modes": ["dmr", "dstar", "fm", "m17", "nxdn", "p25", "ysf", "chan", "zones", "setup"],
    "save": ["typing", "save", "save-zone", "_saved"],
    "quick": ["start", "quick", "dual", "hold-keys"],
    "radio": ["radio", "radio-meter", "meter"],
    "air": ["air", "air-meter"],
    "fall": ["meter", "fall"],
    "scan": ["hearing-cc", "freq-scan", "freq-scan-zone"],
    "auto": ["auto", "auto-heard", "auto-menu", "auto-ask"],
    "sat": ["sat-passes", "sat-track", "sat-position", "sat-utc"],
}


def main():
    sim = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        for name, script in SHOTS.items():
            out = pathlib.Path(tmp) / f"{name}.png" if name[0] == "_" else DOCS / "images" / f"{name}.png"
            subprocess.run([sim, "--geom", "240x320i10x5", "--map", "M", "--scale", "2", "--script", script,
                            "--out", out], check=True, stdout=subprocess.DEVNULL, cwd=sim.parent)
        for sheet, names in SHEETS.items():
            cols = min(5, len(names))
            rows = (len(names) + cols - 1) // cols
            pic = Image.new("RGB", (12 + cols * 232, 12 + rows * 322), "#555")
            for i, name in enumerate(names):
                src = (pathlib.Path(tmp) if name[0] == "_" else DOCS / "images") / f"{name}.png"
                shot = Image.open(src).convert("RGB").resize((220, 310), Image.NEAREST)
                pic.paste(shot, (12 + i % cols * 232, 12 + i // cols * 322))
            pic.save(DOCS / f"{sheet}.png")


main()
