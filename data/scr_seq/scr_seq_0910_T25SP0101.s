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

.include "data/scr_seq/include/event_T25SP0101.inc"


// text archive to grab from: 603.txt

.data


scrdef scr_seq_T25SP0101_000
scrdef scr_seq_T25SP0101_001
scrdef scr_seq_T25SP0101_002
scrdef scr_seq_T25SP0101_003
scrdef scr_seq_T25SP0101_004
scrdef_end

scr_seq_T25SP0101_000:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	hasitem ITEM_COIN_CASE, 1, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _006A
	apply_movement obj_T25SP0101_suit, _0080
	wait_movement
	npc_msg 40
	closemsg
	fade_screen 6, 1, 0, RGB_BLACK
	wait_fade
	casino_game 0, 0
	restore_overworld
	fade_screen 6, 1, 1, RGB_BLACK
	wait_fade
	setvar VAR_TEMP_x4001, 2
	releaseall
	end

_006A:
	npc_msg 38
	apply_movement obj_T25SP0101_suit, _0080
	wait_movement
	npc_msg 39
	goto _00E8

	.balign 4
_0080:

	step 1, 1
	step_end
	.balign 4
_0088:

	step 2, 1
	step_end
	.balign 4
_0090:

	step 3, 1
	step_end
scr_seq_T25SP0101_001:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	get_player_facing VAR_TEMP_x4002
	compare VAR_TEMP_x4002, 1
	goto_if_ne _00BD
	call _00F0
	goto _00C5

_00BD:
	apply_movement obj_T25SP0101_suit, _0080
_00C5:
	wait_movement
	hasitem ITEM_COIN_CASE, 1, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _00E5
	npc_msg 41
	goto _00E8

_00E5:
	npc_msg 39
_00E8:
	wait_button
	closemsg
	releaseall
	end

_00F0:
	get_player_coords VAR_TEMP_x4002, VAR_TEMP_x4003
	compare VAR_TEMP_x4002, 6
	goto_if_ne _0111
	apply_movement obj_T25SP0101_suit, _0088
	goto _0119

_0111:
	apply_movement obj_T25SP0101_suit, _0090
_0119:
	return

scr_seq_T25SP0101_002:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	hasitem ITEM_COIN_CASE, 1, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _0175
	compare VAR_TEMP_x4001, 0
	goto_if_ne _0154
	npc_msg 34
	setvar VAR_TEMP_x4001, 1
	goto _016D

_0154:
	compare VAR_TEMP_x4001, 1
	goto_if_ne _016A
	npc_msg 35
	goto _016D

_016A:
	npc_msg 36
_016D:
	wait_button
	closemsg
	releaseall
	end

_0175:
	compare VAR_TEMP_x4001, 0
	goto_if_ne _018B
	npc_msg 28
	goto _018E

_018B:
	npc_msg 37
_018E:
	touchscreen_menu_hide
	getmenuchoice VAR_SPECIAL_RESULT
	touchscreen_menu_show
	compare VAR_SPECIAL_RESULT, 1
	goto_if_eq _01C5
	npc_msg 31
	setvar VAR_TEMP_x4001, 1
	giveitem_no_check ITEM_COIN_CASE, 1
	npc_msg 32
	goto _00E8

_01C5:
	setvar VAR_TEMP_x4001, 1
	npc_msg 33
	goto _00E8

scr_seq_T25SP0101_003:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	script_overlay_cmd 3, 0
	npc_msg 0
	touchscreen_menu_hide
	scrcmd_116 0, 20, 2
_PR_top:
	menu_init 1, 1, 0, 1, VAR_TEMP_x4000
	menu_item_add 12, 255, 0
	menu_item_add 13, 255, 1
	menu_item_add 11, 255, 2
	menu_exec
	switch VAR_TEMP_x4000
	case 0, _PR_tm_0
	case 1, _PR_held_0
	goto _PR_exit_msg

_PR_tm_0:
	goto_if_set FLAG_UNK_51F, _PR_tm_1
	RandomizePrizeItem 2, 0
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_0_yes
	closemsg
	goto _PR_tm_1
