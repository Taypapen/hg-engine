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
MACHINE_MOVES_C = ROOT / "data/MachineMoves.c"
ITEM_H = ROOT / "include/constants/item.h"
OUT = ROOT / "src/randomizer_tables.c"

# species that can be replaced but are never chosen as a replacement
# Unown needs its form picked by the encounter code
NEVER_REPLACEMENT = {"SPECIES_NONE", "SPECIES_EGG", "SPECIES_BAD_EGG", "SPECIES_UNOWN"}

# species left alone when they would be replaced (e.g. special form handling)
NEVER_REPLACED = {"SPECIES_NONE", "SPECIES_EGG", "SPECIES_BAD_EGG", "SPECIES_UNOWN"}


PECHARUNT = 1075  # the last canonical species; ids past it are forms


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

# moves with more than this much base power are not learned before STRONG_MOVE_MIN_LEVEL (see Randomizer_RandomizeLearnset)
STRONG_MOVE_POWER = 100

MOVE_INFO_POOL = 0x20
MOVE_INFO_DAMAGING = 0x40
MOVE_INFO_RELIABLE_ATTACK = 0x80
MOVE_INFO_TYPE_MASK = 0x1F


def load_numeric_defines(path, prefix):
    out = {}
    for m in re.finditer(r"^#define\s+(" + prefix + r"\w+)\s+(\d+)\s*(?://.*)?$", path.read_text(), re.M):
        out[m.group(1)] = int(m.group(2))
    return out


def load_family_roots(ids, max_species, regional):
    """returns {species id: lowest species id in its evolution family}, built from the edges in data/Evolutions.c

    a regional form evolving into MON_WITH_FORM(X, n) goes to X's form with the same suffix (e.g. RATICATE_ALOLAN), other
    evolutions of forms of the same species stay with the base species"""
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

    def in_pool(name):
        return name in ids and (ids[name] <= PECHARUNT or name in regional)

    text = EVOLUTIONS_C.read_text()
    parts = re.split(r"^\s*\[(SPECIES_\w+)\]\s*=\s*\{", text, flags=re.M)
    for name, body in zip(parts[1::2], parts[2::2]):
        if not in_pool(name):
            continue
        find(ids[name])
        suffix = re.search(r"_(ALOLAN|GALARIAN|HISUIAN|PALDEAN)$", name)
        for m in re.finditer(r"\{\s*EVO_(?!NONE)\w+\s*,[^,]+,\s*(?:MON_WITH_FORM\(\s*)?(SPECIES_\w+)", body):
            target = m.group(1)
            if suffix and target + "_" + suffix.group(1) in regional:
                target = target + "_" + suffix.group(1)
            if in_pool(target):
                union(ids[name], ids[target])
    pool_ids = [i for n, i in ids.items() if in_pool(n)]
    return {i: find(i) for i in pool_ids}


def load_machine_info(move_info):
    """HM moves, how many moves a randomized TM can teach, and which item's icon to borrow for each move type

    returns (hm_moves, tm_move_count, icon_items) where icon_items[machine class][type] is the lowest TM (class 0) or TR
    (class 1) item id whose vanilla move has that type, or 0
    """
    move_ids = load_numeric_defines(MOVES_H, "MOVE_")
    item_ids = load_numeric_defines(ITEM_H, "ITEM_")
    entries = re.findall(r"(MOVE_\w+)\s*,\s*//\s*((?:TM|TR|HM)\w+)", MACHINE_MOVES_C.read_text())

    hm_moves = [move_ids[m] for m, label in entries if label.startswith("HM")]
    eligible = [i for i, v in move_info.items() if v & MOVE_INFO_POOL and i not in hm_moves]

    icon_items = [[0] * 20, [0] * 20]
    for move, label in entries:
        item = item_ids.get("ITEM_" + label)
        if label.startswith("HM") or item is None or move_ids.get(move) not in move_info:
            continue
        cls = 1 if label.startswith("TR") else 0
        mtype = move_info[move_ids[move]] & MOVE_INFO_TYPE_MASK
        if icon_items[cls][mtype] == 0 or item < icon_items[cls][mtype]:
            icon_items[cls][mtype] = item
    return hm_moves, len(eligible), icon_items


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


