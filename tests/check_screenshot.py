#!/usr/bin/env python3
"""Checks RB-Term's screenshots from CI and prints them into the log (half size, base64).

    tests/check_screenshot.py picture.png [more.png ...]

A screenshot passes if it isn't blank and shows the Rose colours the demo prints.
"""
import base64
import io
import os
import sys

from PIL import Image, ImageStat

ROSE = [(0xec, 0x7a, 0x98), (0x8f, 0xd6, 0xa5), (0x66, 0x94, 0xd9)]   # red, green, blue in Rose
DAWN = [(0xae, 0x32, 0x49), (0x26, 0x70, 0x4a), (0x34, 0x61, 0xad)]

failed = False
for path in sys.argv[1:]:
    img = Image.open(path).convert("RGB")
    stat = ImageStat.Stat(img)
    spread = max(stat.stddev)
    colours = img.getcolors(1 << 20) or []
    present = {c for _, c in colours}

    def near(target):
        return any(all(abs(c[i] - target[i]) <= 24 for i in range(3)) for c in present)

    want = DAWN if "dawn" in os.path.basename(path) else ROSE
    found = [near(t) for t in want]
    # nothing in Rose or Dawn is a flat middle grey: a lot of it means the system painted over the theme
    grey = sum(n for n, c in colours if max(c) - min(c) <= 3 and 150 <= c[0] <= 205) / (img.width * img.height)
    if grey > 0.01:
        print("FAIL %s: %.0f%% of it is plain grey" % (path, grey * 100))
        failed = True
    if "mac-dawn" in path and any(max(img.getpixel((x, y))) < 90 for x in range(4, 76) for y in range(10, 23)):
        print("FAIL %s: there's writing on the window's buttons" % path)
        failed = True
    ok = spread > 8 and sum(found) >= 2
    print("%s %s: %dx%d, %d colours, contrast %.1f, palette colours found %d of %d"
          % ("ok  " if ok else "FAIL", path, img.width, img.height, len(present), spread, sum(found), len(found)))
    failed |= not ok
    scale = 1 if os.environ.get("SCREENSHOT_FULL") else 2   # full size for the README pictures
    small = img.resize((img.width // scale, img.height // scale), Image.LANCZOS)
    buf = io.BytesIO()
    small.save(buf, "PNG", optimize=True)
    data = base64.b64encode(buf.getvalue()).decode()
    print("SCREENSHOT %s BEGIN" % os.path.basename(path))
    for i in range(0, len(data), 4000):
        print(data[i:i + 4000])
    print("SCREENSHOT %s END" % os.path.basename(path))
sys.exit(1 if failed else 0)
