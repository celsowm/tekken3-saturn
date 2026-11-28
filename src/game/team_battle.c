/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic.
 * Team result progression and health recovery adapted from Tekken3Remake
 * mode_rules.gd FUN_800B16F0 and round_flow.gd FUN_80051AD4. See NOTICE.md. */
#include "team_battle.h"

int t3_team_battle_valid(const t3_team_handoff_t* team,int terminal) {
    if(!team || team->human_mask>3 || team->round>15)return 0;
    for(unsigned s=0;s<2;++s) {
        if(!team->size[s] || team->size[s]>8 || team->index[s]>team->size[s] ||
           (!terminal && team->index[s]>=team->size[s]))return 0;
        for(unsigned i=0;i<team->size[s];++i)if((team->key[s][i]>>2)>=21)return 0;
    }
    return 1;
}

int t3_team_battle_advance(t3_team_handoff_t* team,unsigned outcome,int32_t health,
                           int32_t maximum,const uint8_t recovery[8]) {
    if(!t3_team_battle_valid(team,0) || team->round>=15 || outcome<1 || outcome>3 ||
       maximum<=0 || health<0 || health>maximum || !recovery)return 0;
    t3_team_handoff_t next=*team;
    unsigned bout=next.round++;
    unsigned shift=(bout&3u)*2u;
    next.outcomes[bout>>2]=(uint8_t)((next.outcomes[bout>>2]&~(3u<<shift))|(outcome<<shift));
    if(outcome==3) {
        ++next.index[0];++next.index[1];next.health_side=255;next.health=0;
    } else {
        unsigned winner=outcome-1u;
        ++next.index[winner^1u];next.health_side=(uint8_t)winner;next.health=health;
        if(health) {
            unsigned eighth=(unsigned)(((uint64_t)(uint32_t)health*8u)/(uint32_t)maximum);
            if(eighth>7)eighth=7;
            int64_t restored=(int64_t)health+(int64_t)(maximum>>8)*recovery[eighth];
            next.health=restored>maximum?maximum:(int32_t)restored;
        }
    }
    *team=next;
    return next.index[0]>=next.size[0] || next.index[1]>=next.size[1]?2:1;
}
