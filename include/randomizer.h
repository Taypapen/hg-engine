#ifndef RANDOMIZER_H
#define RANDOMIZER_H

#include "config.h"
#include "types.h"
#include "randomizer_tables.h"
#include "randomizer_items.h"

struct PartyPokemon;
struct FieldSystem;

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
 *  @brief like Randomizer_PickReplacementSpecies, but around a base stat total of your choosing instead of a species'
 *
 *  @param seed randomizer seed
 *  @param species what to return if nothing is in the window
 *  @param bst base stat total to pick near
 *  @param salt distinguishes separate rolls
 *  @return a species with a base stat total near bst; evolved species are included
 */
u16 LONG_CALL Randomizer_PickSpeciesNearBst(u32 seed, u16 species, u32 bst, u32 salt);

/**
 *  @brief form a Pokémon evolves into when its evolution can go to a regional form (Rufflet to Braviary or Hisuian Braviary,
 *         Pikachu to Raichu or Alolan Raichu, ...); it depends on the Pokémon's personality value and the save's seed
 *
 *  @param from species that is evolving
 *  @param to species it evolves into according to the evolution table
 *  @param personality the Pokémon's personality value
 *  @return form number of the evolved Pokémon, 0 for the normal form or for an evolution without a regional form
 */
u32 LONG_CALL Randomizer_GetEvolutionForm(u16 from, u16 to, u32 personality);

/**
 *  @brief replacement for a wild encounter's species using the current save's seed; every call rolls independently
 *
 *  @param species species the encounter table rolled
 *  @return species to actually use
 */
u16 LONG_CALL Randomizer_GetWildSpecies(u16 species);

/**
 *  @brief split a species id from the randomizer's tables into the base species and form number a Pokémon stores
 *
 *  the tables include the regional forms (Alolan Rattata, Hisuian Braviary, ...) as species of their own
 *
 *  @param id species id from Randomizer_PickReplacementSpecies and friends
 *  @param species set to the base species
 *  @param form set to the form number, 0 for a species without a form
 */
void LONG_CALL Randomizer_SplitSpecies(u16 id, u16 *species, u32 *form);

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
 *  @brief replace a level up learnset in place with a randomized one at fixed levels: 3 moves at level 1, 2 at 17, 2 at 21, 1 at 24,
 *         2 at 30, 2 at 34, 1 at 36 and 2 at 40 (one below each level cap), the same for every species
 *
 *  moves come from the usable move pool (no one-hit KO moves, Dragon Rage, or unimplemented moves). a species always
 *  gets the same moves within a save. at least half of the moves share a type with the species, and no move over
 *  100 base power is learned before level 20. its starting moves (the level 1 group, padded to at least 3 moves) are
 *  guaranteed to include an attacking move and a move that shares a type with the species
 *
 *  @param species species whose learnset was loaded
 *  @param form form of the species
 *  @param learnset learnset buffer of MAX_LEVELUP_MOVES entries, as filled by LoadLevelUpLearnset_HandleAlternateForm
 */
void LONG_CALL Randomizer_RandomizeLearnset(int species, int form, u32 *learnset);

#define RANDOMIZER_ABILITY_1      0
#define RANDOMIZER_ABILITY_2      1
#define RANDOMIZER_ABILITY_HIDDEN 2

#ifdef IMPLEMENT_RANDOMIZER
/**
 *  @brief randomized ability for a species, the same for every member of its evolution family so evolving keeps it
 *
 *  every species gets two different abilities and a hidden ability, never Wonder Guard or Imposter, rolled from the save's seed.
 *  Ditto always has Imposter.
 *  a species that has no ability (or no hidden ability) in the vanilla data keeps having none
 *
 *  @param species species (with the form already applied if form is 0)
 *  @param form form of the species
 *  @param slot RANDOMIZER_ABILITY_1, RANDOMIZER_ABILITY_2 or RANDOMIZER_ABILITY_HIDDEN
 *  @param vanilla the ability the species' data has in that slot
 *  @return ability to use
 */
u16 LONG_CALL Randomizer_GetAbility(u16 species, u32 form, u32 slot, u16 vanilla);
#else
#define Randomizer_GetAbility(species, form, slot, vanilla) (vanilla)
#endif

