#!/usr/bin/env python3
"""Scale the levels of trainer Pokemon in data/Trainers.c to the area they are in.

    python3 scripts/scale_trainers.py [--apply]

Without --apply it only prints the planned changes. scripts/trainer_locations.json says where each trainer is (a map name, or
"script:MAP" for a battle started from a script); it was built from the dumped map events and scripts.

Rules (the ace is the highest level Pokemon; the others keep their distance below it, never under level 2):
  - regular trainer: ace is 1 above the area's wild level (2 above for a party of 3 or more)
  - Team Rocket executives: ace is 3 above the area's wild level
  - regular gym trainer: ace is the gym leader's lowest level
  - only Johto up to the Elite Four (no Kanto, no Giovanni)
  - rivals, gym leaders, Kimono Girls and other special battles are left alone, apart from OVERRIDES
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TRAINERS = ROOT / "data/Trainers.c"
LOCATIONS = json.loads((ROOT / "scripts/trainer_locations.json").read_text())

# wild level of each area, as set in data/Encounters.c (scripts/encounter_levels.py); areas without wild Pokemon use the nearest one
AREA_LEVEL = {
    "R30": 8, "R31": 8, "D15R0101": 9, "D15R0102": 9, "D15R0103": 9, "R32": 13,  # the trainers can only be reached after the first gym, so the post-badge level (the wild Pokemon there are 10)
   
    "D24R0101": 13, "D25R0101": 13, "D25R0102": 13, "D25R0103": 13, "R33": 13, "D26R0102": 13,
    "D22R0101": 17, "R34": 17, "R35": 17, "D37R0102": 17,
    "D18R0101": 20, "R36": 20, "R37": 20, "T27R0501": 20,
    "D27R0102": 25, "D27R0104": 25, "D27R0105": 25, "D27R0106": 25, "R38": 25, "R39": 25, "W40": 25, "W41": 25,
    "R42": 29, "D38R0102": 29, "D38R0103": 29, "D38R0104": 29, "R47": 29,
    "R43": 32, "R44": 32, "T29": 32, "D35R0102": 32, "D35R0103": 32, "D35R0104": 32,
    "D23R0101": 36, "D23R0102": 36, "D23R0103": 36, "D23R0104": 36, "D23R0105": 36, "D23R0106": 36,
    "D37R0104": 36, "D37R0105": 36, "R45": 36, "R46": 36, "D44R0102": 36,
    "R26": 42, "R27": 42, "D43R0101": 45, "D43R0102": 45, "D43R0103": 45,
}
# gym map -> gym leader trainer id
GYMS = {"T22GYM0101": 20, "T23GYM0102": 21, "T25GYM0101": 30, "T27GYM0101": 31, "T24GYM0101": 34, "T28GYM0101": 32,
        "T28GYM0102": 32, "T30GYM0101": 35}
SKIP_CLASSES = re.compile(r"^(RIVAL|LEADER_\w+|PASSERBY|KIMONO_GIRL|MYSTERY_MAN|PKMN_TRAINER|ELITE\w*|CHAMPION\w*)$")
ROCKET_BOSS_CLASSES = re.compile(r"^(EXECUTIVE_\w+|ROCKET_BOSS)$")
# trainer id -> new levels (a list for the whole party) or a function of the old levels
OVERRIDES = {
    43: lambda lv: [8] * len(lv), 51: lambda lv: [8] * len(lv), 52: lambda lv: [8] * len(lv),  # Sprout Tower Sages Chow, Nico, Edmond
    53: lambda lv: [9] * len(lv), 54: lambda lv: [9] * len(lv), 55: lambda lv: [9] * len(lv),  # Jin, Troy, Neal
    290: lambda lv: [10, 10, 11],  # the Elder
    20: lambda lv: [10 if l == min(lv) and i == lv.index(l) else l for i, l in enumerate(lv)],  # Falkner's lowest Pokemon
}


def shift(levels, ace):
    top = max(levels)
    return [max(2, ace - (top - l)) for l in levels]


def main():
    apply = "--apply" in sys.argv
    text = TRAINERS.read_text(encoding="utf-8")
    heads = list(re.finditer(r"^    \[(\d+)\] = \{$", text, re.M))
    info = {}
    for i, h in enumerate(heads):
        a, b = h.start(), heads[i + 1].start() if i + 1 < len(heads) else len(text)
        body = text[a:b]
        info[int(h.group(1))] = dict(
            a=a, b=b, name=re.search(r'\.name = "([^"]*)"', body).group(1),
            cls=(re.search(r"TRAINERCLASS_(\w+)", body) or [0, "?"])[1],
            levels=[int(x) for x in re.findall(r"\.level = (\d+),", body)])

    new = {}
    # leaders first: gym trainers follow the leader's lowest level
    for tid, fn in OVERRIDES.items():
        new[tid] = fn(info[tid]["levels"])
    leader_low = {g: min(new.get(l, info[l]["levels"])) for g, l in GYMS.items()}

    for tid, t in info.items():
        zones = [z.replace("script:", "") for z in LOCATIONS.get(str(tid), [])]
        if tid in new or SKIP_CLASSES.match(t["cls"]) or not zones or not t["levels"]:
            continue
        gym = next((z for z in zones if z in GYMS), None)
        if gym:
            new[tid] = shift(t["levels"], leader_low[gym])
            continue
        wild = next((AREA_LEVEL[z] for z in zones if z in AREA_LEVEL), None)
        if wild is None:
            continue
        if ROCKET_BOSS_CLASSES.match(t["cls"]):
            ace = wild + 3
        else:
            ace = wild + (2 if len(t["levels"]) >= 3 else 1)
        new[tid] = shift(t["levels"], ace)
        if tid == 18:  # Justin: the low level Magikarp are 3 below the high level one
            new[tid] = [ace if l == max(t["levels"]) else ace - 3 for l in t["levels"]]

    changed = {t: lv for t, lv in new.items() if lv != info[t]["levels"]}
    for tid in sorted(changed, key=lambda t: (min(info[t]["levels"]), t)):
        t = info[tid]
        print(f"{tid:4d} {t['name']:14s} {t['cls']:16s} {','.join(map(str, t['levels'])):>20s} -> {','.join(map(str, changed[tid]))}   {LOCATIONS.get(str(tid), ['?'])[0]}")
    print(f"{len(changed)} trainers change")
    if apply:
        for tid in sorted(changed, reverse=True):
            t = info[tid]
            body = text[t["a"]:t["b"]]
            it = iter(changed[tid])
            body = re.sub(r"(\.level = )\d+(,)", lambda m: m.group(1) + str(next(it)) + m.group(2), body)
            text = text[:t["a"]] + body + text[t["b"]:]
        TRAINERS.write_text(text, encoding="utf-8")


main()