STRONG_MOVES = set()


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
        # placeholder moves (MOVE_468 ...) have no real name
        move_name = re.search(r'\.name\s*=\s*"([^"]*)"', body)
        placeholder = bool(move_name and re.fullmatch(r"MOVE_\d+", move_name.group(1)))

        damaging = split != "SPLIT_STATUS"
        # Z-moves and Max moves have 1 PP; they, banned moves and unimplemented moves are out of the pool
        in_pool = (pp > 1 and not unimplemented and not placeholder and name not in BANNED_MOVES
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
        if power > STRONG_MOVE_POWER:
            STRONG_MOVES.add(ids[name])
    return info


def load_species_ids():
    """species constants, including the ones defined as '(OTHER_CONSTANT + n)' (regional forms and other forms)"""
    raw = {}
    for m in re.finditer(r"^#define\s+(\w+)\s+(.+?)\s*(?://.*)?$", SPECIES_H.read_text(), re.M):
        raw[m.group(1)] = m.group(2)
    ids = {}
    for _ in range(50):
        progress = False
        for name, expr in raw.items():
            if name in ids or not name.startswith("SPECIES_") and not name.startswith("MAX_") and not name.startswith("NUM_"):
                continue
            tokens = re.findall(r"[A-Za-z_]\w*", expr)
            if all(t in ids for t in tokens) and re.fullmatch(r"[\w\s+()\-]+", expr):
                try:
                    ids[name] = int(eval(expr, {"__builtins__": {}}, dict(ids)))
                    progress = True
                except Exception:
                    pass
        if not progress:
            break
    return {n: v for n, v in ids.items() if n.startswith("SPECIES_")}


# forms that are separate Pokémon in the randomizer: the regional forms
REGIONAL_PATTERN = re.compile(r"SPECIES_\w+_(?:ALOLAN|GALARIAN|HISUIAN)|SPECIES_WOOPER_PALDEAN|SPECIES_TAUROS_(?:COMBAT|BLAZE|AQUA)")


def regional_species(ids):
    return {n for n in ids if REGIONAL_PATTERN.fullmatch(n) and "_ZEN_MODE" not in n and "_LARGE" not in n}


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

    # base species and the regional forms; the other forms past Pecharunt are left alone by the runtime code
    regional = regional_species(ids)
    base = {n: i for n, i in ids.items()
            if 0 < i and (i <= pecharunt or n in regional) and n in bst and not is_placeholder(n, bst[n])}
    max_species = max(base.values())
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
    bst_by_id = [0] * (max_species + 1)
    for n, i in by_id:
        if n not in NEVER_REPLACED:
            bst_by_id[i] = bst[n]
    roots = load_family_roots(ids, pecharunt, regional)
    root_table = [0] + [roots.get(i, i) for i in range(1, max_species + 1)]

    # these two tables are only read a few entries at a time, so they live in a ROM data table (code addon 9_22)
    # instead of the nearly full code region
    species_lines = [
        "// GENERATED by scripts/gen_randomizer_tables.py from data/Species.c and data/Evolutions.c -- do not edit by hand.",
        '#include "types.h"',
        '#include "randomizer_tables.h"',
        "",
        "// base stat total by species id (0 = never replaced), then the lowest species id of each evolution family",
        "const struct RandomizerSpeciesData {",
        "    u16 bst[RANDOMIZER_MAX_SPECIES + 1];",
        "    u16 familyRoot[RANDOMIZER_MAX_SPECIES + 1];",
        "} sRandomizerSpeciesData = {",
        "    .bst = {",
    ]
    for start in range(0, len(bst_by_id), 12):
        species_lines.append("        " + ", ".join(str(v) for v in bst_by_id[start:start + 12]) + ",")
    species_lines += ["    },", "    .familyRoot = {"]
    for start in range(0, len(root_table), 12):
        species_lines.append("        " + ", ".join(str(v) for v in root_table[start:start + 12]) + ",")
    species_lines += ["    },", "};", ""]
    (ROOT / "data/RandomizerSpecies.c").write_text("\n".join(species_lines))

    move_info = load_move_info()
    max_move = max(move_info)
    lines.append("// per move: bits 0-4 type, 0x20 usable in randomized learnsets, 0x40 damaging, 0x80 reliable starting attack")
    lines.append(f"const u8 gRandomizerMoveInfo[RANDOMIZER_MAX_MOVE + 1] = {{")
    table = [move_info.get(i, 0) for i in range(max_move + 1)]
    for start in range(0, len(table), 16):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in table[start:start + 16]) + ",")
    lines.append("};")
    lines.append("")

    lines.append("// bit per move: base power over 100, which a Pokemon does not learn before level 20")
    lines.append("const u8 gRandomizerStrongMoves[(RANDOMIZER_MAX_MOVE + 8) / 8] = {")
    strong = bytearray((max_move + 8) // 8)
    for m in STRONG_MOVES:
        strong[m >> 3] |= 1 << (m & 7)
    for start in range(0, len(strong), 16):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in strong[start:start + 16]) + ",")
    lines.append("};")
    lines.append("")

    hm_moves, tm_move_count, icon_items = load_machine_info(move_info)
    assert tm_move_count <= 1024, "the TM move permutation works on 10 bits"
    lines.append("// moves taught by the HMs; randomized TMs never teach these")
    lines.append(f"const u16 gRandomizerHmMoves[{len(hm_moves)}] = {{ " + ", ".join(str(m) for m in hm_moves) + " };")
    lines.append("")
    lines.append("// per machine class (0 = TM, 1 = TR) and move type, the item whose icon a randomized TM borrows (0 = keep its own)")
    lines.append("const u16 gRandomizerMachineIconItem[2][20] = {")
    for row in icon_items:
        lines.append("    { " + ", ".join(str(v) for v in row) + " },")
    lines.append("};")
    lines.append("")

    OUT.write_text("\n".join(lines))

    max_ability = max(load_numeric_defines(ABILITY_H, "ABILITY_").values())
    print(f"{len(hm_moves)} HM moves, {tm_move_count} moves a TM can teach; icon donors TM: "
          f"{sum(1 for v in icon_items[0] if v)}/18 types, TR: {sum(1 for v in icon_items[1] if v)}/18")
    header = ROOT / "include/randomizer_tables.h"
    header.write_text(
        "// GENERATED by scripts/gen_randomizer_tables.py -- do not edit by hand.\n"
        "#ifndef RANDOMIZER_TABLES_H\n"
        "#define RANDOMIZER_TABLES_H\n\n"
        f"#define RANDOMIZER_MAX_BASE_SPECIES {pecharunt}\n"
        f"#define RANDOMIZER_MAX_SPECIES {max_species}\n"
        f"#define RANDOMIZER_MAX_MOVE {max_move}\n"
        f"#define RANDOMIZER_SPECIES_BST_OFFSET 0\n"
        f"#define RANDOMIZER_SPECIES_FAMILY_OFFSET {(max_species + 1) * 2}\n"
        f"#define RANDOMIZER_MAX_ABILITY {max_ability}\n"
        f"#define RANDOMIZER_NUM_HM_MOVES {len(hm_moves)}\n"
        f"#define RANDOMIZER_TM_MOVE_COUNT {tm_move_count}\n\n"
        "#endif // RANDOMIZER_TABLES_H\n"
    )
    usable = sum(1 for v in table if v & MOVE_INFO_POOL)
    reliable = sum(1 for v in table if v & MOVE_INFO_RELIABLE_ATTACK)
    print(f"{usable} usable moves, {reliable} reliable starting attacks (of {max_move} move ids)")
    families = len(set(roots.values()))
    print(f"{families} evolution families, abilities 1-{max_ability}")
    print(f"{len(base)} base species, {len(pool)} in the replacement pool "
          f"(BST {pool[0][0]}-{pool[-1][0]}), wrote {OUT.relative_to(ROOT)} and data/RandomizerSpecies.c")


if __name__ == "__main__":
    sys.exit(main())
