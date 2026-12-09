# HeartGold Nuzlocke romhack — working notes

Everything learned while building this hack on hg-engine (branch `runtime-randomizer`). Written so the work can be picked up on a new
machine or in a new Claude session. Companion files: `documentation/native_harnesses/` (h9.c, h10.c: native test programs for the
randomizer), the helper scripts in `scripts/` (listed below), and the git history (every change is its own commit with a clear message).

## 0. First things first on a new computer
- The branch `runtime-randomizer` is **only committed locally** (there is no `origin/runtime-randomizer`). Push it
  (`git push -u origin runtime-randomizer`) or copy the whole `~/git/hg-engine` folder (include `.git`) before wiping the machine.
- Not in git and regenerable: `test.nds` / `rom.nds` (your base ROM `rom.nds` must be supplied by you), `build/`, the script dump
  (see section 3), disassemblies.
- Claude Code scratch files live under `~/.claude/jobs/*/tmp` and will be lost; nothing important should depend on them.

## 1. Building
- `make` produces `test.nds` (from the base ROM `rom.nds`). On macOS it needs the Xcode SDK, otherwise a "tapi" error:
  `export SDKROOT=$(ls -d /Applications/Xcode*.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX26.2.sdk | head -1)`
- Config switches are in `include/config.h` (IMPLEMENT_RANDOMIZER, RARE_CANDY_TO_LEVEL_CAP, CRITICAL_CAPTURE_BY_BADGES,
  MINIMUM_CATCH_RATE, ALLOW_LEVEL_CAP_EVOLVE, DELETABLE_HMS, HM_WITHOUT_MOVE, ...).
- Hooks: file `hooks` (`arm9 Name addr reg`, `00NN Name addr reg` for overlay NN). `bytereplacement` patches raw bytes
  (`arm9 02ADDR hex...`; used e.g. to make Battle Style default to SET: `arm9 0202ACCC 01 43`, a Thumb `bics`→`orrs`).
  Symbols for ROM functions go in `rom.ld` (`Name = 0xADDR | 1;` for Thumb).
- Code region is nearly full: big tables live in ROM data archives (code addons 9_21 items, 9_22 species) read with
  `ReadFromNarcMemberByIdPair`. Generated files: `src/randomizer_tables.c`, `data/RandomizerSpecies.c`, `data/RandomizerItems.c`,
  `include/randomizer_tables.h`, `include/randomizer_items.h`, `include/randomizer_regions.h`.
- The user tests builds themselves in an emulator and reports back. Nothing here was verified by running the game; many items are
  "built and committed, untested". When something breaks, suspect: new script commands, temp-var collisions, text archive indexes.

## 2. Helper scripts (all in `scripts/`)
- `gen_randomizer_tables.py` — species BST table, learnset helpers, regional species, family roots (re-run after changing stats/evolutions).
- `gen_randomizer_items.py` — the item pool. Pool entry = u16: bits 0-11 item id, bits 12-14 category (1 held, 2 TM, 3 berry, 4 training,
  5 field, 6 valuable), bit 15 "give only one" (unused now). Blacklists live at the top of the file (nuggets, Rare Candy, evolution-only items,
  Hyper berries/teacups with no description or icon, Heart Scale, Escape Rope, battle items are excluded; mints out).
- `gen_randomizer_regions.py` — which regional form each regional species is (for "Would you like Alolan Rattata?").
- `trainer_levels.py list [filter]` / `set ID SLOT LEVEL` — inspect/change trainer party levels in `data/Trainers.c`.
- `encounter_levels.py list [filter]` / `set AREA LEVEL` — wild encounter levels in `data/Encounters.c` (sets every slot: grass, surf, rods).
- `scale_trainers.py [--apply]` + `trainer_locations.json` — scales Johto trainer levels (rules in its docstring). Overrides/area levels
  are at the top of the file. Rerun after changing area levels or gym leaders. `trainer_locations.json` maps trainer id → map(s).
- Zsh gotcha: a quoted string in a `for` loop does not word-split; call scripts with explicit arguments.

