#include "run_rules.h"

/* Survival opponents, FUN_800B2B98, adapted from Tekken3Remake modes.md
 * and screens_sim.survival_pick. PolyForm Noncommercial 1.0.0, NOTICE.md.
 * Required Notice: Copyright (c) 2026 n0madic. */
void t3_survival_start(t3_survival_t* run,uint32_t seed) {
    *run=(t3_survival_t){.seed=seed,.recent={21,21,21,21}};
}

t3_survival_pick_t t3_survival_pick(t3_survival_t* run,unsigned wins,unsigned frame_counter) {
    const uint8_t costume=(uint8_t)(frame_counter&1u);
    uint32_t pool=(wins<7u?0x3FFu:wins<17u?0xFBFFFu:0x1FFFFFu)&0x157FFFu;
    for(unsigned i=0;i<4u;++i)pool&=~(1u<<run->recent[i]);

    /* Original stable insertion sort of (character, met count) pairs. */
    uint8_t choices[21];
    unsigned count=0;
    for(unsigned id=0;id<21u;++id) {
        if(!(pool>>id&1u))continue;
        unsigned at=count++;
        while(at && run->met[choices[at-1u]]>run->met[id]) {
            choices[at]=choices[at-1u];
            --at;
        }
        choices[at]=(uint8_t)id;
    }
    if(!count)return (t3_survival_pick_t){0,costume};
    const unsigned limit=run->met[choices[0]]+(wins>=20u?4u:0u);
    unsigned window=0;
    while(window<count && run->met[choices[window]]<=limit)++window;
    if(!window)return (t3_survival_pick_t){0,costume};

    run->seed=run->seed*5u+1u;
    const uint8_t pick=choices[run->seed%window];
    run->recent[wins%4u]=pick;
    if(run->met[pick]<255u)++run->met[pick];
    return (t3_survival_pick_t){pick,costume};
}

uint8_t t3_survival_level(unsigned wins) {
    if(wins && wins%10u==0)return 0u;
    return wins<5u?2u:wins<10u?3u:wins<20u?5u:6u;
}

uint8_t t3_time_attack_level(unsigned wins) {
    return (uint8_t)(4u+(wins>=9u?3u:wins/3u));
}

t3_run_step_t t3_run_after_match(unsigned mode,int won,unsigned wins) {
    t3_run_step_t step={(uint8_t)(wins+(won && wins<255u?1u:0u)),0};
    if(mode==T3_RUN_SURVIVAL)step.finished=!won;
    else if(mode==T3_RUN_TIME_ATTACK)step.finished=step.wins>=T3_TIME_ATTACK_FIGHTS;
    return step;
}
