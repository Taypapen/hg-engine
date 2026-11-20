#!/usr/bin/env python3
"""List and change the levels of trainer Pokemon in data/Trainers.c.

    python3 scripts/trainer_levels.py list [NAME_OR_CLASS_FILTER]   e.g. list Falkner, list RIVAL, list Silver
    python3 scripts/trainer_levels.py set TRAINER_ID SLOT LEVEL      e.g. set 495 0 8   (slot 0 is the first Pokemon)

Trainer ids are the numbers in data/Trainers.c ([495] = {...}) and in asm/include/trainers.inc (TRAINER_PASSERBY_BOY = 495).
To find which trainer a battle uses, grep the scripts for the trainer_battle command.
"""
import re
import sys
from pathlib import Path

PATH = Path(__file__).resolve().parent.parent / "data/Trainers.c"
HEADER = re.compile(r'^    \[(\d+)\] = \{$', re.M)


def trainers(text):
    heads = list(HEADER.finditer(text))
    for i, h in enumerate(heads):
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        yield int(h.group(1)), h.start(), end


def main(argv):
    text = PATH.read_text(encoding="utf-8")
    if len(argv) >= 2 and argv[1] == "list":
        flt = argv[2].lower() if len(argv) > 2 else ""
        for tid, a, b in trainers(text):
            body = text[a:b]
            name = re.search(r'\.name = "([^"]*)"', body).group(1)
            cls = re.search(r'\.trainerClass = TRAINERCLASS_(\w+)', body)
            cls = cls.group(1) if cls else "?"
            if flt and flt not in name.lower() and flt not in cls.lower():
                continue
            mons = re.findall(r'\.level = (\d+),\s*\.species = SPECIES_(\w+)', body)
            print(f"{tid:4d} {name:12s} {cls:14s} " + ", ".join(f"[{i}] {s} Lv{l}" for i, (l, s) in enumerate(mons)))
    elif len(argv) == 5 and argv[1] == "set":
        tid, slot, level = int(argv[2]), int(argv[3]), int(argv[4])
        for t, a, b in trainers(text):
            if t == tid:
                body = text[a:b]
                ms = list(re.finditer(r'(\.level = )(\d+)(,\s*\.species = SPECIES_\w+)', body))
                if slot >= len(ms):
                    sys.exit(f"trainer {tid} has {len(ms)} Pokemon")
                m = ms[slot]
                body = body[:m.start(2)] + str(level) + body[m.end(2):]
                PATH.write_text(text[:a] + body + text[b:], encoding="utf-8")
                print(f"trainer {tid} slot {slot}: level {m.group(2)} -> {level}")
                return
        sys.exit(f"no trainer {tid}")
    else:
        sys.exit(__doc__)


main(sys.argv)
