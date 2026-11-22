#!/usr/bin/env python3
"""Generate data/RandomizerItems.c and include/randomizer_items.h for the item randomizer.

The item randomizer (src/randomizer.c) replaces the item a ball, hidden item or gift would give with one from a pool,
chosen from the save's seed. The pool and the list of items that may be replaced are too big for the code region, so
they live in a ROM data table (member 9_21 of the code addons archive) that the game reads with
ReadFromNarcMemberByIdPair.

Pool: held items, TMs (not HMs), berries, vitamins/rare candy/PP ups/evolution items, battle X items, escape rope,
and a few valuables. Not in the pool: healing items (potions, revives, status healers, ethers...), repels, Poke Balls, nuggets,
key items, mail, crafting/picnic/event items and unnamed placeholder items.

Run from the repo root after changing item data:

    python3 scripts/gen_randomizer_items.py
"""
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ITEM_H = ROOT / "include/constants/item.h"
ITEMDATA_C = ROOT / "data/itemdata/itemdata.c"
NAMES = ROOT / "data/text/222.txt"
OUT_C = ROOT / "data/RandomizerItems.c"
OUT_H = ROOT / "include/randomizer_items.h"

# items that are never put in the pool even though they match a category
POOL_BLACKLIST = {
    "ITEM_NUGGET",
    "ITEM_HEART_SCALE", "ITEM_ESCAPE_ROPE",  # not found lying around; Escape Rope is sold in shops
    "ITEM_RARE_CANDY",  # infinite and level-cap-sized, the player already has one
    # items that only exist for an evolution that now happens at a level
    "ITEM_TART_APPLE", "ITEM_SWEET_APPLE", "ITEM_SYRUPY_APPLE", "ITEM_CRACKED_POT", "ITEM_CHIPPED_POT",
    "ITEM_AUSPICIOUS_ARMOR", "ITEM_MALICIOUS_ARMOR", "ITEM_BLACK_AUGURITE", "ITEM_PEAT_BLOCK",
    "ITEM_GALARICA_CUFF", "ITEM_GALARICA_WREATH", "ITEM_SCROLL_OF_DARKNESS", "ITEM_SCROLL_OF_WATERS",
    "ITEM_METAL_ALLOY", "ITEM_OVAL_STONE", "ITEM_UNREMARKABLE_TEACUP", "ITEM_MASTERPIECE_TEACUP",
    # Hyper Pomeg to Hyper Roseli Berry have no description or icon
    "ITEM_HYPER_POMEG_BERRY", "ITEM_HYPER_KELPSY_BERRY", "ITEM_HYPER_QUALOT_BERRY", "ITEM_HYPER_HONDEW_BERRY",
    "ITEM_HYPER_GREPA_BERRY", "ITEM_HYPER_TAMATO_BERRY", "ITEM_HYPER_OCCA_BERRY", "ITEM_HYPER_PASSHO_BERRY",
    "ITEM_HYPER_WACAN_BERRY", "ITEM_HYPER_RINDO_BERRY", "ITEM_HYPER_YACHE_BERRY", "ITEM_HYPER_CHOPLE_BERRY",
    "ITEM_HYPER_KEBIA_BERRY", "ITEM_HYPER_SHUCA_BERRY", "ITEM_HYPER_COBA_BERRY", "ITEM_HYPER_PAYAPA_BERRY",
    "ITEM_HYPER_TANGA_BERRY", "ITEM_HYPER_CHARTI_BERRY", "ITEM_HYPER_KASIB_BERRY", "ITEM_HYPER_HABAN_BERRY",
    "ITEM_HYPER_COLBUR_BERRY", "ITEM_HYPER_BABIRI_BERRY", "ITEM_HYPER_CHILAN_BERRY", "ITEM_HYPER_ROSELI_BERRY",
}


def trade_evolution_items():
    """items that trade evolutions used to need (Metal Coat, King's Rock, ...); the Linking Cord replaces them"""
    return set(re.findall(r"EVO_TRADE_ITEM\s*,\s*(ITEM_\w+)", (ROOT / "data/Evolutions.c").read_text()))

# valuables that are worth finding but do not match a category; the other sell-only items are out of the pool
# because the first Poke Balls scene already hands out 99 nuggets
VALUABLES = {
    "ITEM_HEART_SCALE",  # the move reminder wants these
}

# items removed from the pool for being dead or only useful to one Pokemon:
#  - the Macho Brace and Power items, whose EV bonus is gone with battle EVs and which only lower Speed now
#  - nectars (Oricorio), memories (Silvally), drives (Genesect), and the wild battle escape items
POOL_BLACKLIST_PATTERN = re.compile(
    r"ITEM_(HYPER_\w+_BERRY|\w+_MEMORY|\w+_DRIVE|\w+_NECTAR|POKE_DOLL|FLUFFY_TAIL|MACHO_BRACE|POWER_(BRACER|BELT|LENS|BAND|ANKLET|WEIGHT))$")

