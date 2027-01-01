#include "run_rules.h"
#include "psx_hud_messages.h"
#include "psx_round_flow.h"
#include <stdio.h>
#include <string.h>

static int g_failed;
#define CHECK(c) do{if(!(c)){printf("failed line %d: %s\n",__LINE__,#c);g_failed=1;}}while(0)

int main(void) {
    /* Survival: the level climbs with the wins; level 0 on every tenth win starts at 50. */
    CHECK(t3_survival_level(0)==2 && t3_survival_level(4)==2);
    CHECK(t3_survival_level(5)==3 && t3_survival_level(9)==3);
    CHECK(t3_survival_level(10)==5 && t3_survival_level(20)==5 && t3_survival_level(49)==5);
    CHECK(t3_survival_level(50)==0 && t3_survival_level(51)==6 && t3_survival_level(60)==0);
    /* A mirror match never puts the same costume on both sides. */
    CHECK(t3_survival_costume((t3_survival_pick_t){4,0},4u,0u)==1u);
    CHECK(t3_survival_costume((t3_survival_pick_t){4,1},4u,1u)==0u);
    CHECK(t3_survival_costume((t3_survival_pick_t){4,0},4u,2u)==0u);
    CHECK(t3_survival_costume((t3_survival_pick_t){4,1},3u,1u)==1u);
    /* A fresh run draws from the original ten, then expands its pool. The last
     * four stay out of the draw even after the least-met window opens up. */
    t3_survival_t run;
    t3_survival_start(&run,37u);
    unsigned met=0,history[4]={0};
    for(unsigned wins=0;wins<255u;++wins) {
        const t3_survival_pick_t pick=t3_survival_pick(&run,wins,37u+wins);
        const unsigned id=pick.character;
        CHECK(pick.costume==(uint8_t)((37u+wins)&1u));
        CHECK(id<21u);
        CHECK((0x157FFFu>>id)&1u);
        CHECK(wins>=7u || id<10u);
        CHECK(wins>=17u || (id!=14u && id!=20u));
        if(wins<16u || (wins>=17u && wins<19u))CHECK(!(met&(1u<<id)));
        met|=1u<<id;
        for(unsigned back=1;back<=4u && back<=wins;++back)
            CHECK(id!=history[(wins-back)%4u]);
        history[wins%4u]=id;
    }
    CHECK(met==0x157FFFu);
    t3_survival_start(&run,37u);
    t3_survival_pick_t pick=t3_survival_pick(&run,0,1u);
    CHECK(pick.character==6u && pick.costume==1u);
    t3_survival_start(&run,37u);
    pick=t3_survival_pick(&run,0,2u);
    CHECK(pick.character==6u && pick.costume==0u);
    /* From 20 wins the window reaches four above the least met. Candidates
     * are ordered by met count (stably by id), not by id. */
    t3_survival_start(&run,0u);
    for(unsigned id=0;id<21u;++id)run.met[id]=1u;
    run.met[0]=0u;run.met[1]=3u;run.met[2]=5u;
    pick=t3_survival_pick(&run,20u,1u);
    CHECK(pick.character==3u && pick.costume==1u);
    /* Encounter and win counters saturate instead of wrapping. */
    t3_survival_start(&run,0u);
    for(unsigned id=0;id<21u;++id)run.met[id]=255u;
    pick=t3_survival_pick(&run,0u,1u);
    CHECK(pick.character==1u && pick.costume==1u && run.met[1]==255u);
    CHECK(t3_run_after_match(T3_RUN_SURVIVAL,1,255u).wins==255u);
    /* Time attack: levels 4..7. */
    CHECK(t3_time_attack_level(0)==4 && t3_time_attack_level(3)==5);
    CHECK(t3_time_attack_level(6)==6 && t3_time_attack_level(9)==7);
    /* Survival ends at the first loss and goes on after a win. */
    t3_run_step_t s=t3_run_after_match(T3_RUN_SURVIVAL,1,6);
    CHECK(s.wins==7 && !s.finished);
    s=t3_run_after_match(T3_RUN_SURVIVAL,0,6);
    CHECK(s.wins==6 && s.finished);
    /* Time attack: a loss repeats the stage, the tenth win ends the run. */
    s=t3_run_after_match(T3_RUN_TIME_ATTACK,0,4);
    CHECK(s.wins==4 && !s.finished);
    s=t3_run_after_match(T3_RUN_TIME_ATTACK,1,8);
    CHECK(s.wins==9 && !s.finished);
    s=t3_run_after_match(T3_RUN_TIME_ATTACK,1,9);
    CHECK(s.wins==10 && s.finished);
    /* Arcade runs never end here. */
    s=t3_run_after_match(T3_RUN_ARCADE,1,3);
    CHECK(s.wins==4 && !s.finished);
    /* The original Survival round title and position. */
    t3_psx_hud_message_t messages[2];
    const t3_psx_hud_messages_t hud={.state=T3_ROUND_INTRO,.frame=1,.played=1,.max_rounds=1,.survival=1};
    CHECK(t3_psx_hud_messages(&hud,messages)==1);
    CHECK(!strcmp(messages[0].text,"SURVIVAL BATTLE") && messages[0].x==19 && messages[0].y==112);
    if(!g_failed)printf("run rules ok\n");
    return g_failed;
}
