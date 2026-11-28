#ifndef T3_GAME_ARCADE_LADDER_H
#define T3_GAME_ARCADE_LADDER_H
/* The arcade ladder (ArcadeBuildLadder, 0x800B2494) and its continue countdown.
 * Rules from Tekken3Remake docs/research/code/modes.md#arcade-ladder and #match-flow.
 * PolyForm Noncommercial 1.0.0, NOTICE.md. Required Notice: Copyright (c) 2026 n0madic. */
#include <stdint.h>

enum {
    T3_LADDER_FIGHTS=10, T3_LADDER_JIN=9, T3_LADDER_HEIHACHI=13, T3_LADDER_OGRE=14, T3_LADDER_TRUE_OGRE=20,
    /* Every fighter on the select screen: ids 0-20. */
    T3_LADDER_ROSTER=0x1FFFFF,
    /* CONTINUE? 9 .. 1: 808 fields, each digit 90 of them, a face button takes one off. */
    T3_CONTINUE_FIELDS=808, T3_CONTINUE_DIGIT=90, T3_GAME_OVER_FIELDS=121
};

/* The ten opponents of a run for the player's character `player`, drawn with the
 * x*5+1 generator from `seed` out of `roster` (a bit per selectable character id):
 * fights 1-4 from the ten original characters, 5-8 from everyone else but the
 * bosses, 9 Heihachi (Jin for a Heihachi player), 10 Ogre. */
void t3_arcade_ladder(uint32_t seed,unsigned player,uint32_t roster,uint8_t out[T3_LADDER_FIGHTS]);

/* Costumes (modes.md, character select and #arcade-ladder). A pick is plain (costume 0), second (costume 1) or the
 * Start costume (2, when the character's bit is set in the Start-costume mask, else 0). */
enum { T3_PICK_PLAIN=0, T3_PICK_SECOND=1, T3_PICK_START=2,
       T3_ENDING_TIGER=21, T3_ENDING_PANDA=22 };
static inline uint8_t t3_arcade_pick_costume(unsigned pick,unsigned character,uint32_t start_mask) {
    if(pick==T3_PICK_SECOND)return 1u;
    return (uint8_t)(pick==T3_PICK_START && character<32u && (start_mask>>character&1u)?2u:0u);
}
/* Ladder opponents wear costume 1 when the player's costume is not 0; Ogre and True Ogre always 0. */
static inline uint8_t t3_arcade_opponent_costume(unsigned player_costume,unsigned opponent) {
    return (uint8_t)((player_costume&3u) && opponent!=T3_LADDER_OGRE && opponent!=T3_LADDER_TRUE_OGRE);
}
/* The ending movie of a cleared run (ending.ovl's lookup by character * 4 + costume): Tiger (Eddy, costume 2) and
 * Panda (Kuma, costume 1) have their own; Doctor B. plays Yoshimitsu's and True Ogre Ogre's. */
static inline unsigned t3_arcade_ending(unsigned character,unsigned costume) {
    if(character==8u && costume==2u)return T3_ENDING_TIGER;
    if(character==11u && costume==1u)return T3_ENDING_PANDA;
    if(character==19u)return 4u;
    if(character==T3_LADDER_TRUE_OGRE)return T3_LADDER_OGRE;
    return character;
}

/* The CPU level of ladder fight `fight` (0-9). */
static inline uint8_t t3_arcade_level(unsigned fight) {return (uint8_t)(fight<T3_LADDER_FIGHTS?fight:T3_LADDER_FIGHTS-1u);}

/* The digit CONTINUE? shows with `left` fields to go (9 for the first 88 fields). */
static inline unsigned t3_continue_digit(unsigned left) {return (left+T3_CONTINUE_DIGIT)/T3_CONTINUE_DIGIT;}

#endif
