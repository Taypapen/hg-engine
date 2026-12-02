#include "../include/config.h"
#include "../include/constants/file.h"
#include "../include/pokemon.h"
#include "../include/randomizer.h"
#include "../include/repel.h"
#include "../include/roamer.h"
#include "../include/save.h"
#include "../include/script.h"
#include "../include/types.h"

#define SCRIPT_NEW_CMD_REPEL_USE     0
#define SCRIPT_NEW_CMD_RANDOMIZE_ITEM 1
#define SCRIPT_NEW_CMD_GET_HM_USER    2
#define SCRIPT_NEW_CMD_RANDOMIZE_ITEM_KEEP_COUNT 3
#define SCRIPT_NEW_CMD_PRIZE_ITEM 4
#define SCRIPT_NEW_CMD_PRIZE_SPECIES 5
#define SCRIPT_NEW_CMD_GIFT_SPECIES 6
#define SCRIPT_NEW_CMD_GIFT_SPECIES_VAR 7

#define SCRIPT_NEW_CMD_MAX 256

// the party slot that should use an HM move: one that knows it, else (with HM_WITHOUT_MOVE) the first Pokémon that is not an egg.
// 6 means nobody, which is what the scripts check for
static u16 FindHmUser(struct Party *party, u16 move)
{
    u16 fallback = 6;

    for (int i = 0; i < party->count; i++) {
        struct PartyPokemon *mon = Party_GetMonByIndex(party, i);

        if (GetMonData(mon, MON_DATA_IS_EGG, NULL)) {
            continue;
        }
        if (fallback == 6) {
            fallback = (u16)i;
        }
        for (int j = 0; j < MAX_MON_MOVES; j++) {
            if (GetMonData(mon, MON_DATA_MOVE1 + j, NULL) == move) {
                return (u16)i;
            }
        }
    }
#ifdef HM_WITHOUT_MOVE
    return fallback;
#else
    return 6;
#endif
}

BOOL Script_RunNewCmd(SCRIPTCONTEXT *ctx)
{
    u8 sw = ScriptReadByte(ctx);
    u16 arg0 = ScriptReadHalfword(ctx);

    switch (sw) {
    case SCRIPT_NEW_CMD_REPEL_USE:;
#ifdef IMPLEMENT_REUSABLE_REPELS
        u16 most_recent_repel = Repel_GetMostRecent();
        SetScriptVar(arg0, most_recent_repel);
        Repel_Use(most_recent_repel, HEAPID_MAIN_HEAP);
#endif
        break;

    case SCRIPT_NEW_CMD_GET_HM_USER: {
        u16 move = ScriptReadHalfword(ctx);

        SetScriptVar(arg0, FindHmUser(SaveData_GetPlayerPartyPtr(ctx->fsys->savedata), move));
        break;
    }

#ifdef IMPLEMENT_RANDOMIZER
    case SCRIPT_NEW_CMD_RANDOMIZE_ITEM:
        Randomizer_RandomizeScriptItem(ctx->fsys, arg0);
        break;

    case SCRIPT_NEW_CMD_RANDOMIZE_ITEM_KEEP_COUNT: {
        u16 count = VarGet(ctx->fsys, 0x8005);

        Randomizer_RandomizeScriptItem(ctx->fsys, arg0);
        SetScriptVar(0x8005, count);
        break;
    }

    case SCRIPT_NEW_CMD_PRIZE_ITEM: {
        u16 slot = ScriptReadHalfword(ctx);

        SetScriptVar(0x8004, Randomizer_GetPrizeItem(arg0, slot));
        SetScriptVar(0x8005, 1);
        break;
    }

    case SCRIPT_NEW_CMD_GIFT_SPECIES: {
        u16 base = ScriptReadHalfword(ctx);
        u16 formVar = ScriptReadHalfword(ctx);
        u16 species;
        u32 form;

        Randomizer_SplitSpecies(Randomizer_GetGiftSpecies(base), &species, &form);
        SetScriptVar(arg0, species);
        SetScriptVar(formVar, form);
        break;
    }

    case SCRIPT_NEW_CMD_GIFT_SPECIES_VAR: {
        u16 outVar = ScriptReadHalfword(ctx);
        u16 formVar = ScriptReadHalfword(ctx);
        u16 species;
        u32 form;

        Randomizer_SplitSpecies(Randomizer_GetGiftSpecies(VarGet(ctx->fsys, arg0)), &species, &form);
        SetScriptVar(outVar, species);
        SetScriptVar(formVar, form);
        break;
    }

    case SCRIPT_NEW_CMD_PRIZE_SPECIES: {
        u16 slot = ScriptReadHalfword(ctx);
        u16 formVar = ScriptReadHalfword(ctx);
        u16 kindVar = ScriptReadHalfword(ctx);
        u16 id = Randomizer_GetPrizeSpecies(slot);
        u16 species;
        u32 form;

        Randomizer_SplitSpecies(id, &species, &form);
        SetScriptVar(arg0, species);
        SetScriptVar(formVar, form);
        SetScriptVar(kindVar, Randomizer_GetRegionalKind(id));
        break;
    }
#endif

    default:
        break;
    }

    return FALSE;
}

#ifdef EXPAND_ROAMERS
BOOL LONG_CALL ScrCmd_CreateRoamer(SCRIPTCONTEXT *ctx)
{
    u8 roamerNo = ScriptReadByte(ctx);
    Save_CreateRoamerByID(ctx->fsys->savedata, roamerNo);
    return FALSE;
}
#endif // EXPAND_ROAMERS
