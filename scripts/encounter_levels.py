#!/usr/bin/env python3
"""List and change the levels of wild encounters in data/Encounters.c.

    python3 scripts/encounter_levels.py list [FILTER]        e.g. list ROUTE_32, list SPROUT
    python3 scripts/encounter_levels.py set AREA LEVEL       e.g. set R29_ROUTE_29 8

AREA is the part of the ENCDATA_ name that matches exactly one area (R29_ROUTE_29, T22_VIOLET_CITY, D15R0102_SPROUT_TOWER_2F, ...).
`set` gives every slot of the area (grass, surf, rock smash, all rods) that level; empty slots stay empty.
"""
import re
import sys
from pathlib import Path

PATH = Path(__file__).resolve().parent.parent / "data/Encounters.c"
HEADER = re.compile(r'^    \[ENCDATA_(\w+)\] = \{$', re.M)


def areas(text):
    heads = list(HEADER.finditer(text))
    for i, h in enumerate(heads):
        yield h.group(1), h.start(), heads[i + 1].start() if i + 1 < len(heads) else len(text)


def levels(body):
    out = []
    for m in re.finditer(r'\.levels = \{\s*([\d, ]+?)\s*\}', body):
        out += [int(x) for x in m.group(1).split(",") if x.strip()]
    for m in re.finditer(r'\{ (\d+), (\d+), SPECIES_(\w+) \}', body):
        if m.group(3) != "NONE":
            out += [int(m.group(1)), int(m.group(2))]
    return [l for l in out if l]


def set_level(body, level):
    def land(m):
        vals = [int(x) for x in m.group(2).split(",") if x.strip()]
        return m.group(1) + ", ".join(str(level if v else 0) for v in vals) + m.group(3)

    body = re.sub(r'(\.levels = \{\s*)([\d, ]+?)(\s*\})', land, body)
    return re.sub(r'\{ (\d+), (\d+), SPECIES_(?!NONE\b)(\w+) \}', lambda m: f"{{ {level}, {level}, SPECIES_{m.group(3)} }}", body)


def main(argv):
    text = PATH.read_text(encoding="utf-8")
    if len(argv) >= 2 and argv[1] == "list":
        flt = argv[2].upper() if len(argv) > 2 else ""
        for name, a, b in areas(text):
            lv = levels(text[a:b])
            if lv and flt in name:
                print(f"{name:55s} levels {min(lv)}-{max(lv)}")
    elif len(argv) == 4 and argv[1] == "set":
        hits = [(n, a, b) for n, a, b in areas(text) if argv[2].upper() in n]
        exact = [h for h in hits if h[0] == argv[2].upper()]
        hits = exact or hits
        if len(hits) != 1:
            sys.exit("matches: " + ", ".join(h[0] for h in hits))
        name, a, b = hits[0]
        PATH.write_text(text[:a] + set_level(text[a:b], int(argv[3])) + text[b:], encoding="utf-8")
        print(f"{name}: all levels -> {argv[3]}")
    else:
        sys.exit(__doc__)


main(sys.argv)
