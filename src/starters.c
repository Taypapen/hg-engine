#include "../include/config.h"
#include "../include/constants/file.h"
#include "../include/message.h"
#include "../include/window.h"
#include "../include/constants/species.h"
#include "../include/pokemon.h"
#include "../include/randomizer.h"
#include "../include/types.h"

extern u32 space_for_setmondata;
extern u32 sStarterChoiceCries[];

void LONG_CALL GetMonSpriteCharAndPlttNarcIdsEx(MON_PIC *picdata, u16 mons_no, u8 dir, u8 col, u8 form_no, u8 a5, u32 personality);

// Use MON_WITH_FORM(SPECIES_NAME, form) to specify a starter
// with a form.
//
// Keep in mind that these choices will impact Rival team
// determination in the appropriate trigger-scripts.
//
// The text during the starter-selection sequence (text archive 190) shows the
// names of the chosen species through StarterChoice_PrintMessage below.
static const u16 sStarterChoices[3] = {
    SPECIES_CHIKORITA,
    SPECIES_CYNDAQUIL,
    SPECIES_TOTODILE,
};

#ifdef IMPLEMENT_RANDOMIZER
// forms of the randomized starters (a starter can be a regional form); filled in by CreateStarter_SetStarterSpecies
static u32 sRolledStarterForms[3];
#endif

static u32 GetStarterForm(int slot)
{
#ifdef IMPLEMENT_RANDOMIZER
    return sRolledStarterForms[slot];
#else
    return sStarterChoices[slot] >> 11;
#endif
}

/**
 *  @brief fills the given array with the species ids of the starter choices
 *
 *  @param species pointer to the species array
 */
void LONG_CALL CreateStarter_SetStarterSpecies(int *species)
{
#ifdef IMPLEMENT_RANDOMIZER
    u16 base[3];
    u16 picks[3];

    for (int i = 0; i < 3; i++) {
        base[i] = sStarterChoices[i] & 0x7FF;
    }
    Randomizer_GetStarterSpecies(base, picks);
    for (int i = 0; i < 3; i++) {
        u16 baseSpecies;

        Randomizer_SplitSpecies(picks[i], &baseSpecies, &sRolledStarterForms[i]);
        species[i] = baseSpecies;
    }
#else
    for (int i = 0; i < 3; i++) {
        // strip off form
        species[i] = sStarterChoices[i] & 0x7FF;
    }
#endif
}

/**
 *  @brief wrap the CreateMon call within CreateStarter to allow for starter forms
 *
 *  @param mon the PartyPokemon pointer
 *  @param species the species id
 *  @param slot starter choice (0-2)
 */
void LONG_CALL CreateStarter_CreateMon(struct PartyPokemon *mon, int species, int slot)
{
    u32 form = 0;

    if (slot >= 0 && slot < 3) {
        form = GetStarterForm(slot);
    }

    space_for_setmondata = form;
    PokeParaSet(mon, species, 5, 32, FALSE, 0, 0, 0);
    space_for_setmondata = 0;

    if (form != 0) {
        SetMonData(mon, MON_DATA_FORM, &form);
    }

    // the starter has perfect IVs in five of its six stats; the remaining one is left as it was rolled
    {
        u32 skipped = gf_rand() % 6;
        u32 perfect = 31;

        for (u32 stat = 0; stat < 6; stat++) {
            if (stat != skipped) {
                SetMonData(mon, MON_DATA_HP_IV + stat, &perfect);
            }
        }
        RecalcPartyPokemonStats(mon);
    }
}

/**
 *  @brief wrap the GetMonSpriteCharAndPlttNarcIdsEx call within createMonSprites to handle starter forms
 *
 *  @param pic MON_PIC pointer
 *  @param species species id
 */
