#include "config.h"
#include "randomizer.h"
#include "pokemon.h"
#include "save.h"
#include "constants/species.h"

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

u16 LONG_CALL Randomizer_PickReplacementSpecies(u32 seed, u16 species, u32 salt)
{
    u32 bst, window, lo, hi, minBst, maxBst, mid;

    if (species > RANDOMIZER_MAX_SPECIES || gRandomizerBstBySpecies[species] == 0) {
        return species;
    }

    bst = gRandomizerBstBySpecies[species];
    window = bst * RANDOMIZER_BST_RANGE_PERCENT / 100;
    if (window < RANDOMIZER_BST_RANGE_MIN) {
        window = RANDOMIZER_BST_RANGE_MIN;
    }
    minBst = bst > window ? bst - window : 0;
    maxBst = bst + window;

    // first entry with bst >= minBst
    lo = 0;
    hi = RANDOMIZER_POOL_SIZE;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (gRandomizerPoolBst[mid] < minBst) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    mid = lo;

    // first entry with bst > maxBst
    hi = RANDOMIZER_POOL_SIZE;
    while (lo < hi) {
        u32 m = (lo + hi) / 2;
        if (gRandomizerPoolBst[m] <= maxBst) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }

    // [mid, lo) is the candidate window
    if (lo <= mid) {
        return species;
    }
    return gRandomizerPoolSpecies[mid + Randomizer_Hash(seed, species, salt) % (lo - mid)];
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

void LONG_CALL Randomizer_RandomizeWildMon(struct PartyPokemon *mon)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    u16 newSpecies;
    u32 level, exp, friendship, maxHp;
    u32 form = 0;

    // forms chosen by the encounter code (Unown letters, forced forms) would not carry over to a different species
    if (space_for_setmondata != 0 || species == SPECIES_UNOWN) {
        return;
    }

    newSpecies = Randomizer_GetWildSpecies(species);
    if (newSpecies == species) {
        return;
    }

    level = GetMonData(mon, MON_DATA_LEVEL, NULL);

    SetBoxMonData(&mon->box, MON_DATA_SPECIES, &newSpecies);
    SetBoxMonData(&mon->box, MON_DATA_SPECIES_NAME, NULL);
    SetBoxMonData(&mon->box, MON_DATA_FORM, &form);

    exp = PokeLevelExpGet(newSpecies, level);
    SetBoxMonData(&mon->box, MON_DATA_EXPERIENCE, &exp);
    friendship = PokePersonalParaGet(newSpecies, PERSONAL_BASE_FRIENDSHIP);
    SetBoxMonData(&mon->box, MON_DATA_FRIENDSHIP, &friendship);

    RecalcPartyPokemonStats(mon);
    maxHp = GetMonData(mon, MON_DATA_MAXHP, NULL);
    SetMonData(mon, MON_DATA_HP, &maxHp);
    ResetPartyPokemonAbility(mon);
    InitBoxMonMoveset(&mon->box);
}

#endif // IMPLEMENT_RANDOMIZER
