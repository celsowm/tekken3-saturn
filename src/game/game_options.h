/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * GAME OPTION, the options page's nine settings (Tekken3Remake docs/research/code/modes.md, "Options": the table
 * of variables and values, FUN_800DAF2C's copy into the fight, and the round time's (option + 2) · 600 timer).
 * The values are saved in Backup RAM (options_save) and travel to each fight in the boot argument. */
#ifndef T3_GAME_OPTIONS_H
#define T3_GAME_OPTIONS_H
#include <stdint.h>

/* The items, top to bottom as the page lists them. */
enum {
    T3_OPT_DIFFICULTY, T3_OPT_FIGHT_COUNT, T3_OPT_ROUND_TIME, T3_OPT_CHARACTER_CHANGE, T3_OPT_GUARD_DAMAGE,
    T3_OPT_CURSOR_HOLD, T3_OPT_QUICK_SELECT, T3_OPT_BGM, T3_OPT_SPEAKER, T3_OPT_ITEMS
};
enum { T3_DIFFICULTY_EASY, T3_DIFFICULTY_MEDIUM, T3_DIFFICULTY_HARD };
enum { T3_FIGHT_COUNT_VALUES = 5 };      /* rounds to win: 1 to 5 */
enum { T3_ROUND_TIME_INFINITE = 5, T3_ROUND_TIME_VALUES = 6 };   /* 20, 30, 40, 50, 60 seconds, then infinity */
enum { T3_BGM_ARRANGE, T3_BGM_ARCADE, T3_BGM_SILENT, T3_BGM_VALUES };
enum { T3_SPEAKER_MONO, T3_SPEAKER_STEREO, T3_SPEAKER_VALUES };
enum { T3_GAME_OPTIONS_BYTES = 2 };

typedef struct {
    uint8_t difficulty;          /* T3_DIFFICULTY_*: the CPU's AI group */
    uint8_t fight_count;         /* 0 to 4: rounds to win is this + 1 */
    uint8_t round_time;          /* 0 to 4: 20 to 60 seconds; T3_ROUND_TIME_INFINITE */
    uint8_t character_change;    /* CHARACTER CHANGE AT CONTINUE: 0 NO, 1 YES */
    uint8_t guard_damage;        /* GUARD DAMAGE: 0 NO, 1 YES */
    uint8_t cursor_hold;         /* SELECT CURSOR HOLD: 0 NO, 1 YES */
    uint8_t quick_select;        /* QUICK SELECT: 0 NO, 1 YES */
    uint8_t bgm;                 /* T3_BGM_* */
    uint8_t speaker;             /* T3_SPEAKER_* */
} t3_game_options_t;

/* The original's defaults: MEDIUM, 2 rounds, 40 seconds, NO, NO, NO, NO, ARRANGE, STEREO. */
void t3_game_options_default(t3_game_options_t* o);
/* How many values the item has (the page wraps through them). */
unsigned t3_game_options_values(unsigned item);
/* The item's value field, for reading and changing it. NULL for an unknown item. */
uint8_t* t3_game_options_field(t3_game_options_t* o,unsigned item);
/* The rounds to win (1 to 5). */
unsigned t3_game_options_rounds(const t3_game_options_t* o);
/* The round's timer in frames: the original's (option + 2) · 600, so 40 seconds is 2400. Infinity uses the
 * longest value and stops it (t3_game_options_infinite). */
unsigned t3_game_options_round_frames(const t3_game_options_t* o);
int t3_game_options_infinite(const t3_game_options_t* o);
/* Two bytes: difficulty, fight count and round time in the first; the toggles, BGM and speaker in the second. */
void t3_game_options_pack(const t3_game_options_t* o,uint8_t out[T3_GAME_OPTIONS_BYTES]);
/* Returns 0 and the defaults when a value is out of range (a damaged or foreign record). */
int t3_game_options_unpack(const uint8_t in[T3_GAME_OPTIONS_BYTES],t3_game_options_t* o);

#endif