# share of the pool (out of 100) each category should make up; categories with more items than their share keep every item
SHARES = {
    "held": 34, "tm": 26, "berry": 12, "training": 14,
}

# the item the pool entry gives is limited to a single copy
FORCE_ONE = set()  # every pool item keeps the quantity the gift or ball had
FORCE_ONE_BIT = 0x8000
# bits 12-14 of a pool entry say which category the item is in, for the Game Corner prizes that pick a held item or a TM
CATEGORY_SHIFT = 12
CATEGORY_CODES = {"held": 1, "tm": 2, "berry": 3, "training": 4, "field": 5, "valuable": 6}
ITEM_ID_MASK = 0x0FFF

POCKETS_NEVER_POOL = {"KEY_ITEMS", "BALLS", "MAIL", "FMATERIAL", "FPICNIC", "FOTHER", "FEVENT", "FTREASURE", "FBALL"}
POOL_TARGET = 1300


def dead_machine_items(ids):
    """TMs whose move is banned or unimplemented, i.e. not in the randomizer's move pool"""
    sys.path.insert(0, str(ROOT / "scripts"))
    import gen_randomizer_tables as tables

    usable = tables.load_move_info()
    move_ids = tables.load_numeric_defines(tables.MOVES_H, "MOVE_")
    text = (ROOT / "data/MachineMoves.c").read_text()
    dead = set()
    for move, label in re.findall(r"(MOVE_\w+)\s*,\s*//\s*((?:TM|TR|HM)\w+)", text):
        # the comment names the item constant (ITEM_TM100 and ITEM_TM100_SV are both displayed as "TM100")
        item = "ITEM_" + label
        mid = move_ids.get(move)
        if item in ids and (mid is None or not usable.get(mid, 0) & tables.MOVE_INFO_POOL):
            dead.add(item)
    return dead


def load():
    ids = {m.group(1): int(m.group(2)) for m in re.finditer(r"^#define (ITEM_\w+)\s+(\d+)", ITEM_H.read_text(), re.M)}
    names = NAMES.read_text(encoding="utf-8").split("\n")
    names = [n.strip() for n in names] + [""] * 3000
    parts = re.split(r"^\[([^\]]+)\] =", ITEMDATA_C.read_text(), flags=re.M)
    info = {}
    for name, body in zip(parts[1::2], parts[2::2]):
        name = name.strip()
        if name not in ids:
            continue

        def field(k):
            m = re.search(r"\." + k + r"\s*=\s*([^,\n]+)", body)
            return m.group(1).strip() if m else None

        def flag(k):
            return re.search(r"\." + k + r"\s*=\s*TRUE", body) is not None

        def number(k):
            v = field(k)
            try:
                return int(v, 0)
            except (TypeError, ValueError):
                return 0

        # hold effects are macro names, anything but 0 means the item has one
        hold = field("holdEffect")
        info[ids[name]] = dict(
            name=name,
            label=names[ids[name]],
            pocket=(field("fieldPocket") or "").replace("POCKET_", ""),
            has_hold=hold not in (None, "0"),
            field=number("fieldUseFunc"),
            battle_pocket=field("battlePocket"),
            heal=any(flag(k) for k in (
                "hp_restore", "revive", "revive_all", "slp_heal", "psn_heal", "brn_heal", "frz_heal", "prz_heal",
                "cfs_heal", "inf_heal", "pp_restore", "pp_restore_all")),
            training=any(flag(k) for k in (
                "hp_ev_up", "atk_ev_up", "def_ev_up", "speed_ev_up", "spatk_ev_up", "spdef_ev_up",
                "level_up", "evolve", "pp_up", "pp_max")),
            stages=any(number(k) > 0 for k in (
                "atk_stages", "def_stages", "spatk_stages", "spdef_stages", "speed_stages", "accuracy_stages",
                "critrate_stages")) or flag("guard_spec"),
        )
    return ids, info


