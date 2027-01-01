#ifndef T3_GAME_RUN_RULES_H
#define T3_GAME_RUN_RULES_H
/* Survival and time attack runs. Rules from Tekken3Remake docs/research/code/modes.md
 * (survival CPU level `0x800B104C`; time attack: the arcade ladder, ten fights).
 * PolyForm Noncommercial 1.0.0, NOTICE.md. Required Notice: Copyright (c) 2026 n0madic. */
#include <stdint.h>

enum { T3_RUN_ARCADE=0, T3_RUN_SURVIVAL=1, T3_RUN_TIME_ATTACK=2, T3_TIME_ATTACK_FIGHTS=10 };

typedef struct {
    uint8_t wins;
    uint8_t finished;       /* the run is over: show the result, otherwise pick the next opponent */
} t3_run_step_t;

/* FUN_800B2B98 (modes.md). The run hands this history between menu and fight.
 * Counts and wins are bytes to fit the sat_exec argument, so they saturate at 255.
 * frame_parity keeps the original global frame counter's parity across the
 * menu and fight programs, which are separate sat_exec images. */
typedef struct {
    uint32_t seed;
    uint8_t met[21];
    uint8_t recent[4];
    uint8_t frame_parity;
} t3_survival_t;

typedef struct {
    uint8_t character,costume;
} t3_survival_pick_t;

void t3_survival_start(t3_survival_t* run,uint32_t seed);
t3_survival_pick_t t3_survival_pick(t3_survival_t* run,unsigned wins,unsigned frame_counter);

/* FUN_8004F3CC: in a mirror match the CPU, which chose later, changes costume. */
static inline uint8_t t3_survival_costume(t3_survival_pick_t pick,unsigned player,unsigned player_costume) {
    if(pick.character!=player || pick.costume!=player_costume)return pick.costume;
    return (uint8_t)(pick.costume^1u);
}

/* Survival's CPU level from the wins: the middle of each range, and from 50 wins level 0 on every tenth. */
uint8_t t3_survival_level(unsigned wins);
/* Time attack: the arcade ladder's levels 4-7, rising every three wins. */
uint8_t t3_time_attack_level(unsigned wins);
/* What follows a finished match of a run (`won`: player 1 won). */
t3_run_step_t t3_run_after_match(unsigned mode,int won,unsigned wins);

#endif
