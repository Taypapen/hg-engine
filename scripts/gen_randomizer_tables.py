#!/usr/bin/env python3
"""Generate src/randomizer_tables.c from data/Species.c.

The in-game randomizer (src/randomizer.c) needs the base stat total (BST) of every
species and a list of species sorted by BST so it can pick a replacement of similar
strength without scanning the whole species list at runtime.

Run from the repo root after changing base stats or the exclusion list below:

    python3 scripts/gen_randomizer_tables.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SPECIES_H = ROOT / "include/constants/species.h"
SPECIES_C = ROOT / "data/Species.c"
MOVES_H = ROOT / "include/constants/moves.h"
MOVES_C = ROOT / "data/Moves.c"
POKEMON_H = ROOT / "include/constants/pokemon.h"
EVOLUTIONS_C = ROOT / "data/Evolutions.c"
ABILITY_H = ROOT / "include/constants/ability.h"
OUT = ROOT / "src/randomizer_tables.c"

# species that can be replaced but are never chosen as a replacement
# Unown needs its form picked by the encounter code
NEVER_REPLACEMENT = {"SPECIES_NONE", "SPECIES_EGG", "SPECIES_BAD_EGG", "SPECIES_UNOWN"}

# species left alone when they would be replaced (e.g. special form handling)
NEVER_REPLACED = {"SPECIES_NONE", "SPECIES_EGG", "SPECIES_BAD_EGG", "SPECIES_UNOWN"}


def is_placeholder(name, base_stat_total):
    # unused filler slots are named SPECIES_<number> and have all-zero stats
    return base_stat_total == 0 or re.fullmatch(r"SPECIES_\d+", name) is not None


# moves that never appear in a randomized learnset
BANNED_MOVES = {
    # one-hit KO moves
    "MOVE_FISSURE", "MOVE_GUILLOTINE", "MOVE_HORN_DRILL", "MOVE_SHEER_COLD",
    "MOVE_DRAGON_RAGE",
    "MOVE_STRUGGLE", "MOVE_STRUGGLE_BUG",
    # fail for anything but the species they were made for
    "MOVE_AURA_WHEEL", "MOVE_HYPERSPACE_FURY", "MOVE_DARK_VOID",
}

# real attacks that are poor guaranteed starting moves because they need a setup or situation
SITUATIONAL_ATTACKS = {
    "MOVE_EXPLOSION", "MOVE_SELF_DESTRUCT", "MOVE_MISTY_EXPLOSION", "MOVE_FAKE_OUT",
    "MOVE_FIRST_IMPRESSION", "MOVE_FOCUS_PUNCH", "MOVE_DREAM_EATER", "MOVE_LAST_RESORT",
    "MOVE_BELCH", "MOVE_SPIT_UP", "MOVE_SUCKER_PUNCH", "MOVE_SYNCHRONOISE", "MOVE_SNORE",
    "MOVE_STEEL_ROLLER", "MOVE_COUNTER", "MOVE_MIRROR_COAT", "MOVE_ME_FIRST", "MOVE_NATURAL_GIFT",
    "MOVE_METAL_BURST", "MOVE_BIDE", "MOVE_ENDEAVOR", "MOVE_SKY_DROP",
}

# a reliable starting attack has at least this much base power
RELIABLE_ATTACK_MIN_POWER = 40

MOVE_INFO_POOL = 0x20
MOVE_INFO_DAMAGING = 0x40
MOVE_INFO_RELIABLE_ATTACK = 0x80
MOVE_INFO_TYPE_MASK = 0x1F


def load_numeric_defines(path, prefix):
    out = {}
    for m in re.finditer(r"^#define\s+(" + prefix + r"\w+)\s+(\d+)\s*(?://.*)?$", path.read_text(), re.M):
        out[m.group(1)] = int(m.group(2))
    return out


def load_family_roots(ids, max_species):
    """returns {species id: lowest species id in its evolution family}, built from the edges in data/Evolutions.c"""
    parent = {}

    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[max(ra, rb)] = min(ra, rb)

    text = EVOLUTIONS_C.read_text()
    parts = re.split(r"^\s*\[(SPECIES_\w+)\]\s*=\s*\{", text, flags=re.M)
    for name, body in zip(parts[1::2], parts[2::2]):
        if name not in ids or ids[name] > max_species:
            continue
        find(ids[name])
        for m in re.finditer(r"\{\s*EVO_(?!NONE)\w+\s*,[^,]+,\s*(SPECIES_\w+)\s*\}", body):
            target = m.group(1)
            if target in ids and 0 < ids[target] <= max_species:
                union(ids[name], ids[target])
    return {i: find(i) for i in range(1, max_species + 1)}


def load_config_values():
    """simple '#define NAME 1' style values from config.h, used to resolve config-dependent move fields"""
    values = {}
    for m in re.finditer(r"^#define\s+(\w+)\s+(\d+)\s*(?://.*)?$", (ROOT / "include/config.h").read_text(), re.M):
        values[m.group(1)] = int(m.group(2))
    return values


def move_field(body, name, config):
    """value text of '.name = ...,' with '((MACRO) ? (a) : (b))' resolved against config.h"""
    m = re.search(r"\." + name + r"\s*=\s*(.*?),\s*$", body, re.M)
    if not m:
        raise ValueError(f"no .{name} in move entry")
    expr = m.group(1).strip()
    t = re.fullmatch(r"\(\((\w+)\)\s*\?\s*\((\w+)\)\s*:\s*\((\w+)\)\)", expr)
    if t:
        return t.group(2) if config.get(t.group(1), 0) else t.group(3)
    return expr


def load_move_info():
    """returns {move id: info byte} for every move defined with a plain number"""
    ids = load_numeric_defines(MOVES_H, "MOVE_")
    types = load_numeric_defines(POKEMON_H, "TYPE_")
    config = load_config_values()
    text = MOVES_C.read_text()
    info = {}
    parts = re.split(r"^\s*\[(MOVE_\w+)\]\s*=\s*\{", text, flags=re.M)
    for name, body in zip(parts[1::2], parts[2::2]):
        if name not in ids or ids[name] == 0:
            continue
        data = re.search(r"\.data\s*=\s*\{(.*?)\}", body, re.S)
        flags = re.search(r"\.flags\s*=\s*([^,]*),", body)
        if not data:
            continue
        d = data.group(1)
        split = move_field(d, "split", config)
        power = int(move_field(d, "power", config))
        pp = int(move_field(d, "pp", config))
        mtype = types[move_field(d, "type", config)]
        unimplemented = bool(flags and "FLAG_UNUSABLE_UNIMPLEMENTED" in flags.group(1))

        damaging = split != "SPLIT_STATUS"
        # Z-moves and Max moves have 1 PP; they, banned moves and unimplemented moves are out of the pool
        in_pool = (pp > 1 and not unimplemented and name not in BANNED_MOVES
                   and not name.startswith("MOVE_MAX_"))
        reliable = in_pool and damaging and power >= RELIABLE_ATTACK_MIN_POWER and name not in SITUATIONAL_ATTACKS

        value = mtype & MOVE_INFO_TYPE_MASK
        if in_pool:
            value |= MOVE_INFO_POOL
        if damaging:
            value |= MOVE_INFO_DAMAGING
        if reliable:
            value |= MOVE_INFO_RELIABLE_ATTACK
        info[ids[name]] = value
    return info


def load_species_ids():
    ids = {}
    for m in re.finditer(r"^#define\s+(SPECIES_\w+)\s+(\d+)\s*(?://.*)?$", SPECIES_H.read_text(), re.M):
        ids[m.group(1)] = int(m.group(2))
    return ids


def load_bst():
    text = SPECIES_C.read_text()
    bst = {}
    # each entry looks like "[SPECIES_X] = {" ... ".baseStats = { .hp = N, ... }"
    parts = re.split(r"^\s*\[(SPECIES_\w+)\]\s*=\s*\{", text, flags=re.M)
    for name, body in zip(parts[1::2], parts[2::2]):
        m = re.search(r"\.baseStats\s*=\s*\{(.*?)\}", body, re.S)
        if not m:
            continue
        stats = [int(v) for v in re.findall(r"=\s*(\d+)", m.group(1))]
        if len(stats) == 6:
            bst[name] = sum(stats)
    return bst


def main():
    ids = load_species_ids()
    bst = load_bst()
    pecharunt = ids["SPECIES_PECHARUNT"]

    # only base species; forms past Pecharunt are left alone by the runtime code
    base = {n: i for n, i in ids.items()
            if 0 < i <= pecharunt and n in bst and not is_placeholder(n, bst[n])}
    by_id = sorted(base.items(), key=lambda kv: kv[1])

    # species that can be picked as a replacement are the ones with a nonzero entry in the base stat total table
    pool = sorted(
        ((bst[n], i, n) for n, i in base.items() if n not in NEVER_REPLACEMENT),
        key=lambda t: (t[0], t[1]),
    )
    assert {n for n in base if n not in NEVER_REPLACEMENT} == {n for n in base if n not in NEVER_REPLACED}, \
        "NEVER_REPLACED and NEVER_REPLACEMENT must match: the runtime treats a zero base stat total as both"

    lines = []
    lines.append("// GENERATED by scripts/gen_randomizer_tables.py from data/Species.c -- do not edit by hand.")
    lines.append("// regenerate after changing base stats or the exclusion lists in the script.")
    lines.append('#include "randomizer.h"')
    lines.append("")
    lines.append("// base stat total indexed by species id; 0 means the species is never replaced")
    lines.append(f"const u16 gRandomizerBstBySpecies[RANDOMIZER_MAX_SPECIES + 1] = {{")
    bst_by_id = [0] * (pecharunt + 1)
    for n, i in by_id:
        if n not in NEVER_REPLACED:
            bst_by_id[i] = bst[n]
    for start in range(0, len(bst_by_id), 12):
        lines.append("    " + ", ".join(str(v) for v in bst_by_id[start:start + 12]) + ",")
    lines.append("};")
    lines.append("")
    roots = load_family_roots(ids, pecharunt)
    lines.append("// lowest species id in each species' evolution family; abilities are rolled per family so they survive evolving")
    lines.append(f"const u16 gRandomizerFamilyRoot[RANDOMIZER_MAX_SPECIES + 1] = {{")
    root_table = [0] + [roots[i] for i in range(1, pecharunt + 1)]
    for start in range(0, len(root_table), 12):
        lines.append("    " + ", ".join(str(v) for v in root_table[start:start + 12]) + ",")
    lines.append("};")
    lines.append("")

    move_info = load_move_info()
    max_move = max(move_info)
    lines.append("// per move: bits 0-4 type, 0x20 usable in randomized learnsets, 0x40 damaging, 0x80 reliable starting attack")
    lines.append(f"const u8 gRandomizerMoveInfo[RANDOMIZER_MAX_MOVE + 1] = {{")
    table = [move_info.get(i, 0) for i in range(max_move + 1)]
    for start in range(0, len(table), 16):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in table[start:start + 16]) + ",")
    lines.append("};")
    lines.append("")

    OUT.write_text("\n".join(lines))

    max_ability = max(load_numeric_defines(ABILITY_H, "ABILITY_").values())
    header = ROOT / "include/randomizer_tables.h"
    header.write_text(
        "// GENERATED by scripts/gen_randomizer_tables.py -- do not edit by hand.\n"
        "#ifndef RANDOMIZER_TABLES_H\n"
        "#define RANDOMIZER_TABLES_H\n\n"
        f"#define RANDOMIZER_MAX_SPECIES {pecharunt}\n"
        f"#define RANDOMIZER_MAX_MOVE {max_move}\n"
        f"#define RANDOMIZER_MAX_ABILITY {max_ability}\n\n"
        "#endif // RANDOMIZER_TABLES_H\n"
    )
    usable = sum(1 for v in table if v & MOVE_INFO_POOL)
    reliable = sum(1 for v in table if v & MOVE_INFO_RELIABLE_ATTACK)
    print(f"{usable} usable moves, {reliable} reliable starting attacks (of {max_move} move ids)")
    families = len(set(roots.values()))
    print(f"{families} evolution families, abilities 1-{max_ability}")
    print(f"{len(base)} base species, {len(pool)} in the replacement pool "
          f"(BST {pool[0][0]}-{pool[-1][0]}), wrote {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    sys.exit(main())
