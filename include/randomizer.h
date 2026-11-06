#ifndef RANDOMIZER_H
#define RANDOMIZER_H

#include "types.h"
#include "randomizer_tables.h"

struct PartyPokemon;

/**
 *  @brief get the randomizer seed for the current save, rolling and storing a new one the first time it is needed
 *
 *  @return nonzero 32 bit seed
 */
u32 LONG_CALL Randomizer_GetSeed(void);

/**
 *  @brief deterministic hash of the save's seed and two values
 *
 *  @param seed randomizer seed, i.e. Randomizer_GetSeed()
 *  @param a first value to mix in
 *  @param b second value to mix in
 *  @return 32 bit hash
 */
u32 LONG_CALL Randomizer_Hash(u32 seed, u32 a, u32 b);

/**
 *  @brief pick a replacement species with a base stat total close to the original's
 *
 *  the same seed, species, and salt always give the same answer, and a new save has a new seed and so new answers;
 *  pass a different salt for each Pokémon (e.g. trainer id and party slot) so repeats of one species roll independently
 *
 *  @param seed randomizer seed
 *  @param species species being replaced
 *  @param salt distinguishes separate rolls
 *  @return replacement species, or species itself if it is not randomized
 */
u16 LONG_CALL Randomizer_PickReplacementSpecies(u32 seed, u16 species, u32 salt);

/**
 *  @brief replacement for a wild encounter's species using the current save's seed; every call rolls independently
 *
 *  @param species species the encounter table rolled
 *  @return species to actually use
 */
u16 LONG_CALL Randomizer_GetWildSpecies(u16 species);

/**
 *  @brief replacement for a trainer's party member
 *
 *  @param species species in the trainer data
 *  @param trainerId trainer id
 *  @param slot party slot, so a trainer with several of one species rolls each independently
 *  @return species to actually use
 */
u16 LONG_CALL Randomizer_GetTrainerSpecies(u16 species, u32 trainerId, u32 slot);

/**
 *  @brief pick the three starter choices, each near the base stat total of the vanilla choice in its slot
 *
 *  @param base the three vanilla starter species
 *  @param out the three chosen species, all different
 */
void LONG_CALL Randomizer_GetStarterSpecies(const u16 *base, u16 *out);

/**
 *  @brief swap a freshly generated wild PartyPokemon over to its replacement species, keeping its level
 *
 *  stats, ability, and moveset are rebuilt for the new species; encounters whose form is chosen elsewhere (e.g. Unown) are left alone
 *
 *  @param mon wild PartyPokemon to modify
 */
void LONG_CALL Randomizer_RandomizeWildMon(struct PartyPokemon *mon);

extern const u16 gRandomizerBstBySpecies[RANDOMIZER_MAX_SPECIES + 1];
extern const u16 gRandomizerPoolSpecies[RANDOMIZER_POOL_SIZE];
extern const u16 gRandomizerPoolBst[RANDOMIZER_POOL_SIZE];

#endif // RANDOMIZER_H