/**
 *  @brief replace the item and quantity a script is about to give (VAR_SPECIAL_x8004 and x8005) with a randomized one
 *
 *  the item comes from a pool without healing items, Poke Balls, nuggets or repels. key items and HMs are left alone.
 *  the same ball, hidden item or NPC always gives the same item within a save, and a new save gives different ones
 *
 *  @param fsys field system, used for the current map
 *  @param sourceVar script var whose value says where the item came from (the ball or NPC that was talked to)
 */
void LONG_CALL Randomizer_RandomizeScriptItem(struct FieldSystem *fsys, u16 sourceVar);

/**
 *  @brief the item a Game Corner prize slot gives in this save: the same every time, and different from the slots before it
 *
 *  @param category RANDOMIZER_ITEM_CATEGORY_HELD or RANDOMIZER_ITEM_CATEGORY_TM
 *  @param slot which of the prizes of that category, 0 to 7
 *  @return item id
 */
u16 LONG_CALL Randomizer_GetPrizeItem(u32 category, u32 slot);

/**
 *  @brief the Pokémon a Game Corner prize slot gives in this save (near the base stat total of Abra, Ekans or Dratini; may be a regional form, see Randomizer_SplitSpecies)
 *
 *  @param slot 0 to 2 for the Goldenrod Game Corner, 3 to 5 for the Celadon one
 *  @return species
 */
u16 LONG_CALL Randomizer_GetPrizeSpecies(u32 slot);

/**
 *  @brief the Pokémon a gift Pokémon (Eevee from Bill, Tyrogue, Dratini) turns into in this save: near the original's base stat total, the same every time
 *
 *  @param base the gift Pokémon in the unrandomized game
 *  @return species id; may be a regional form, see Randomizer_SplitSpecies
 */
u16 LONG_CALL Randomizer_GetGiftSpecies(u16 base);

/**
 *  @brief what kind of regional form a species id from the randomizer's tables is
 *
 *  @param id species id as returned by Randomizer_PickReplacementSpecies and friends
 *  @return 1 Alolan, 2 Galarian, 3 Hisuian, 4 Paldean, 5 Combat Breed, 6 Blaze Breed, 7 Aqua Breed, 0 for anything else
 */
u32 LONG_CALL Randomizer_GetRegionalKind(u16 id);

/**
 *  @brief the move a TM or TR teaches in this save: a different move for each machine, never an HM move
 *
 *  @param machineIndex index of the machine in the machine move table (ItemToMachineMoveIndex)
 *  @param vanillaMove the move that machine teaches in the unrandomized game
 *  @return move to teach; HMs and empty machines keep vanillaMove
 */
u16 LONG_CALL Randomizer_GetMachineMove(u16 machineIndex, u16 vanillaMove);

/**
 *  @brief whether a machine index is an HM, which the randomizer leaves as it is
 */
BOOL LONG_CALL Randomizer_IsHmMachineIndex(u16 machineIndex);

/**
 *  @brief the item whose bag icon a TM or TR should use so that its color matches the type of the move it teaches
 *
 *  @param item any item
 *  @return item to borrow the icon of; item itself unless it is a randomized TM or TR
 */
u16 LONG_CALL Randomizer_GetMachineIconItem(u16 item);

extern const u16 gRandomizerHmMoves[RANDOMIZER_NUM_HM_MOVES];
extern const u16 gRandomizerMachineIconItem[2][20];

/**
 *  @brief swap a freshly generated wild PartyPokemon over to its replacement species, keeping its level
 *
 *  stats, ability, and moveset are rebuilt for the new species; encounters whose form is chosen elsewhere (e.g. Unown) are left alone
 *
 *  @param mon wild PartyPokemon to modify
 */
void LONG_CALL Randomizer_RandomizeWildMon(struct PartyPokemon *mon);

// bits of gRandomizerMoveInfo entries
#define RANDOMIZER_MOVE_TYPE_MASK       0x1F
#define RANDOMIZER_MOVE_POOL            0x20
#define RANDOMIZER_MOVE_DAMAGING        0x40
#define RANDOMIZER_MOVE_RELIABLE_ATTACK 0x80

extern const u8 gRandomizerMoveInfo[RANDOMIZER_MAX_MOVE + 1];
extern const u8 gRandomizerStrongMoves[(RANDOMIZER_MAX_MOVE + 8) / 8];

#endif // RANDOMIZER_H
