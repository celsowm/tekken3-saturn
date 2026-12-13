/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * See game_options.h and Tekken3Remake docs/research/code/modes.md ("Options"). */
#include "game_options.h"

void t3_game_options_default(t3_game_options_t* o) {
    o->difficulty=T3_DIFFICULTY_MEDIUM;
    o->fight_count=1;
    o->round_time=2;
    o->character_change=0;
    o->guard_damage=0;
    o->cursor_hold=0;
    o->quick_select=0;
    o->bgm=T3_BGM_ARRANGE;
    o->speaker=T3_SPEAKER_STEREO;
}

unsigned t3_game_options_values(unsigned item) {
    switch(item) {
    case T3_OPT_DIFFICULTY:return 3;
    case T3_OPT_FIGHT_COUNT:return T3_FIGHT_COUNT_VALUES;
    case T3_OPT_ROUND_TIME:return T3_ROUND_TIME_VALUES;
    case T3_OPT_BGM:return T3_BGM_VALUES;
    case T3_OPT_SPEAKER:return T3_SPEAKER_VALUES;
    case T3_OPT_CHARACTER_CHANGE:
    case T3_OPT_GUARD_DAMAGE:
    case T3_OPT_CURSOR_HOLD:
    case T3_OPT_QUICK_SELECT:return 2;
    default:return 0;
    }
}

uint8_t* t3_game_options_field(t3_game_options_t* o,unsigned item) {
    switch(item) {
    case T3_OPT_DIFFICULTY:return &o->difficulty;
    case T3_OPT_FIGHT_COUNT:return &o->fight_count;
    case T3_OPT_ROUND_TIME:return &o->round_time;
    case T3_OPT_CHARACTER_CHANGE:return &o->character_change;
    case T3_OPT_GUARD_DAMAGE:return &o->guard_damage;
    case T3_OPT_CURSOR_HOLD:return &o->cursor_hold;
    case T3_OPT_QUICK_SELECT:return &o->quick_select;
    case T3_OPT_BGM:return &o->bgm;
    case T3_OPT_SPEAKER:return &o->speaker;
    default:return 0;
    }
}

unsigned t3_game_options_rounds(const t3_game_options_t* o) {
    return (unsigned)o->fight_count+1u;
}

unsigned t3_game_options_round_frames(const t3_game_options_t* o) {
    return ((unsigned)o->round_time+2u)*600u;
}

int t3_game_options_infinite(const t3_game_options_t* o) {
    return o->round_time==T3_ROUND_TIME_INFINITE;
}

void t3_game_options_pack(const t3_game_options_t* o,uint8_t out[T3_GAME_OPTIONS_BYTES]) {
    out[0]=(uint8_t)((o->difficulty&3u)|((o->fight_count&7u)<<2)|((o->round_time&7u)<<5));
    out[1]=(uint8_t)((o->character_change&1u)|((o->guard_damage&1u)<<1)|((o->cursor_hold&1u)<<2)|
        ((o->quick_select&1u)<<3)|((o->bgm&3u)<<4)|((o->speaker&1u)<<6));
}

int t3_game_options_unpack(const uint8_t in[T3_GAME_OPTIONS_BYTES],t3_game_options_t* o) {
    t3_game_options_t n;
    n.difficulty=in[0]&3u;
    n.fight_count=(in[0]>>2)&7u;
    n.round_time=(in[0]>>5)&7u;
    n.character_change=in[1]&1u;
    n.guard_damage=(in[1]>>1)&1u;
    n.cursor_hold=(in[1]>>2)&1u;
    n.quick_select=(in[1]>>3)&1u;
    n.bgm=(in[1]>>4)&3u;
    n.speaker=(in[1]>>6)&1u;
    /* Bit 7 of the second byte is unused and must stay clear, as the packing leaves it. */
    if(n.difficulty>T3_DIFFICULTY_HARD || n.fight_count>=T3_FIGHT_COUNT_VALUES ||
       n.round_time>=T3_ROUND_TIME_VALUES || n.bgm>=T3_BGM_VALUES || (in[1]&0x80u)) {
        t3_game_options_default(o);
        return 0;
    }
    *o=n;
    return 1;
}
