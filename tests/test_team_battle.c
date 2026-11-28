#include "team_battle.h"
#include "psx_hud_messages.h"
#include "psx_round_flow.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

int main(void) {
    t3_team_handoff_t t={.size={2,2},.human_mask=1,.health_side=255,
        .key={{0,4},{8,12}}};
    const uint8_t recovery[8]={1,2,3,4,5,6,7,8};
    const int32_t max=170*65536;
    assert(sizeof(t)+16<=64 && t3_team_battle_valid(&t,0));
    assert(t3_team_battle_advance(&t,1,max/2,max,recovery)==1);
    assert(t.index[0]==0 && t.index[1]==1 && t.round==1 && t.outcomes[0]==1);
    assert(t.health_side==0 && t.health==max/2+(max>>8)*recovery[4]);
    assert(t3_team_battle_advance(&t,2,max/4,max,recovery)==1);
    assert(t.index[0]==1 && t.index[1]==1 && t.outcomes[0]==9 && t.health_side==1);
    assert(t3_team_battle_advance(&t,3,0,max,recovery)==2);
    assert(t.index[0]==2 && t.index[1]==2 && t.round==3 && t.outcomes[0]==57 && t.health_side==255);
    t3_team_handoff_t before=t;
    assert(!t3_team_battle_advance(&t,1,max,max,recovery));
    assert(!memcmp(&t,&before,sizeof t));

    /* Check both sides at every recovery threshold, including saturation and
     * the last representable bout of an eight-member team. */
    const uint8_t shares[8]={64,51,41,32,23,16,16,16};
    for(unsigned winner=0;winner<2;++winner)for(unsigned eighth=0;eighth<8;++eighth) {
        t3_team_handoff_t v={.size={2,2},.human_mask=1,.health_side=255};
        /* FUN_80051AD4 selects min((health << 3) / max_health, 7).
         * Check the exact threshold and the first value below it, where
         * integer division must select the adjacent recovery bracket. */
        int32_t threshold=(int32_t)(((int64_t)max*eighth)/8);
        int32_t remaining=threshold;
        int32_t expected=remaining ? remaining+(max>>8)*shares[eighth] : 0;
        if(expected>max)expected=max;
        assert(t3_team_battle_advance(&v,winner+1,remaining,max,shares)==1);
        assert(v.health_side==winner && v.health==expected);
        assert(v.index[winner]==0 && v.index[winner^1u]==1);

        if(threshold>0) {
            v=(t3_team_handoff_t){.size={2,2},.human_mask=1,.health_side=255};
            remaining=threshold-1;
            unsigned lower=(unsigned)(((uint64_t)(uint32_t)remaining*8u)/(uint32_t)max);
            expected=remaining+(max>>8)*shares[lower];
            if(expected>max)expected=max;
            assert(t3_team_battle_advance(&v,winner+1,remaining,max,shares)==1);
            assert(v.health_side==winner && v.health==expected);
        }

        if(eighth<8) {
            v=(t3_team_handoff_t){.size={2,2},.human_mask=1,.health_side=255};
            remaining=threshold+1;
            if(remaining<max) {
                unsigned upper=(unsigned)(((uint64_t)(uint32_t)remaining*8u)/(uint32_t)max);
                expected=remaining+(max>>8)*shares[upper];
                if(expected>max)expected=max;
                assert(t3_team_battle_advance(&v,winner+1,remaining,max,shares)==1);
                assert(v.health_side==winner && v.health==expected);
            }
        }
    }
    t3_team_handoff_t last={.size={8,8},.human_mask=3,.index={7,7},.round=14};
    assert(t3_team_battle_advance(&last,1,max,max,shares)==2);
    assert(last.round==15 && last.index[1]==8 && last.health==max);
    assert(((last.outcomes[3]>>4)&3u)==1);
    t3_psx_hud_message_t messages[2];
    t3_psx_hud_messages_t hud={.state=T3_ROUND_INTRO,.frame=1,.played=1,.max_rounds=1,
        .team=1,.human_mask=1,.winner_name="PAUL"};
    assert(t3_psx_hud_messages(&hud,messages)==1 && !strcmp(messages[0].text,"TEAM BATTLE"));
    hud.state=T3_ROUND_WIN_WAIT;hud.winner=0;
    assert(t3_psx_hud_messages(&hud,messages)==1 && !strcmp(messages[0].text,"PAUL WINS!"));
    return 0;
}
