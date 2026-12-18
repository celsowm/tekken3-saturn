/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * KEY CONFIGURATION (Tekken3Remake docs/research/code/modes.md, "Key configuration" and FUN_8002A014, FUN_800DE7B4;
 * fighter_input.gd's STEP key helper). Each pad button of a player gets one of 13 actions: LP, RP, LK, RK, the six
 * two-button combinations, STEP up, STEP down or NO USE. The original has eight buttons (L2 R2 L1 R1 triangle circle
 * cross square); the Saturn pad's eight are A, B, C, X, Y, Z, L and R. Saved in Backup RAM (keys_save) and handed to
 * each fight in eight boot-argument bytes. */
#ifndef T3_KEY_CONFIG_H
#define T3_KEY_CONFIG_H
#include <stdint.h>
#include "fight.h"

enum { T3_KEY_BUTTONS = 8, T3_KEY_ACTIONS = 13, T3_KEY_NO_USE = 12, T3_KEY_BYTES = 8 };
/* The action numbers, in the order the list shows them. */
enum {
    T3_KEY_LP, T3_KEY_RP, T3_KEY_LK, T3_KEY_RK, T3_KEY_LP_RP, T3_KEY_LK_RK, T3_KEY_LP_LK, T3_KEY_RP_RK, T3_KEY_LP_RK,
    T3_KEY_LK_RP, T3_KEY_STEP_UP, T3_KEY_STEP_DOWN, T3_KEY_NONE
};
/* The buttons in the order of a layout: A, B, C, X, Y, Z, L, R (the SAT_PAD_* bits are in key_config.c). */

typedef struct {
    uint8_t action[2][T3_KEY_BUTTONS];   /* per player and button: an action number */
} t3_key_config_t;

/* The port's layout: X = LP, Y = RP, A = LK, B = RK, the rest NO USE (the original's face buttons; its shoulders
 * are unused too). */
void t3_key_config_default(t3_key_config_t* k);
/* Two nibbles per byte (the action plus one, so an all-zero argument is no layout), player 1's eight buttons first.
 * Unpack refuses a zero nibble or an action above 12. */
void t3_key_config_pack(const t3_key_config_t* k,uint8_t out[T3_KEY_BYTES]);
int t3_key_config_unpack(const uint8_t in[T3_KEY_BYTES],t3_key_config_t* k);
/* The Saturn pad bit of a layout button. */
uint16_t t3_key_config_mask(unsigned button);

/* The STEP key helper's state for one pad (the original keeps it per pad in the fight record). */
typedef struct { uint8_t timer,side; } t3_key_step_t;
/* The attack buttons (T3_IN_LP..RK) the held `mask` presses through a player's layout. */
uint16_t t3_key_config_attacks(const uint8_t action[T3_KEY_BUTTONS],uint16_t mask);
/* One tick of a player's pad through the layout: the attack buttons and the STEP key's direction taps.
 * `held` and `pressed` are the Saturn pad's bits; `first` says this tick may see a new press (a batch of ticks
 * repeats the held buttons only). Returns T3_IN_LP..RK bits in .held (and .pressed) and T3_IN_LEFT/RIGHT (up and
 * down) for a STEP; with `*suppress` set the caller drops the stick's directions (STEP held without an attack). */
t3_input_t t3_key_config_step(const uint8_t action[T3_KEY_BUTTONS],t3_key_step_t* step,uint16_t held,uint16_t pressed,
                              unsigned first,unsigned* suppress);
#endif