def categorize(info):
    pool = collections.defaultdict(list)
    for item, d in sorted(info.items()):
        if item == 0 or item > ITEM_LAST_REAL or not d["label"] or d["label"] in ("???", "-", "None") \
                or d["name"].startswith("ITEM_UNKNOWN") or d["name"] in POOL_BLACKLIST \
                or POOL_BLACKLIST_PATTERN.match(d["name"]):
            continue
        if d["heal"] or d["pocket"] in POCKETS_NEVER_POOL:
            continue
        if d["name"] in VALUABLES:
            pool["valuable"].append(item)
        elif d["pocket"] == "TMHMS":
            if not d["name"].startswith("ITEM_HM"):
                pool["tm"].append(item)
        elif d["pocket"] == "BERRIES":
            pool["berry"].append(item)
        elif d["field"] in (32, 33, 34):
            continue  # mints are not in the pool
        elif d["training"]:
            pool["training"].append(item)
        elif d["stages"] or (d["battle_pocket"] not in (None, "0", "BATTLE_POCKET_NONE")):
            continue  # battle items (X Attack, Guard Spec., ...) are not in the pool
        elif d["name"] == "ITEM_ESCAPE_ROPE":
            pool["field"].append(item)
        elif d["has_hold"]:
            pool["held"].append(item)
    return pool


def build_pool(categories):
    entries = []
    for cat, items in categories.items():
        want = max(len(items), round(POOL_TARGET * SHARES[cat] / 100))
        for i in range(want):
            item = items[i % len(items)]
            entries.append(item | (CATEGORY_CODES[cat] << CATEGORY_SHIFT) | (FORCE_ONE_BIT if cat in FORCE_ONE else 0))
    # interleave so that the order does not matter for how the pool is indexed
    entries.sort(key=lambda e: ((e & ITEM_ID_MASK) * 2654435761) & 0xFFFFFFFF)
    return entries


def main():
    global ITEM_LAST_REAL
    ids, info = load()
    ITEM_LAST_REAL = ids["ITEM_CANARI_BREAD"]
    POOL_BLACKLIST.update(trade_evolution_items())
    categories = categorize(info)
    pool = build_pool(categories)

    # which items may be replaced when they are found or given: everything but key items, HMs and placeholders
    max_item = ITEM_LAST_REAL  # items past the last base item (the custom key items) are never replaced
    bitmap = bytearray((max_item + 8) // 8)
    replaceable = 0
    for item, d in info.items():
        if item == 0 or item > ITEM_LAST_REAL or not d["label"] or d["label"] in ("???", "-", "None") \
                or d["name"].startswith("ITEM_UNKNOWN"):
            continue
        if d["pocket"] == "KEY_ITEMS" or d["name"].startswith("ITEM_HM"):
            continue
        bitmap[item >> 3] |= 1 << (item & 7)
        replaceable += 1

    lines = [
        "// GENERATED by scripts/gen_randomizer_items.py -- do not edit by hand.",
        '#include "types.h"',
        '#include "randomizer_items.h"',
        "",
        "// layout: u32 pool size, u16 pool entries (bit 15 = give only one), bitmap of items that may be replaced",
        "const struct RandomizerItemData {",
        "    u32 poolSize;",
        "    u16 pool[RANDOMIZER_ITEM_POOL_SIZE];",
        "    u8 replaceable[RANDOMIZER_ITEM_BITMAP_BYTES];",
        "} sRandomizerItemData = {",
        f"    .poolSize = {len(pool)},",
        "    .pool = {",
    ]
    for start in range(0, len(pool), 12):
        lines.append("        " + ", ".join(f"0x{v:04X}" for v in pool[start:start + 12]) + ",")
    lines.append("    },")
    lines.append("    .replaceable = {")
    for start in range(0, len(bitmap), 16):
        lines.append("        " + ", ".join(f"0x{v:02X}" for v in bitmap[start:start + 16]) + ",")
    lines.append("    },")
    lines.append("};")
    lines.append("")
    OUT_C.write_text("\n".join(lines))

    OUT_H.write_text(
        "// GENERATED by scripts/gen_randomizer_items.py -- do not edit by hand.\n"
        "#ifndef RANDOMIZER_ITEMS_H\n#define RANDOMIZER_ITEMS_H\n\n"
        f"#define RANDOMIZER_ITEM_POOL_SIZE {len(pool)}\n"
        f"#define RANDOMIZER_ITEM_BITMAP_BYTES {len(bitmap)}\n"
        "#define RANDOMIZER_ITEM_FORCE_ONE_BIT 0x8000\n"
        "#define RANDOMIZER_ITEM_ID_MASK 0x0FFF\n"
        "#define RANDOMIZER_ITEM_CATEGORY_SHIFT 12\n"
        "#define RANDOMIZER_ITEM_CATEGORY_HELD 1\n"
        "#define RANDOMIZER_ITEM_CATEGORY_TM 2\n\n"
        "#endif // RANDOMIZER_ITEMS_H\n"
    )

    print(f"pool of {len(pool)} entries from {sum(len(v) for v in categories.values())} distinct items; "
          f"{replaceable} items may be replaced")
    for cat, items in categories.items():
        print(f"  {cat:9s} {len(items):4d} items, {sum(1 for e in pool if (e & ITEM_ID_MASK) in set(items)):4d} pool entries")


if __name__ == "__main__":
    sys.exit(main())
