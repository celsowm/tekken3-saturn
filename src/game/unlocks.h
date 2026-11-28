#ifndef T3_GAME_UNLOCKS_H
#define T3_GAME_UNLOCKS_H
/* Character unlocks: the arcade-clear schedule and the play-count steps.
 * Rules from Tekken3Remake docs/research/code/modes.md#unlocks and tools/research/screens_sim.py
 * (ArcadeUnlocks 0x800564C8, FUN_800B2350, FUN_800567A0, FUN_8005696C), adapted in C.
 * PolyForm Noncommercial 1.0.0, NOTICE.md. Required Notice: Copyright (c) 2026 n0madic.
 * The Saturn record is its own layout, not the PS1 save block. */
#include <stdint.h>

enum {
    T3_UNLOCK_CHARACTERS=22,
    T3_UNLOCK_START=0x3FF,          /* the ten original characters */
    T3_UNLOCK_ALL=0x1FFFFF,         /* ids 0-20 */
    T3_UNLOCK_GON=17, T3_UNLOCK_DOCTOR=19,
    T3_UNLOCK_BYTES=80
};

typedef struct {
    uint32_t unlocked;              /* 0x800982D0: a bit per character id */
    uint32_t start_costumes;        /* 0x800982D4 */
    uint32_t cleared, cleared2;     /* 0x800982D8 / 0x800982DC: first / second arcade clear */
    uint16_t since_unlock;          /* 0x800982FC: statistics updates since the last unlock */
    uint8_t play_steps, play_seen;  /* 0x800982FA / 0x800982FB */
    uint8_t ball_new, theater_new;  /* 0x80098306 / 0x80098307 */
    uint8_t new_char;               /* 0x800982F2: most recent unlock, 22 for none */
    uint8_t unlock_class;           /* 0x800982FF */
    uint16_t usage[T3_UNLOCK_CHARACTERS];   /* plays + losses + draws per character */
} t3_unlocks_t;

void t3_unlocks_init(t3_unlocks_t* u);
/* A finished arcade run with `character` in `costume`: marks the clear and applies the clear-based steps. */
void t3_unlocks_arcade_clear(t3_unlocks_t* u,unsigned character,unsigned costume);
/* One statistics update for `character` (a finished arcade run, a lost run or a VS bout), then the play-count steps. */
void t3_unlocks_played(t3_unlocks_t* u,unsigned character);
/* The player beat `character` as the CPU opponent in arcade or Tekken Ball: Gon unlocks. */
void t3_unlocks_beat(t3_unlocks_t* u,unsigned character);
/* Doctor B. beaten in Tekken Force. */
void t3_unlocks_doctor(t3_unlocks_t* u);
/* Apply the first n schedule steps (n above 14 means 14). */
void t3_unlocks_apply(t3_unlocks_t* u,unsigned n);

int t3_unlocks_pack(const t3_unlocks_t* u,uint8_t out[T3_UNLOCK_BYTES]);
/* A record of another size, version or checksum is refused and `u` is left unchanged. */
int t3_unlocks_unpack(const uint8_t* in,uint32_t bytes,t3_unlocks_t* u);

#endif