_PR_tm_0_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_51F
	goto _PR_top

_PR_tm_1:
	goto_if_set FLAG_UNK_520, _PR_tm_2
	RandomizePrizeItem 2, 1
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_1_yes
	closemsg
	goto _PR_tm_2
_PR_tm_1_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_520
	goto _PR_top

_PR_tm_2:
	goto_if_set FLAG_UNK_521, _PR_tm_3
	RandomizePrizeItem 2, 2
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_2_yes
	closemsg
	goto _PR_tm_3
_PR_tm_2_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_521
	goto _PR_top

_PR_tm_3:
	goto_if_set FLAG_UNK_522, _PR_tm_4
	RandomizePrizeItem 2, 3
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_3_yes
	closemsg
	goto _PR_tm_4
_PR_tm_3_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_522
	goto _PR_top

_PR_tm_4:
	goto_if_set FLAG_UNK_523, _PR_tm_5
	RandomizePrizeItem 2, 4
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_4_yes
	closemsg
	goto _PR_tm_5
_PR_tm_4_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_523
	goto _PR_top

_PR_tm_5:
	goto_if_set FLAG_UNK_524, _PR_tm_end
	RandomizePrizeItem 2, 5
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_tm_5_yes
	closemsg
	goto _PR_tm_end
_PR_tm_5_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_524
	goto _PR_top

_PR_tm_end:
	npc_msg 42
	wait_button
	closemsg
	goto _PR_top

_PR_held_0:
	goto_if_set FLAG_UNK_525, _PR_held_1
	RandomizePrizeItem 1, 0
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_held_0_yes
	closemsg
	goto _PR_held_1
_PR_held_0_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_525
	goto _PR_top

_PR_held_1:
	goto_if_set FLAG_UNK_526, _PR_held_2
	RandomizePrizeItem 1, 1
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_held_1_yes
	closemsg
	goto _PR_held_2
_PR_held_1_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_526
	goto _PR_top

_PR_held_2:
	goto_if_set FLAG_UNK_527, _PR_held_3
	RandomizePrizeItem 1, 2
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_held_2_yes
	closemsg
	goto _PR_held_3
_PR_held_2_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_527
	goto _PR_top

_PR_held_3:
	goto_if_set FLAG_UNK_528, _PR_held_end
	RandomizePrizeItem 1, 3
	hasspaceforitem VAR_SPECIAL_x8004, VAR_SPECIAL_x8005, VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_nospace
	buffer_item_name 0, VAR_SPECIAL_x8004
	npc_msg 3
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PR_held_3_yes
	closemsg
	goto _PR_held_end
_PR_held_3_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PR_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	take_coins 1
	scrcmd_118 0
	buffer_item_name 0, VAR_SPECIAL_x8004
	getitempocket VAR_SPECIAL_x8004, VAR_SPECIAL_RESULT
	buffer_pocket_name 1, VAR_SPECIAL_RESULT
	npc_msg 10
	giveitem VAR_SPECIAL_x8004, 1, VAR_SPECIAL_RESULT
	setflag FLAG_UNK_528
	goto _PR_top

_PR_held_end:
	npc_msg 42
	wait_button
	closemsg
	goto _PR_top

_PR_nospace:
	npc_msg 5
	goto _PR_top

_PR_nocoins:
	npc_msg 2
	goto _PR_top

_PR_exit_msg:
	npc_msg 1
	wait_button
	closemsg
_PR_exit:
	scrcmd_117
	touchscreen_menu_show
	script_overlay_cmd 3, 1
	releaseall
	end

scr_seq_T25SP0101_004:
	play_se SEQ_SE_DP_SELECT
	lockall
	faceplayer
	script_overlay_cmd 3, 0
	npc_msg 9
	touchscreen_menu_hide
	scrcmd_116 0, 20, 2
	goto_if_set FLAG_UNK_529, _PM_taken
_PM_0:
	RandomizePrizeSpecies VAR_TEMP_x4002, 0, VAR_TEMP_x4003, VAR_TEMP_x4004
	get_party_count VAR_SPECIAL_x8005
	compare VAR_SPECIAL_x8005, 6
	goto_if_ne _PM_0_room
	npc_msg 6
	wait_button
	closemsg
	goto _PR_exit