void LONG_CALL CreateMonSprites_HandleForm(MON_PIC *pic, u16 species, u8 gender, u8 shiny, int slot)
{
    u32 form = 0;

    if (slot >= 0 && slot < 3) {
        form = GetStarterForm(slot);
        sStarterChoiceCries[slot] = (form == 0) ? species : PokeOtherFormMonsNoGet(species, form);
    }

    GetMonSpriteCharAndPlttNarcIdsEx(pic, species, gender, 2, shiny, 0, 0);

    if (form != 0) {
        GetOtherFormPic(pic, species, 2, shiny, form);
    }
}

#define STARTER_CHOICE_MSG_FILE  190
#define SPECIES_NAMES_MSG_FILE   237
#define STARTER_MSG_FIRST_PROMPT 1 // messages 1-3 ask about each ball's Pokémon, 4-6 say which Pokémon is in the ball

void LONG_CALL DrawFrameAndWindow2(void *window, BOOL dont_copy_to_vram, u16 baseTile, u8 palette_num);
void LONG_CALL StringExpandPlaceholders(MessageFormat *messageFormat, String *dest, String *src);
MessageFormat *LONG_CALL MessageFormat_New_Custom(u32 count, u32 maxLen, u32 heapId);
void LONG_CALL MessageFormat_Delete(MessageFormat *messageFormat);

/**
 *  @brief replacement for the starter selection screen's text printer (overlay 61), which prints a message of text archive 190
 *         into a window. The messages for the three balls name the vanilla starter; here the name of the species that
 *         ball really holds is put into the message through a placeholder ({STRVAR_1 0, 1, 0})
 *
 *  @param window window to print into
 *  @param heapId heap to allocate from
 *  @param drawFrame whether to draw the window frame (otherwise just copy the window to VRAM)
 *  @param msgFile text archive to read
 *  @param msgId message to print
 *  @param color text color and background
 *  @param speed text speed
 *  @param slot where the allocated message string is stored; must hold no string yet
 *  @return id of the text printer
 */
u8 LONG_CALL StarterChoice_PrintMessage(void *window, u32 heapId, u32 drawFrame, u32 msgFile, u32 msgId, u32 color, u32 speed, String **slot)
{
    MsgData *msgData = NewMsgDataFromNarc(MSGDATA_LOAD_DIRECT, ARC_MSG_DATA, msgFile, heapId);
    String *message = NewString_ReadMsgData(msgData, msgId);
    u8 printer;

    if (msgFile == STARTER_CHOICE_MSG_FILE && msgId >= STARTER_MSG_FIRST_PROMPT && msgId < STARTER_MSG_FIRST_PROMPT + 6) {
        int species[3];
        MessageFormat *msgFmt = MessageFormat_New_Custom(2, 64, heapId);
        MsgData *nameData = NewMsgDataFromNarc(MSGDATA_LOAD_DIRECT, ARC_MSG_DATA, SPECIES_NAMES_MSG_FILE, heapId);
        String *name;
        String *expanded = String_New(512, heapId);

        CreateStarter_SetStarterSpecies(species);
        name = NewString_ReadMsgData(nameData, PokeOtherFormMonsNoGet(species[(msgId - STARTER_MSG_FIRST_PROMPT) % 3], GetStarterForm((msgId - STARTER_MSG_FIRST_PROMPT) % 3)));
        SetStringAsPlaceholder(msgFmt, 1, name, NULL);
        StringExpandPlaceholders(msgFmt, expanded, message);
        String_Delete(name);
        DestroyMsgData(nameData);
        MessageFormat_Delete(msgFmt);
        String_Delete(message);
        message = expanded;
    }

    *slot = message;
    FillWindowPixelBuffer(window, (u8)color);
    printer = AddTextPrinterParameterizedWithColor(window, 1, message, 0, 0, speed, color, NULL);
    if (drawFrame) {
        DrawFrameAndWindow2(window, FALSE, 0x200, 0);
    } else {
        CopyWindowToVram(window);
    }
    DestroyMsgData(msgData);
    return printer;
}
