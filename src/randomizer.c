#include "config.h"
#include "randomizer.h"
#include "pokemon.h"
#include "save.h"
#include "constants/generated/learnsets.h"
#include "constants/ability.h"
#include "constants/file.h"
#include "constants/item.h"
#include "constants/moves.h"
#include "constants/species.h"
#include "script.h"

extern u32 space_for_setmondata;

#ifdef IMPLEMENT_RANDOMIZER

u32 LONG_CALL Randomizer_Hash(u32 seed, u32 a, u32 b)
{
    u32 x = seed ^ (a * 0x9E3779B9u) ^ ((b + 0x7F4A7C15u) * 0x85EBCA6Bu);

    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

u32 LONG_CALL Randomizer_GetSeed(void)
{
    u32 seed = GetScriptVar(RANDOMIZER_SEED_VAR_LOW) | ((u32)GetScriptVar(RANDOMIZER_SEED_VAR_HIGH) << 16);

    // a fresh save has both script vars at 0, so it rolls its own seed the first time one is needed
    if (seed == 0) {
        seed = gf_rand() | ((u32)gf_rand() << 16);
        if (seed == 0) {
            seed = 1;
        }
        SetScriptVar(RANDOMIZER_SEED_VAR_LOW, seed & 0xFFFF);
        SetScriptVar(RANDOMIZER_SEED_VAR_HIGH, seed >> 16);
    }
    return seed;
}

// one entry of the species table in the ROM (offset is RANDOMIZER_SPECIES_BST_OFFSET or RANDOMIZER_SPECIES_FAMILY_OFFSET)
static u16 ReadSpeciesTableEntry(u32 tableOffset, u16 species)
{
    u16 value;

    ReadFromNarcMemberByIdPair(&value, ARC_CODE_ADDONS, CODE_ADDON_RANDOMIZER_SPECIES, tableOffset + 2 * species, 2);
    return value;
}

// the base stat totals are read from the ROM this many species at a time
#define SPECIES_CHUNK 128

u16 LONG_CALL Randomizer_PickSpeciesNearBst(u32 seed, u16 species, u32 bst, u32 salt)
{
    u16 chunk[SPECIES_CHUNK];
    u32 window, minBst, maxBst, count = 0;
    u16 chosen = species;

    window = bst * RANDOMIZER_BST_RANGE_PERCENT / 100;
    if (window < RANDOMIZER_BST_RANGE_MIN) {
        window = RANDOMIZER_BST_RANGE_MIN;
    }
    minBst = bst > window ? bst - window : 0;
    maxBst = bst + window;

    // one pass over the table that picks uniformly among the species in the window: every candidate takes the place of
    // the one chosen so far with a chance of 1 in the number of candidates seen. a zero total is never a replacement
    for (u32 first = 1; first <= RANDOMIZER_MAX_SPECIES; first += SPECIES_CHUNK) {
        u32 n = RANDOMIZER_MAX_SPECIES + 1 - first;

        if (n > SPECIES_CHUNK) {
            n = SPECIES_CHUNK;
        }
        ReadFromNarcMemberByIdPair(chunk, ARC_CODE_ADDONS, CODE_ADDON_RANDOMIZER_SPECIES, RANDOMIZER_SPECIES_BST_OFFSET + 2 * first, 2 * n);
        for (u32 i = 0; i < n; i++) {
            if (chunk[i] != 0 && chunk[i] >= minBst && chunk[i] <= maxBst) {
                count++;
                if (Randomizer_Hash(seed, species ^ (salt * 0x9E3779B1u), count) % count == 0) {
                    chosen = first + i;
                }
            }
        }
    }
    return chosen;
}

u16 LONG_CALL Randomizer_PickReplacementSpecies(u32 seed, u16 species, u32 salt)
{
    u32 bst;

    if (species > RANDOMIZER_MAX_SPECIES) {
        return species;
    }
    bst = ReadSpeciesTableEntry(RANDOMIZER_SPECIES_BST_OFFSET, species);
    if (bst == 0) {
        return species; // never replaced
    }
    return Randomizer_PickSpeciesNearBst(seed, species, bst, salt);
}

void LONG_CALL Randomizer_SplitSpecies(u16 id, u16 *species, u32 *form)
{
    *species = id;
    *form = 0;
    if (id <= RANDOMIZER_MAX_BASE_SPECIES) {
        return;
    }

    // a regional form is a species of its own in the tables, but a Pokémon stores the base species and a form number
    u16 base = GetBaseSpeciesFromAdjustedForm(id);

    for (u32 f = 1; f < 32; f++) {
        u16 adjusted;

        ReadFromNarcMemberByIdPair(&adjusted, ARC_CODE_ADDONS, CODE_ADDON_FORM_DATA, sizeof(u16) * (32 * base + f - 1), sizeof(u16));
        if ((adjusted & ~NEEDS_REVERSION) == id) {
            *species = base;
            *form = f;
            return;
        }
    }
}

// evolutions where the regional form of the evolved Pokémon has no regional form of the pre-evolution:
// the Pokémon evolves into either one, picked from its personality value
static const struct {
    u16 from;
    u16 to;
    u16 regionalTo;
} sRegionalEvolutions[] = {
    { SPECIES_RUFFLET, SPECIES_BRAVIARY, SPECIES_BRAVIARY_HISUIAN },
    { SPECIES_PETILIL, SPECIES_LILLIGANT, SPECIES_LILLIGANT_HISUIAN },
    { SPECIES_DARTRIX, SPECIES_DECIDUEYE, SPECIES_DECIDUEYE_HISUIAN },
    { SPECIES_QUILAVA, SPECIES_TYPHLOSION, SPECIES_TYPHLOSION_HISUIAN },
    { SPECIES_DEWOTT, SPECIES_SAMUROTT, SPECIES_SAMUROTT_HISUIAN },
    { SPECIES_BERGMITE, SPECIES_AVALUGG, SPECIES_AVALUGG_HISUIAN },
    { SPECIES_GOOMY, SPECIES_SLIGGOO, SPECIES_SLIGGOO_HISUIAN },
    { SPECIES_PIKACHU, SPECIES_RAICHU, SPECIES_RAICHU_ALOLAN },
    { SPECIES_EXEGGCUTE, SPECIES_EXEGGUTOR, SPECIES_EXEGGUTOR_ALOLAN },
    { SPECIES_CUBONE, SPECIES_MAROWAK, SPECIES_MAROWAK_ALOLAN },
    { SPECIES_KOFFING, SPECIES_WEEZING, SPECIES_WEEZING_GALARIAN },
    { SPECIES_MIME_JR, SPECIES_MR_MIME, SPECIES_MR_MIME_GALARIAN },
};

u32 LONG_CALL Randomizer_GetEvolutionForm(u16 from, u16 to, u32 personality)
{
    for (u32 i = 0; i < NELEMS(sRegionalEvolutions); i++) {
        if (sRegionalEvolutions[i].from == from && sRegionalEvolutions[i].to == to) {
            if (Randomizer_Hash(Randomizer_GetSeed(), personality, to) & 1) {
                u16 species;
                u32 form;

                Randomizer_SplitSpecies(sRegionalEvolutions[i].regionalTo, &species, &form);
                return form;
            }
            break;
        }
    }
    return 0;
}

u16 LONG_CALL Randomizer_GetWildSpecies(u16 species)
{
    // every encounter gets its own roll, so two wild Magikarp are not forced to become the same species
    return Randomizer_PickReplacementSpecies(Randomizer_GetSeed(), species, gf_rand());
}

u16 LONG_CALL Randomizer_GetTrainerSpecies(u16 species, u32 trainerId, u32 slot)
{
    // keyed on the trainer and party slot: a trainer's team is stable within a save, but each slot rolls on its own
    return Randomizer_PickReplacementSpecies(Randomizer_GetSeed(), species, 0x10000 + trainerId * 8 + slot);
}

void LONG_CALL Randomizer_GetStarterSpecies(const u16 *base, u16 *out)
{
    u32 seed = Randomizer_GetSeed();

    for (u32 slot = 0; slot < 3; slot++) {
        u32 attempt = 0;
        u16 pick;
        BOOL duplicate;

        // the three choices have to be different species; a few rerolls is plenty given the size of the pool
        do {
            pick = Randomizer_PickReplacementSpecies(seed, base[slot], 0x20000 + slot + 8 * attempt);
            duplicate = FALSE;
            for (u32 prev = 0; prev < slot; prev++) {
                if (out[prev] == pick) {
                    duplicate = TRUE;
                }
            }
            attempt++;
        } while (duplicate && attempt < 16);
        out[slot] = pick;
    }
}

// abilities that are useless on anything but their own species and have no replacement
static BOOL IsRemovedAbility(u16 ability)
{
    switch (ability) {
    case ABILITY_WONDER_GUARD:
    case ABILITY_IMPOSTER: // Ditto only
    case ABILITY_GULP_MISSILE:
    case ABILITY_SCHOOLING:
    case ABILITY_STANCE_CHANGE:
    case ABILITY_HUNGER_SWITCH:
    case ABILITY_RKS_SYSTEM:
    case ABILITY_FORECAST:
    case ABILITY_TERA_SHIFT:
        return TRUE;
    default:
        return FALSE;
    }
}

// an ability from a hashed starting point that is not removed from the pool (see IsRemovedAbility) and differs from the abilities in avoid1/avoid2
static u16 PickAbility(u32 seed, u16 family, u32 slot, u16 avoid1, u16 avoid2)
{
    for (u32 attempt = 0;; attempt++) {
        u16 ability = 1 + Randomizer_Hash(seed, family, 0x40000 + slot + 8 * attempt) % RANDOMIZER_MAX_ABILITY;

        if (!IsRemovedAbility(ability) && ability != avoid1 && ability != avoid2) {
            return ability;
        }
    }
}

u16 LONG_CALL Randomizer_GetAbility(u16 species, u32 form, u32 slot, u16 vanilla)
{
    u32 seed;
    u16 family, ability1, ability2;

    // nothing to randomize for placeholder species, and a species without a hidden ability keeps not having one
    if (vanilla == ABILITY_NONE) {
        return ABILITY_NONE;
    }

    species = PokeOtherFormMonsNoGet(species, form);
    if (species == SPECIES_DITTO) {
        return ABILITY_IMPOSTER;
    }
    // forms past the last base species are not in the family table, so they roll on their own
    family = species <= RANDOMIZER_MAX_SPECIES ? ReadSpeciesTableEntry(RANDOMIZER_SPECIES_FAMILY_OFFSET, species) : species;
    seed = Randomizer_GetSeed();

    ability1 = PickAbility(seed, family, RANDOMIZER_ABILITY_1, ABILITY_NONE, ABILITY_NONE);
    if (slot == RANDOMIZER_ABILITY_1) {
        return ability1;
    }
    ability2 = PickAbility(seed, family, RANDOMIZER_ABILITY_2, ability1, ABILITY_NONE);
    if (slot == RANDOMIZER_ABILITY_2) {
        return ability2;
    }
    return PickAbility(seed, family, RANDOMIZER_ABILITY_HIDDEN, ability1, ability2);
}

#define NO_TYPE 0xFF

// moves with more than 100 base power are kept out of the learnset entries before this level
#define STRONG_MOVE_MIN_LEVEL 20

static BOOL IsStrongMove(u16 move)
{
    return (gRandomizerStrongMoves[move >> 3] >> (move & 7)) & 1;
}

// scan the move table from a hashed starting point for a usable move that has all of the requiredInfo bits,
// has one of the (up to two) required types if any, is not over the power limit when noStrong is set, and is not already in the learnset
static u16 FindMove(u32 hash, u8 requiredInfo, u8 type1, u8 type2, BOOL noStrong, const u16 *used, u32 numUsed)
{
    for (u32 i = 0; i < RANDOMIZER_MAX_MOVE; i++) {
        u16 move = 1 + (hash + i) % RANDOMIZER_MAX_MOVE;
        u8 info = gRandomizerMoveInfo[move];

        if (!(info & RANDOMIZER_MOVE_POOL) || (info & requiredInfo) != requiredInfo) {
            continue;
        }
        if (type1 != NO_TYPE && (info & RANDOMIZER_MOVE_TYPE_MASK) != type1 && (info & RANDOMIZER_MOVE_TYPE_MASK) != type2) {
            continue;
        }
        if (noStrong && IsStrongMove(move)) {
            continue;
        }

        BOOL taken = FALSE;
        for (u32 j = 0; j < numUsed; j++) {
            if (used[j] == move) {
                taken = TRUE;
                break;
            }
        }
        if (!taken) {
            return move;
        }
    }
    return MOVE_NONE;
}

static BOOL IsOwnType(u16 move, u8 type1, u8 type2)
{
    u8 type = gRandomizerMoveInfo[move] & RANDOMIZER_MOVE_TYPE_MASK;

    return type == type1 || type == type2;
}

#define STARTING_MOVES_MIN   3

// the level of every move in a learnset: three starting moves, then two at 17, two at 21, one at 24, two at 30, two at 34, one at 36 and two at 40 (one below each level cap, so a level-up evolution does not skip them)
static const u8 sLearnLevels[] = { 1, 1, 1, 17, 17, 21, 21, 24, 30, 30, 34, 34, 36, 40, 40 };
#define STARTING_MOVES_MAX   4

void LONG_CALL Randomizer_RandomizeLearnset(int species, int form, u32 *learnset)
{
    u32 seed = Randomizer_GetSeed();
    u16 effectiveSpecies = PokeOtherFormMonsNoGet(species, form);
    u8 type1 = PokePersonalParaGet(effectiveSpecies, PERSONAL_TYPE_1);
    u8 type2 = PokePersonalParaGet(effectiveSpecies, PERSONAL_TYPE_2);
    u16 moves[MAX_LEVELUP_MOVES];
    u32 numMoves = NELEMS(sLearnLevels);
    u32 firstLevel1 = 0, numLevel1 = 0;
    u32 i;

    // every species learns moves at the same levels, whatever its own learnset was
    for (i = 0; i < numMoves; i++) {
        learnset[i] = (u32)sLearnLevels[i] << LEVEL_UP_LEARNSET_LEVEL_SHIFT;
        numLevel1 += sLearnLevels[i] == 1;
    }
    learnset[numMoves] = LEVEL_UP_LEARNSET_END;

    // a hashed move for every entry; no move repeats within a learnset.
    // every other entry (starting with the first) is of one of the species' own types, so at least half of them are;
    // a move over 100 base power is not learned before level 20
    for (i = 0; i < numMoves; i++) {
        u32 hash = Randomizer_Hash(seed, effectiveSpecies, 0x30000 + i);
        BOOL noStrong = LEVEL_UP_LEARNSET_LEVEL(learnset[i]) < STRONG_MOVE_MIN_LEVEL;

        moves[i] = MOVE_NONE;
        if (i % 2 == 0) {
            moves[i] = FindMove(hash, 0, type1, type2, noStrong, moves, i);
        }
        if (moves[i] == MOVE_NONE) {
            moves[i] = FindMove(hash, 0, NO_TYPE, NO_TYPE, noStrong, moves, i);
        }
    }

    // starting group: the last few level 1 moves, which are the ones a new level 1 mon ends up with
    if (numLevel1 >= STARTING_MOVES_MIN) {
        u32 groupSize = numLevel1 < STARTING_MOVES_MAX ? numLevel1 : STARTING_MOVES_MAX;
        u32 groupStart = firstLevel1 + numLevel1 - groupSize;
        u32 numDamaging = 0, numOwnType = 0;

        for (i = groupStart; i < groupStart + groupSize; i++) {
            numDamaging += (gRandomizerMoveInfo[moves[i]] & RANDOMIZER_MOVE_DAMAGING) != 0;
            numOwnType += IsOwnType(moves[i], type1, type2);
        }

        // a move of the species' own type; replace one that is not the only damaging move
        if (numOwnType == 0) {
            for (i = groupStart; i < groupStart + groupSize; i++) {
                BOOL damaging = (gRandomizerMoveInfo[moves[i]] & RANDOMIZER_MOVE_DAMAGING) != 0;

                if (!damaging || numDamaging > 1) {
                    u16 move = FindMove(Randomizer_Hash(seed, effectiveSpecies, 0x31000), 0, type1, type2, TRUE, moves, numMoves);

                    if (move != MOVE_NONE) {
                        numDamaging -= damaging;
                        numDamaging += (gRandomizerMoveInfo[move] & RANDOMIZER_MOVE_DAMAGING) != 0;
                        moves[i] = move;
                        numOwnType = 1;
                    }
                    break;
                }
            }
        }

        // a reliable attack; replace the first move of the group, with one of the species' own types if that move was,
        // so that at least half of the learnset stays of its own type
        if (numDamaging == 0) {
            BOOL own = IsOwnType(moves[groupStart], type1, type2);
            u32 hash = Randomizer_Hash(seed, effectiveSpecies, 0x32000);
            u16 move = FindMove(hash, RANDOMIZER_MOVE_RELIABLE_ATTACK, own ? type1 : NO_TYPE, own ? type2 : NO_TYPE, TRUE, moves, numMoves);

            if (move == MOVE_NONE) {
                move = FindMove(hash, RANDOMIZER_MOVE_RELIABLE_ATTACK, NO_TYPE, NO_TYPE, TRUE, moves, numMoves);
            }
            if (move != MOVE_NONE) {
                moves[groupStart] = move;
            }
        }
    }

    for (i = 0; i < numMoves; i++) {
        learnset[i] = (learnset[i] & LEVEL_UP_LEARNSET_LEVEL_MASK) | moves[i];
    }
}

// the item table is a ROM data table: u32 pool size, u16 pool entries, then a bitmap of the items that may be replaced
#define ITEM_DATA_POOL_OFFSET   4
#define ITEM_DATA_BITMAP_OFFSET (ITEM_DATA_POOL_OFFSET + 2 * RANDOMIZER_ITEM_POOL_SIZE)

#define SCRIPT_VAR_ITEM  0x8004
#define SCRIPT_VAR_COUNT 0x8005
#define MAX_PRIZE_SLOTS   8
#define MAX_PRIZE_SPECIES 6
#define PRIZE_SPECIES_PER_COUNTER 3

void LONG_CALL Randomizer_RandomizeScriptItem(FieldSystem *fsys, u16 sourceVar)
{
    u16 item = VarGet(fsys, SCRIPT_VAR_ITEM);
    u16 entry;
    u8 bits;
    u32 hash;

    // key items, HMs and anything that is not a real item stay as they are
    if (item >= RANDOMIZER_ITEM_BITMAP_BYTES * 8) {
        return;
    }
    ReadFromNarcMemberByIdPair(&bits, ARC_CODE_ADDONS, CODE_ADDON_RANDOMIZER_ITEMS, ITEM_DATA_BITMAP_OFFSET + (item >> 3), 1);
    if (!((bits >> (item & 7)) & 1)) {
        return;
    }

    hash = Randomizer_Hash(Randomizer_GetSeed(), ((u32)fsys->location->mapId << 16) ^ VarGet(fsys, sourceVar), item);
    ReadFromNarcMemberByIdPair(&entry, ARC_CODE_ADDONS, CODE_ADDON_RANDOMIZER_ITEMS, ITEM_DATA_POOL_OFFSET + 2 * (hash % RANDOMIZER_ITEM_POOL_SIZE), 2);

    SetScriptVar(SCRIPT_VAR_ITEM, entry & RANDOMIZER_ITEM_ID_MASK);
    if (entry & RANDOMIZER_ITEM_FORCE_ONE_BIT) {
        SetScriptVar(SCRIPT_VAR_COUNT, 1);
    }
}

static u16 ReadPoolEntry(u32 index)
{
    u16 entry;

    ReadFromNarcMemberByIdPair(&entry, ARC_CODE_ADDONS, CODE_ADDON_RANDOMIZER_ITEMS, ITEM_DATA_POOL_OFFSET + 2 * index, 2);
    return entry;
}

u16 LONG_CALL Randomizer_GetPrizeItem(u32 category, u32 slot)
{
    u32 seed = Randomizer_GetSeed();
    u16 picked[MAX_PRIZE_SLOTS] = { 0 };

    if (slot >= MAX_PRIZE_SLOTS) {
        slot = MAX_PRIZE_SLOTS - 1;
    }
    // every slot rolls on its own, and never gives the same item as an earlier slot of the same category
    for (u32 s = 0; s <= slot; s++) {
        for (u32 attempt = 0; attempt < 600 && picked[s] == 0; attempt++) {
            u16 entry = ReadPoolEntry(Randomizer_Hash(seed, 0x50000 + category * 16 + s, attempt) % RANDOMIZER_ITEM_POOL_SIZE);
            u16 item = entry & RANDOMIZER_ITEM_ID_MASK;
            BOOL repeat = FALSE;

            if (((entry >> RANDOMIZER_ITEM_CATEGORY_SHIFT) & 7) != category) {
                continue;
            }
            for (u32 i = 0; i < s; i++) {
                repeat |= picked[i] == item;
            }
            if (!repeat) {
                picked[s] = item;
            }
        }
        if (picked[s] == 0) {
            picked[s] = ITEM_LEFTOVERS;
        }
    }
    return picked[slot];
}

// which kind of regional form each regional species is (1 Alolan, 2 Galarian, 3 Hisuian, 4 Paldean, 5-7 the Tauros breeds), for naming it
static const struct {
    u16 species;
    u8 kind;
} sRegionalKinds[] =
#include "../include/randomizer_regions.h"
    ;

u32 LONG_CALL Randomizer_GetRegionalKind(u16 id)
{
    for (u32 i = 0; i < NELEMS(sRegionalKinds); i++) {
        if (sRegionalKinds[i].species == id) {
            return sRegionalKinds[i].kind;
        }
    }
    return 0;
}

u16 LONG_CALL Randomizer_GetGiftSpecies(u16 base)
{
    return Randomizer_PickReplacementSpecies(Randomizer_GetSeed(), base, 0x70000 + base);
}

// the Pokémon the Game Corner prizes are rolled from: Abra, Ekans and Dratini in Goldenrod, Mr. Mime, Eevee and Porygon in Celadon
static const u16 sPrizeBaseSpecies[MAX_PRIZE_SPECIES] = { SPECIES_ABRA, SPECIES_EKANS, SPECIES_DRATINI, SPECIES_MR_MIME, SPECIES_EEVEE, SPECIES_PORYGON };

u16 LONG_CALL Randomizer_GetPrizeSpecies(u32 slot)
{
    u32 seed = Randomizer_GetSeed();
    u16 picked[MAX_PRIZE_SPECIES] = { 0 };

    if (slot >= MAX_PRIZE_SPECIES) {
        slot = MAX_PRIZE_SPECIES - 1;
    }
    for (u32 s = 0; s <= slot; s++) {
        for (u32 attempt = 0; attempt < 40 && picked[s] == 0; attempt++) {
            u16 species = Randomizer_PickReplacementSpecies(seed, sPrizeBaseSpecies[s], 0x60000 + s * 64 + attempt);
            BOOL repeat = FALSE;

            // different from the other prizes at the same counter
            for (u32 i = s - s % PRIZE_SPECIES_PER_COUNTER; i < s; i++) {
                repeat |= picked[i] == species;
            }
            if (!repeat) {
                picked[s] = species;
            }
        }
        if (picked[s] == 0) {
            picked[s] = sPrizeBaseSpecies[s];
        }
    }
    return picked[slot];
}

// indices into the machine move table (see ItemToMachineMoveIndex): HM01-HM08 and then the ORAS Dive HM
#define MACHINE_INDEX_HM_FIRST (ITEM_HM01 - ITEM_TM001)
#define MACHINE_INDEX_HM_LAST  100

BOOL LONG_CALL Randomizer_IsHmMachineIndex(u16 machineIndex)
{
    return machineIndex >= MACHINE_INDEX_HM_FIRST && machineIndex <= MACHINE_INDEX_HM_LAST;
}

static BOOL IsHmMove(u16 move)
{
    for (u32 i = 0; i < RANDOMIZER_NUM_HM_MOVES; i++) {
        if (gRandomizerHmMoves[i] == move) {
            return TRUE;
        }
    }
    return FALSE;
}

// a pseudo random permutation of 0 to count - 1: a Feistel network over 10 bits, repeated until the answer is in range
// (a permutation never gives two inputs the same output, which is what keeps every TM on a different move)
static u32 PermuteMachineSlot(u32 seed, u32 slot, u32 count)
{
    do {
        u32 left = slot >> 5, right = slot & 0x1F;

        for (u32 round = 0; round < 4; round++) {
            u32 next = left ^ (Randomizer_Hash(seed, 0x50000 + round, right) & 0x1F);

            left = right;
            right = next;
        }
        slot = (left << 5) | right;
    } while (slot >= count);
    return slot;
}

// every legendary, mythical, Ultra Beast and Paradox Pokémon that is fully evolved: a static legendary encounter turns into one of these
// (the baby-like Cosmog, Cosmoem, Kubfu, Meltan, Poipole and Type: Null are left out)
static const u16 sLegendaries[] = {
    SPECIES_ARTICUNO, SPECIES_ZAPDOS, SPECIES_MOLTRES, SPECIES_MEWTWO, SPECIES_MEW, SPECIES_RAIKOU,
    SPECIES_ENTEI, SPECIES_SUICUNE, SPECIES_LUGIA, SPECIES_HO_OH, SPECIES_CELEBI, SPECIES_REGIROCK,
    SPECIES_REGICE, SPECIES_REGISTEEL, SPECIES_LATIAS, SPECIES_LATIOS, SPECIES_KYOGRE, SPECIES_GROUDON,
    SPECIES_RAYQUAZA, SPECIES_JIRACHI, SPECIES_DEOXYS, SPECIES_UXIE, SPECIES_MESPRIT, SPECIES_AZELF,
    SPECIES_DIALGA, SPECIES_PALKIA, SPECIES_HEATRAN, SPECIES_REGIGIGAS, SPECIES_GIRATINA, SPECIES_CRESSELIA,
    SPECIES_MANAPHY, SPECIES_DARKRAI, SPECIES_SHAYMIN, SPECIES_ARCEUS, SPECIES_VICTINI, SPECIES_COBALION,
    SPECIES_TERRAKION, SPECIES_VIRIZION, SPECIES_TORNADUS, SPECIES_THUNDURUS, SPECIES_RESHIRAM, SPECIES_ZEKROM,
    SPECIES_LANDORUS, SPECIES_KYUREM, SPECIES_KELDEO, SPECIES_MELOETTA, SPECIES_GENESECT, SPECIES_XERNEAS,
    SPECIES_YVELTAL, SPECIES_ZYGARDE, SPECIES_DIANCIE, SPECIES_HOOPA, SPECIES_VOLCANION, SPECIES_TAPU_KOKO,
    SPECIES_TAPU_LELE, SPECIES_TAPU_BULU, SPECIES_TAPU_FINI, SPECIES_SOLGALEO, SPECIES_LUNALA, SPECIES_NECROZMA,
    SPECIES_MAGEARNA, SPECIES_MARSHADOW, SPECIES_ZERAORA, SPECIES_MELMETAL, SPECIES_NIHILEGO, SPECIES_BUZZWOLE,
    SPECIES_PHEROMOSA, SPECIES_XURKITREE, SPECIES_CELESTEELA, SPECIES_KARTANA, SPECIES_GUZZLORD, SPECIES_NAGANADEL,
    SPECIES_STAKATAKA, SPECIES_BLACEPHALON, SPECIES_ZACIAN, SPECIES_ZAMAZENTA, SPECIES_ETERNATUS, SPECIES_URSHIFU,
    SPECIES_ZARUDE, SPECIES_REGIELEKI, SPECIES_REGIDRAGO, SPECIES_GLASTRIER, SPECIES_SPECTRIER, SPECIES_CALYREX,
    SPECIES_ENAMORUS, SPECIES_WO_CHIEN, SPECIES_CHIEN_PAO, SPECIES_TING_LU, SPECIES_CHI_YU, SPECIES_KORAIDON,
    SPECIES_MIRAIDON, SPECIES_OKIDOGI, SPECIES_MUNKIDORI, SPECIES_FEZANDIPITI, SPECIES_OGERPON, SPECIES_TERAPAGOS,
    SPECIES_PECHARUNT, SPECIES_GREAT_TUSK, SPECIES_SCREAM_TAIL, SPECIES_BRUTE_BONNET, SPECIES_FLUTTER_MANE, SPECIES_SLITHER_WING,
    SPECIES_SANDY_SHOCKS, SPECIES_ROARING_MOON, SPECIES_WALKING_WAKE, SPECIES_GOUGING_FIRE, SPECIES_RAGING_BOLT, SPECIES_IRON_TREADS,
    SPECIES_IRON_BUNDLE, SPECIES_IRON_HANDS, SPECIES_IRON_JUGULIS, SPECIES_IRON_MOTH, SPECIES_IRON_THORNS, SPECIES_IRON_VALIANT,
    SPECIES_IRON_LEAVES, SPECIES_IRON_BOULDER, SPECIES_IRON_CROWN,
};

// the legendary a static legendary encounter becomes: every legendary gets its own, so no two static encounters are the same species,
// and the same legendary always comes back as the same species within a save. 0 for a Pokémon that is not a legendary
static u16 GetStaticLegendary(u16 species)
{
    for (u32 i = 0; i < NELEMS(sLegendaries); i++) {
        if (sLegendaries[i] == species) {
            return sLegendaries[PermuteMachineSlot(Randomizer_GetSeed() ^ 0x1E6E7D00, i, NELEMS(sLegendaries))];
        }
    }
    return 0;
}

u16 LONG_CALL Randomizer_GetMachineMove(u16 machineIndex, u16 vanillaMove)
{
    u32 n;

    if (vanillaMove == MOVE_NONE || Randomizer_IsHmMachineIndex(machineIndex)) {
        return vanillaMove;
    }

    // number the machines without the HMs so that every one of them gets its own slot
    if (machineIndex > MACHINE_INDEX_HM_LAST) {
        machineIndex -= MACHINE_INDEX_HM_LAST - MACHINE_INDEX_HM_FIRST + 1;
    }
    n = PermuteMachineSlot(Randomizer_GetSeed(), machineIndex, RANDOMIZER_TM_MOVE_COUNT);

    // the n-th move that TMs may teach
    for (u16 move = 1; move <= RANDOMIZER_MAX_MOVE; move++) {
        if ((gRandomizerMoveInfo[move] & RANDOMIZER_MOVE_POOL) && !IsHmMove(move)) {
            if (n == 0) {
                return move;
            }
            n--;
        }
    }
    return vanillaMove;
}

u16 LONG_CALL Randomizer_GetMachineIconItem(u16 item)
{
    u16 move, donor;

    if (!IS_ITEM_TM(item) && !IS_ITEM_TR(item)) {
        return item;
    }
    move = ItemToMachineMove(item);
    if (move == MOVE_NONE || move > RANDOMIZER_MAX_MOVE) {
        return item;
    }
    donor = gRandomizerMachineIconItem[IS_ITEM_TR(item)][gRandomizerMoveInfo[move] & RANDOMIZER_MOVE_TYPE_MASK];
    return donor != 0 ? donor : item;
}

#define UNOWN_BASE_STAT_TOTAL 336

void LONG_CALL Randomizer_RandomizeWildMon(struct PartyPokemon *mon)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    u16 newId, newSpecies;
    u32 level, exp, friendship, maxHp;
    u32 form = 0;

    // forms forced by the encounter code would not carry over to a different species; the Unown letter is not one worth keeping
    if (space_for_setmondata != 0 && species != SPECIES_UNOWN) {
        return;
    }

    newId = GetStaticLegendary(species);
    if (species == SPECIES_UNOWN) {
        // Unown is never picked as a replacement, so it has no base stat total in the tables and is rolled by hand
        newId = Randomizer_PickSpeciesNearBst(Randomizer_GetSeed(), species, UNOWN_BASE_STAT_TOTAL, gf_rand());
        space_for_setmondata = 0;
    } else if (newId == 0) {
        newId = Randomizer_GetWildSpecies(species);
    }
    if (newId == species) {
        return;
    }
    Randomizer_SplitSpecies(newId, &newSpecies, &form);

    level = GetMonData(mon, MON_DATA_LEVEL, NULL);

    SetBoxMonData(&mon->box, MON_DATA_SPECIES, &newSpecies);
    SetBoxMonData(&mon->box, MON_DATA_SPECIES_NAME, NULL);
    SetBoxMonData(&mon->box, MON_DATA_FORM, &form);

    exp = PokeLevelExpGet(newId, level);
    SetBoxMonData(&mon->box, MON_DATA_EXPERIENCE, &exp);
    friendship = PokePersonalParaGet(newId, PERSONAL_BASE_FRIENDSHIP);
    SetBoxMonData(&mon->box, MON_DATA_FRIENDSHIP, &friendship);

    RecalcPartyPokemonStats(mon);
    maxHp = GetMonData(mon, MON_DATA_MAXHP, NULL);
    SetMonData(mon, MON_DATA_HP, &maxHp);
    ResetPartyPokemonAbility(mon);

    // the original species' moves are still there, and the new ones would only push the oldest of them out
    for (u32 i = 0; i < MAX_MON_MOVES; i++) {
        u16 none = MOVE_NONE;
        u8 pp = 0;

        SetBoxMonData(&mon->box, MON_DATA_MOVE1 + i, &none);
        SetBoxMonData(&mon->box, MON_DATA_MOVE1PP + i, &pp);
    }
    InitBoxMonMoveset(&mon->box);
}

#endif // IMPLEMENT_RANDOMIZER