_PM_0_room:
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	call _PM_offer
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PM_0_yes
	closemsg
	goto _PM_1
_PM_0_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PM_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	give_mon VAR_TEMP_x4002, 15, 0, VAR_TEMP_x4003, 0, VAR_SPECIAL_RESULT
	buffer_players_name 0
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	npc_msg 8
	take_coins 1
	scrcmd_118 0
	setflag FLAG_UNK_529
	goto _PR_exit

_PM_1:
	RandomizePrizeSpecies VAR_TEMP_x4002, 1, VAR_TEMP_x4003, VAR_TEMP_x4004
	get_party_count VAR_SPECIAL_x8005
	compare VAR_SPECIAL_x8005, 6
	goto_if_ne _PM_1_room
	npc_msg 6
	wait_button
	closemsg
	goto _PR_exit
_PM_1_room:
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	call _PM_offer
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PM_1_yes
	closemsg
	goto _PM_2
_PM_1_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PM_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	give_mon VAR_TEMP_x4002, 15, 0, VAR_TEMP_x4003, 0, VAR_SPECIAL_RESULT
	buffer_players_name 0
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	npc_msg 8
	take_coins 1
	scrcmd_118 0
	setflag FLAG_UNK_529
	goto _PR_exit

_PM_2:
	RandomizePrizeSpecies VAR_TEMP_x4002, 2, VAR_TEMP_x4003, VAR_TEMP_x4004
	get_party_count VAR_SPECIAL_x8005
	compare VAR_SPECIAL_x8005, 6
	goto_if_ne _PM_2_room
	npc_msg 6
	wait_button
	closemsg
	goto _PR_exit
_PM_2_room:
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	call _PM_offer
	getmenuchoice VAR_SPECIAL_RESULT
	compare VAR_SPECIAL_RESULT, 0
	goto_if_eq _PM_2_yes
	closemsg
	goto _PM_end
_PM_2_yes:
	get_coin_amount VAR_SPECIAL_x8006
	compare VAR_SPECIAL_x8006, 1
	goto_if_lt _PM_nocoins
	npc_msg 4
	play_se SEQ_SE_DP_REGI
	give_mon VAR_TEMP_x4002, 15, 0, VAR_TEMP_x4003, 0, VAR_SPECIAL_RESULT
	buffer_players_name 0
	buffer_species_name 1, VAR_TEMP_x4002, 0, 0
	npc_msg 8
	take_coins 1
	scrcmd_118 0
	setflag FLAG_UNK_529
	goto _PR_exit

_PM_offer:
	compare VAR_TEMP_x4004, 1
	goto_if_eq _PM_offer_1
	compare VAR_TEMP_x4004, 2
	goto_if_eq _PM_offer_2
	compare VAR_TEMP_x4004, 3
	goto_if_eq _PM_offer_3
	compare VAR_TEMP_x4004, 4
	goto_if_eq _PM_offer_4
	compare VAR_TEMP_x4004, 5
	goto_if_eq _PM_offer_5
	compare VAR_TEMP_x4004, 6
	goto_if_eq _PM_offer_6
	compare VAR_TEMP_x4004, 7
	goto_if_eq _PM_offer_7
	npc_msg 7
	return
_PM_offer_1:
	npc_msg 45
	return
_PM_offer_2:
	npc_msg 46
	return
_PM_offer_3:
	npc_msg 47
	return
_PM_offer_4:
	npc_msg 48
	return
_PM_offer_5:
	npc_msg 49
	return
_PM_offer_6:
	npc_msg 50
	return
_PM_offer_7:
	npc_msg 51
	return

_PM_end:
	npc_msg 44
	wait_button
	closemsg
	goto _PR_exit

_PM_nocoins:
	npc_msg 2
	wait_button
	closemsg
	goto _PR_exit

_PM_taken:
	npc_msg 43
	wait_button
	closemsg
	goto _PR_exit
	.balign 4
