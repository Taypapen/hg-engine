.include "asm/include/interop_macros.inc"

.include "asm/include/scriptmacros.inc"
.include "asm/include/flags.inc"
.include "asm/include/soundeffects.inc"
.include "asm/include/vars.inc"

.include "asm/include/events.inc"
.include "asm/include/game_stats.inc"
.include "asm/include/maps.inc"
.include "asm/include/map_sections.inc"
.include "asm/include/movements.inc"
.include "asm/include/rankings.inc"
.include "asm/include/spawns.inc"
.include "asm/include/std_scripts.inc"
.include "asm/include/trainers.inc"

#include "constants/item.h"
#include "constants/moves.h"
#include "constants/species.h"


// text archive to grab from: 023.txt

.data


scrdef scr_seq_0150_000
scrdef_end

scr_seq_0150_000:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	npc_msg 0
	closemsg
	anim_apricorn_tree VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _0088
	setvar VAR_SPECIAL_x8004, ITEM_ORAN_BERRY
	setvar VAR_SPECIAL_x8005, 1
	callstd std_give_item_verbose
	closemsg
	releaseall
	end

_0088:
	wait 15, VAR_SPECIAL_RESULT
	npc_msg 2
	wait_button
	closemsg
	releaseall
	end
	.balign 4
