#!/usr/bin/env python3
"""Makes src/core/palettes.inc from palette/edx-rose.json (the E_DX Rose palette).

    python3 tools/gen_palettes.py           write it
    python3 tools/gen_palettes.py --check   fail if it is out of date (CI)

RB-Term's Rose and Rose Dawn colours come from here, so they match RBiPlaneDE and
every other E_DX Rose port.
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ANSI = ["black", "red", "green", "yellow", "blue", "magenta", "cyan", "white",
        "brightBlack", "brightRed", "brightGreen", "brightYellow", "brightBlue", "brightMagenta", "brightCyan", "brightWhite"]


def colours(data, variant=None):
    v = next((x for x in data.get("variants", []) if x["id"] == variant), None) if variant else None
    c = {}
    for g in data["groups"]:
        for col in g["colors"]:
            c[col["id"]] = (v["colors"].get(col["id"]) if v else None) or col["hex"]
    for role, target in data["roles"].items():
        c[role] = c[target]
    return c, (v["ansi"] if v else data["ansi"])


def rgb(hex_):
    return "{0x%s, 0x%s, 0x%s}" % (hex_[1:3], hex_[3:5], hex_[5:7])


def block(name, title, c, ansi, dark):
    fields = [
        ("ansi", "{" + ", ".join(rgb(ansi[k]) for k in ANSI) + "}"),
        ("foreground", rgb(c["text"])), ("background", rgb(c["background"])),
        ("cursor", rgb(c["cursor"])), ("cursorText", rgb(c["background"])),
        ("selection", rgb(c["selection"])), ("selectionText", rgb(c["selectionText"])),
        ("surface", rgb(c["surface"])), ("raised", rgb(c["raised"])), ("frame", rgb(c["frame"])),
        ("border", rgb(c["border"])), ("accent", rgb(c["accent"])), ("accentStrong", rgb(c["accentStrong"])),
        ("textMuted", rgb(c["textMuted"])), ("textBright", rgb(c["textBright"])),
    ]
    body = ",\n".join("    /* %s */ %s" % (k, v) for k, v in fields)
    return 'inline const Palette %s = {\n    "%s", %s,\n%s\n};\n' % (name, title, "true" if dark else "false", body)


def main():
    data = json.loads((ROOT / "palette" / "edx-rose.json").read_text(encoding="utf-8"))
    rose, rose_ansi = colours(data)
    dawn, dawn_ansi = colours(data, "dawn")
    out = ("// Made by tools/gen_palettes.py from palette/edx-rose.json (E_DX Rose %s). Do not edit.\n"
           "// https://github.com/Edx-X11/E_DX-Rose (MIT)\n\n" % data["version"])
    out += block("kRose", "Rose", rose, rose_ansi, True) + "\n" + block("kRoseDawn", "Rose Dawn", dawn, dawn_ansi, False)
    path = ROOT / "src" / "core" / "palettes.inc"
    if "--check" in sys.argv:
        if not path.exists() or path.read_text(encoding="utf-8") != out:
            print("src/core/palettes.inc is out of date: run python3 tools/gen_palettes.py")
            return 1
        print("src/core/palettes.inc is up to date")
        return 0
    path.write_text(out, encoding="utf-8")
    print("wrote", path.relative_to(ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
