int printf(const char *, ...);
void *fopen(const char *, const char *); unsigned long fread(void *, unsigned long, unsigned long, void *);
#include "types.h"
#include "config.h"
#include "randomizer.h"
#include "constants/ability.h"
#include "constants/species.h"
#include "constants/file.h"
static u16 vars[0x10000]; static unsigned char spectbl[16384];
u16 GetScriptVar(u16 id) { return vars[id]; }
u32 SetScriptVar(u16 id, u16 v) { vars[id] = v; return 1; }
u16 gf_rand(void) { return 7; }
int PokeOtherFormMonsNoGet(int s, int f) { return s; }
u32 PokePersonalParaGet(int s, int w) { return 0; }
u16 GetBaseSpeciesFromAdjustedForm(u32 m) { return m; }
void ReadFromNarcMemberByIdPair(void *d, int narc, int file, int ofs, int size) { memcpy(d, spectbl + ofs, size); }
char space_for_setmondata[16];
static u16 bst(int sp) { return *(u16 *)(spectbl + RANDOMIZER_SPECIES_BST_OFFSET + 2 * sp); }
static u16 root(int sp) { return *(u16 *)(spectbl + RANDOMIZER_SPECIES_FAMILY_OFFSET + 2 * sp); }
int main(void) {
    void *f = fopen("/Users/taylorpapenfus/git/hg-engine/build/RandomizerSpecies.bin", "rb"); fread(spectbl, 1, sizeof spectbl, f);
    long bad = 0, n = 0, reg = 0;
    for (u32 seed = 1; seed <= 60; seed++)
        for (u16 sp = 1; sp <= RANDOMIZER_MAX_BASE_SPECIES; sp++) {
            if (!bst(sp)) continue;
            u16 r = Randomizer_PickReplacementSpecies(seed * 2654435761u, sp, sp); n++;
            u32 w = bst(sp) * RANDOMIZER_BST_RANGE_PERCENT / 100; if (w < RANDOMIZER_BST_RANGE_MIN) w = RANDOMIZER_BST_RANGE_MIN;
            if (!bst(r) || bst(r) + w < bst(sp) || bst(r) > bst(sp) + w || r == SPECIES_UNOWN) bad++;
            if (r > RANDOMIZER_MAX_BASE_SPECIES) reg++;
        }
    printf("%ld picks, %ld violations, %.2f%% are regional forms\n", n, bad, 100.0 * reg / n);
    printf("family roots: rattata %u raticate %u rattata-alolan %u raticate-alolan %u; corsola-g %u cursola %u\n", root(SPECIES_RATTATA), root(SPECIES_RATICATE), root(SPECIES_RATTATA_ALOLAN), root(SPECIES_RATICATE_ALOLAN), root(SPECIES_CORSOLA_GALARIAN), root(SPECIES_CURSOLA));
    vars[RANDOMIZER_SEED_VAR_LOW] = 5; vars[RANDOMIZER_SEED_VAR_HIGH] = 9;
    printf("ability families equal (rattata-alolan/raticate-alolan): %d\n", Randomizer_GetAbility(SPECIES_RATTATA_ALOLAN,0,0,1)==Randomizer_GetAbility(SPECIES_RATICATE_ALOLAN,0,0,1));
    return 0;
}
