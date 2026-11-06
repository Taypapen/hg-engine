#ifndef REPEL_H
#define REPEL_H

#include "types.h"

#include "save.h"
#include "script.h"

bool32 PlayerStepEvent_RepelCounterDecrement(SaveData *saveData, FieldSystem *fieldSystem);

u16 Repel_GetMostRecent();
// normal repels last at most 250 steps, so a step count of 255 marks the Infinite Repel as on
#define INFINITE_REPEL_STEPS 255

BOOL Repel_Use(u16 item_id, u32 heap_id);
u8 Repel_GetSteps(u16 item_id, u32 heap_id);

#endif
