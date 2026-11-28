#ifndef T3_TEAM_BATTLE_H
#define T3_TEAM_BATTLE_H
#include <stdint.h>

/* Packed member keys, bout outcomes and carried health fit in sat_exec's
 * 64-byte argument together with the 16-byte common boot argument. */
typedef struct {
    uint8_t size[2],human_mask,index[2],round;
    uint8_t key[2][8];
    uint8_t outcomes[4];
    uint8_t health_side,reserved;
    int32_t health;
} t3_team_handoff_t;

/* outcome: 1 P1, 2 P2, 3 draw. Returns 1 for a next bout, 2 for the
 * terminal result, or 0 on invalid state. health is the winner's remaining
 * health; recovery shares are 1/256 of maximum, indexed by eighths. */
int t3_team_battle_advance(t3_team_handoff_t* team,unsigned outcome,
                           int32_t health,int32_t maximum,const uint8_t recovery[8]);
int t3_team_battle_valid(const t3_team_handoff_t* team,int terminal);
#endif
