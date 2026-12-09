int printf(const char *, ...);
#include "types.h"
#include "config.h"
#include "randomizer.h"
#include "constants/ability.h"
#include "constants/species.h"
#include "constants/file.h"
#include "constants/generated/learnsets.h"
#include "pokemon.h"
static u16 vars[0x10000];
u16 GetScriptVar(u16 id) { return vars[id]; }
u32 SetScriptVar(u16 id, u16 v) { vars[id] = v; return 1; }
u16 gf_rand(void) { return 7; }
int PokeOtherFormMonsNoGet(int s, int f) { return s; }
static int ty(int x) { x %= 17; return x >= 9 ? x + 1 : x; }
u32 PokePersonalParaGet(int s, int w) { return w == PERSONAL_TYPE_1 ? ty(s) : ((s % 5 == 0) ? ty(s) : ty(s * 7)); }
static unsigned char spec[8192];
void ReadFromNarcMemberByIdPair(void *d, int narc, int file, int ofs, int size) { memcpy(d, spec + ofs, size); }
int main(void) {
    long strongEarly = 0, ownBad = 0, dup = 0, noAtk = 0, noOwnStart = 0, n = 0, fewStart = 0;
    u16 lv[] = {1,1,1,1,5,9,13,17,19,20,24,28,33,38,43,50,57,64,71,78};
    for (u32 s = 1; s <= 20; s++) {
        vars[RANDOMIZER_SEED_VAR_LOW] = s * 31; vars[RANDOMIZER_SEED_VAR_HIGH] = s * 17 + 3;
        for (u16 sp = 1; sp <= RANDOMIZER_MAX_SPECIES; sp++) {
            for (int len = 2; len <= 20; len += 6) {
                u32 ls[MAX_LEVELUP_MOVES]; int i;
                for (i = 0; i < len; i++) ls[i] = (lv[i] << LEVEL_UP_LEARNSET_LEVEL_SHIFT) | 1;
                ls[len] = LEVEL_UP_LEARNSET_END;
                Randomizer_RandomizeLearnset(sp, 0, ls);
                u8 t1 = PokePersonalParaGet(sp, PERSONAL_TYPE_1), t2 = PokePersonalParaGet(sp, PERSONAL_TYPE_2);
                int total = 0; while (ls[total] != LEVEL_UP_LEARNSET_END) total++;
                int own = 0, first1 = 0, n1 = 0, atk = 0, ownStart = 0;
                for (i = 0; i < total; i++) {
                    u16 m = LEVEL_UP_LEARNSET_MOVE(ls[i]); u8 info = gRandomizerMoveInfo[m];
                    if (LEVEL_UP_LEARNSET_LEVEL(ls[i]) < 20 && ((gRandomizerStrongMoves[m >> 3] >> (m & 7)) & 1)) strongEarly++;
                    u8 ty = info & RANDOMIZER_MOVE_TYPE_MASK; if (ty == t1 || ty == t2) own++;
                    for (int j = 0; j < i; j++) if (LEVEL_UP_LEARNSET_MOVE(ls[j]) == m) dup++;
                    if (LEVEL_UP_LEARNSET_LEVEL(ls[i]) == 1) { n1++; }
                }
                // starting group = last <=4 level 1 entries
                int gs = n1 > 4 ? n1 - 4 : 0;
                for (i = gs; i < n1; i++) { u16 m = LEVEL_UP_LEARNSET_MOVE(ls[i]); u8 info = gRandomizerMoveInfo[m]; if (info & RANDOMIZER_MOVE_DAMAGING) atk++; u8 ty = info & RANDOMIZER_MOVE_TYPE_MASK; if (ty == t1 || ty == t2) ownStart++; }
                n++; if (own * 2 < total) { ownBad++; if (ownBad < 8) printf("fail sp %u seed %u len %d total %d own %d t %d %d\n", sp, s, len, total, own, t1, t2); } if (!atk) noAtk++; if (!ownStart) noOwnStart++; if (n1 < 3) fewStart++;
            }
        }
    }
    printf("%ld learnsets: %ld strong moves early, %ld with under half own type, %ld duplicates, %ld no attack in start, %ld no own type in start, %ld under 3 starting\n", n, strongEarly, ownBad, dup, noAtk, noOwnStart, fewStart);
    long ditto = 0, other = 0;
    for (u32 s = 1; s <= 50; s++) {
        vars[RANDOMIZER_SEED_VAR_LOW] = s * 31; vars[RANDOMIZER_SEED_VAR_HIGH] = s * 17 + 3;
        for (int sl = 0; sl < 3; sl++) if (Randomizer_GetAbility(SPECIES_DITTO, 0, sl, 7) != ABILITY_IMPOSTER) ditto++;
        for (u16 sp = 1; sp <= RANDOMIZER_MAX_SPECIES; sp++) if (sp != SPECIES_DITTO) for (int sl = 0; sl < 3; sl++) if (Randomizer_GetAbility(sp, 0, sl, 7) == ABILITY_IMPOSTER) other++;
    }
    printf("ditto without imposter: %ld, imposter on other species: %ld\n", ditto, other);

    {
        long bad = 0, dupe = 0; long counts[400] = {0};
        u16 banned[] = {ABILITY_WONDER_GUARD, ABILITY_IMPOSTER, ABILITY_GULP_MISSILE, ABILITY_SCHOOLING, ABILITY_STANCE_CHANGE, ABILITY_HUNGER_SWITCH, ABILITY_RKS_SYSTEM, ABILITY_FORECAST, ABILITY_TERA_SHIFT};
        for (u32 s2 = 1; s2 <= 300; s2++) {
            vars[RANDOMIZER_SEED_VAR_LOW] = s2 * 31; vars[RANDOMIZER_SEED_VAR_HIGH] = s2 * 17 + 3;
            for (u16 sp = 1; sp <= RANDOMIZER_MAX_SPECIES; sp++) {
                if (sp == SPECIES_DITTO) continue;
                u16 a[3] = { Randomizer_GetAbility(sp, 0, 0, 7), Randomizer_GetAbility(sp, 0, 1, 7), Randomizer_GetAbility(sp, 0, 2, 7) };
                if (a[0] == a[1] || a[0] == a[2] || a[1] == a[2]) dupe++;
                for (int i = 0; i < 3; i++) { counts[a[i]]++; for (unsigned k = 0; k < sizeof banned / sizeof banned[0]; k++) if (a[i] == banned[k]) bad++; }
            }
        }
        printf("banned abilities rolled: %ld, duplicate slots: %ld; Beast Boost %ld, Multiscale %ld, Toxic Chain %ld, Regenerator %ld, Zen Mode %ld, Multitype %ld, Teraform Zero %ld, Embody x4 %ld\n", bad, dupe, counts[ABILITY_BEAST_BOOST], counts[ABILITY_MULTISCALE], counts[ABILITY_TOXIC_CHAIN], counts[ABILITY_REGENERATOR], counts[ABILITY_ZEN_MODE], counts[ABILITY_MULTITYPE], counts[ABILITY_TERAFORM_ZERO], counts[ABILITY_EMBODY_ASPECT]+counts[ABILITY_EMBODY_ASPECT_2]+counts[ABILITY_EMBODY_ASPECT_3]+counts[ABILITY_EMBODY_ASPECT_4]);
    }
    return 0;
}
char space_for_setmondata[16];