## 3. Script/text system
- Dump the ROM's scripts to read them: `make dump_scripts DUMP_ROM=rom.nds` (output includes `scr_seq/*.s`, `text/`, `eventdata/zone_event/*.json`).
  Only files present in `data/scr_seq/` replace the ROM's script members, so to edit one: copy it from the dump (+ its
  `include/event_<MAP>.inc` into `data/scr_seq/include/`), then edit. Map event JSON shows which NPC/trainer is where (script = trainer id for trainers).
- Text: `data/text/NNN.txt` (vanilla-format) and `data/text/custom/NNN.txt` (full replacement of archive NNN; get the original from the dump's
  `text/custom/`). One message per line, `\n` `\r` `\f` literal backslash escapes, CRLF line endings are fine. New messages are appended at the end
  (index = line number − 1). `{STRVAR_1 3, 0, 0}` = player name, `{STRVAR_1 0, 1, 0}` = species name from `buffer_species_name 1`,
  `{STRVAR_1 8, 0, 0}` = item name from `buffer_item_name 0`. A script header comment `text archive to grab from: NNN.txt` names the archive.
  Menu entry text is fixed per option (can't show runtime names), so variable offers are done as sequential yes/no messages.
- Script commands: command 208 is reused for custom commands via `RunNewCommand` (src/script_new_cmds.c, macros in
  `asm/include/scriptmacros.inc`): 0 queue repel, 1 RandomizeItem, 2 GetPartySlotForHm, 3 RandomizeItemKeepCount, 4 RandomizePrizeItem
  (category, slot), 5 RandomizePrizeSpecies (result var, slot, form var, region-kind var), 6 RandomizeGiftSpecies (result var, base species literal,
  form var), 7 RandomizeGiftSpeciesVar (base var, result var, form var). `give_mon species, level, item, form, ability, result` — every
  arg accepts a variable (verified in disassembly); a regional form is passed in the `form` arg.
- Free flags used by this hack: `FLAG_UNK_51F`..`FLAG_UNK_529` (Goldenrod Game Corner "bought once" ×10 and "took a Pokémon" ×1). These were
  confirmed unused in scripts/events/src only; the ROM's own code was not checked. Temp vars `VAR_TEMP_x400E/x400F` are used by gift scripts
  (the temp vars 4002/4003 collide with other uses in several maps).
- Script command handler table: in `base/arm9.bin`, the pointer for command id `n` is at file offset `0xFAF28 - 4*(138 - n)` (id 138 `give_egg` sits at 0xFAF28, i.e.
  address 0x020FAF28); e.g. 137 give_mon handler = 0x0204D088, 452 = 0x02042B1C. Script var read helper = 0x0203FE2C (ReadHalfword) + 0x020403AC (VarGet).
- Flags/vars constants: `asm/include/flags.inc`, `vars.inc`. Flag names `FLAG_UNK_xxx` use the hex of the numeric id.

## 4. Randomizer (src/randomizer.c, include/randomizer.h)
- Per-save seed in vars 0x416D/0x416E; `Randomizer_Hash(seed,a,b)`. Species replacement = uniform pick among species whose BST is within
  ±10% (min ±30) of the original (`Randomizer_PickReplacementSpecies`, `Randomizer_PickSpeciesNearBst`). Pool includes regional forms as
  separate ids (> 1075), split into base+form by `Randomizer_SplitSpecies`. Unown is never a replacement but *is* replaced (rolled near BST 336).
  Wild encounters re-roll every battle; trainers key on (trainer id, slot); starters near vanilla BST with 5 perfect IVs.
- Abilities: per evolution family; two + hidden; Imposter only on Ditto; removed: Wonder Guard, Gulp Missile, Schooling, Stance Change, Hunger
  Switch, RKS System, Forecast, Tera Shift. Species-locked abilities have lite versions/aliases (Battle Bond→Beast Boost, Zen Mode custom,
  Power Construct like Stamina on SpD, Tera Shell/Disguise→Multiscale, Ice Face→Ice Scales, Shields Down→Anger Shell, Poison Puppeteer→Toxic
  Chain, Zero to Hero→Regenerator, Multitype→Protein-like, Embody Aspect 4 variants, Teraform Zero = Air Lock + remove terrain). Alias
  mechanism: `GetLiteAbilityEffect` used by `GetBattlerAbility` (src/battle/other_battle_calculators.c); descriptions/names kept per user request.
- Learnsets: identical fixed levels for every species: 3 moves at level 1, then 2 at 17, 2 at 21, 1 at 24, 2 at 30, 2 at 34, 1 at 36, 2 at 40
  (one below each level cap so level-up evolutions don't skip moves). ≥ half of the moves are own-type; no move > 100 BP before level 20; starting
  moves include an attack and an own-type move. TMs: each machine teaches a different pool move (permutation); every mon can learn every TM.
- Items: ground/NPC items replaced from the pool (`Randomizer_RandomizeScriptItem`), no one-copy limit, no mints, battle items removed.
  Prize items: `Randomizer_GetPrizeItem(category, slot)` (deterministic per save, distinct within a category).
- Evolutions (data/Evolutions.c): friendship/time-of-day/party/move/item-specific methods converted to levels, approved table (four are Linking-Cord
  only), evolutions above the final cap moved to 52 (12 moved to 41), random regional branching only for the first group (e.g. Rufflet),
  `Randomizer_GetEvolutionForm`. Evolution-only items removed from pool.
- Legendaries: static legendary encounters become another legendary (117-species list `sLegendaries`: legendary, mythical, Ultra Beast, Paradox,
  final stage only) through a seeded permutation (no two map to the same). Roamers (Raikou, Entei, Latias, Latios), Deoxys on Route 3 and event
  gifts are NOT covered.
- Gifts: Eevee (Bill), Tyrogue, Dratini, Oak's Kanto starters, Steven's Hoenn starters, Pewter fossils, Togepi egg (random ~500 BST, any stage,
  hatches in 1 egg cycle) and Game Corner Pokémon prizes are randomized near the original BST (`Randomizer_GetGiftSpecies`). Not randomized:
  Cianwood Tentacool, Primo egg codes, Sinnoh event gifts.
- Wild mon swap clears all 4 move slots before `InitBoxMonMoveset` (otherwise old + new moves leave a 4-move mon below level 13).

## 5. Gameplay changes (where to find them)
- Level caps by badges (src/pokemon.c `sLevelCapByBadges`): 13, 18, 22, 25, 31, 35, 37, 41, 52. Rare Candy = key item "Super Rare Candy"
  (levels to cap; also at cap if it triggers an evolution). Infinite Repel / Porta Heal key items are registerable (field use via
  `FieldSystem_CreateTask`, rom.ld 0x020504F0; `TaskManager_Call` on the field task manager crashes when idle). No battle EVs. HMs usable
  without the move, DELETABLE_HMS, Fly changes, Linking Cord. Critical capture 1.0× then 1.5× after 4 badges; min catch rate 20; Meltan,
  Kubfu, Mantyke, Beldum catch rate 45. All Poké Ball scenes give Big Nuggets plus 5 of a random item.
- Intro shortened (Oak, Mom+Pokégear, Elm number at lab, Gent gives shoes + Map Card + Apricorn Box once, no catching tutorial, items given
  there). The Elm-lab scene also sets the "Azalea Rocket event done" flags (Slowpoke Well open, Rockets/Kurt hidden, Bugsy's gym open):
  `data/scr_seq/scr_seq_0843_T20R0101.s`. Existing saves keep their old state.
- Apricorn trees give a random item (script 0150 + text 023 override; trees regrow with the same item per tree).
- Goldenrod Game Corner (map `T25SP0101`; `T25R1101` is unused): everything costs 1 coin; TM gentleman = 6 random TMs + 4 random held
  items, each purchasable once; Pokémon gentleman = 3 random species (regional forms allowed, form named in the offer), only 1 Pokémon total.
  Celadon Game Corner Pokémon prizes randomized, same sequential offers, original prices.
- Trainers: levels scaled by area (scale_trainers.py). Gym leaders: Falkner 12/12/13, Bugsy Scyther 17 + Meditite 16×2, Whitney Clefairy 19,
  Miltank 20, Magneton 22, Clefairy 19, plus extra Pokémon for Morty/Chuck/Jasmine/Pryce/Clair. Items: Falkner 2 Potions, Bugsy 2 Super
  Potions, Whitney 2 Super Potions. Falkner and all Johto gym trainers use the expert AI flags. Fixed a bug where Whitney's and Pryce's added
  Pokémon were nested inside a previous entry (malformed braces) and never appeared.
- Wild encounter levels (encounter_levels.py): R29/R30/Cherrygrove/R31/Dark Cave(R31 side) 8; Violet/Sprout 9; R32 10 (R32 trainers scale
  from 13, they're only reachable after the gym); Ruins of Alph 10; then 13 / 17 / 20 / 25 / 29 / 32 / 36 / 42 / 45 per progression.
  Gym order assumption is the usual one; after Morty the order can branch.
- First rival battle in Cherrygrove uses the Passerby "Boy" trainers 495-497 (level 8), not the Silver entries 2/3/265.
- Battle Style defaults to SET for new games. Gym leader AI info: see section 7.

## 6. Reverse-engineering facts (ROM addresses, for hooking)
- Overlay bases: ov12 (battle) = 0x022378C0, ov10 (AI) = 0x0221BE20, overlay table in `base_dsrom/arm9_overlays/overlays.yaml` (decimal).
- Disassemble: `arm-none-eabi-objdump -D -b binary -marm -Mforce-thumb --adjust-vma=<base> <file>`; ARM9 main loads at 0x02000000.
- Options defaults function around 0x0202ACB4 (text speed=1, sound, battle style bit 0x40 cleared → patched to set).
- Roamer code: `src/field_roamer.c` (hardcoded Raikou/Entei/Latias/Latios species). Move menu UI: `src/battle/battle_input.c` (Mega button
  already added there; touch table `SkillMenuTouchData`), `BI_PARAM` in include/sprite.h. A move-info popup (L button) was scoped but not
  built: needs the key-read spot in the fight menu, a top-screen text window, and testing in an emulator.
- Trainer AI: flags in `include/trainer_data.h`; move-score flags run in ov10 `AI_SelectMove` (0x0221BEF4, hooked as `AISelectMove`).
  Voluntary switch logic (from a subagent's disassembly reading, unverified by play): `AI_PickCommand` 0x022205BC (1 fight, 2 item, 3 switch),
  `AI_ShouldSwitch` 0x022203A4, replacement picker ov12 0x02258800; triggers: Perish Song 0, Wonder Guard foe, all moves ineffective, absorbing
  ability (Flash Fire/Water Absorb/Volt Absorb), asleep+Natural Cure, immune/resist the last hit. Vetoes: has a super-effective move (1/10 pass
  per move), +4 stat stages, trapped. It does NOT read aiFlags, so every trainer gets it. Not considered: low HP, status, Leech Seed, etc.
  Known suspicious bits: Wonder Guard check reads the vanilla ability byte; some move checks read the vanilla 468-move table.

## 7. Ideas discussed but not done
- AI improvements: expert flags on more trainers, items for leaders, better switching (flag-gated), fix the two suspicious checks above.
- Battle UI: L-button move info panel (power/category/accuracy/description/type), stat-stage viewer, type icons, weather/terrain turn counters.
- Roamers and Deoxys as legendary randomization targets; removing legendaries from the normal replacement pool; legendary Unown chance.
- Linking Cord NPC shop; later-level learnset levels (user will provide after playtesting); Kurt's Fast Ball (skipped with the Rocket event).

## 8. Working preferences of the user
- Wants confirmation of what was/wasn't verified; tests builds in an emulator and reports back; likes concise summaries with tables and
  explicit lists of limits. Asks for suggestions before large changes. Commits are made after each requested change.
