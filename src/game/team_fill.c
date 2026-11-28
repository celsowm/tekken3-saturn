/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic.
 * Team selection adapted from Tekken3Remake tools/research/screens_sim.py,
 * FUN_800B2724; see NOTICE.md and third_party/Tekken3Remake/LICENSE.md. */
#include "team_fill.h"

static uint32_t next(uint32_t* state) {return *state=*state*5u+1u;}
static unsigned draw(unsigned* list,unsigned* count,uint32_t* state) {
    unsigned index=next(state)%*count;
    unsigned value=list[index];
    list[index]=list[--*count];
    return value;
}

void t3_team_fill_cpu(t3_psx_match_config_t* config,t3_unlocked_mask_t unlocked,
                      t3_met_counts_t met,const t3_usage_stats_t usage,unsigned side,
                      int is_cpu,int fix_bug_60,uint32_t* rng) {
    if(!config || !met || !rng || side>1 || !config->team_size[side] ||
       config->team_size[side]>8 || config->team_size[side^1u]>8)return;
    const unsigned size=config->team_size[side],other=side^1u;
    uint32_t available=unlocked&0x1f7fffu,chosen=0;
    unsigned slots[8],free_count=0;
    for(unsigned i=0;i<size;++i) {
        unsigned id=config->team_member[side][i];
        if(id==255)slots[free_count++]=i;
        else if(id<21)available&=~(1u<<id);
        else return;
    }
    unsigned list[21],count=0;
    for(unsigned id=0;id<21;++id)if(available&(1u<<id))list[count++]=id;
    if(count<free_count)return;
    unsigned extra=0;
    if(free_count && size>=3 && (fix_bug_60?is_cpu:!is_cpu) && usage && count>=2) {
        unsigned best=0,second=1;
        uint32_t score0=(uint32_t)usage[list[0]].plays+usage[list[0]].losses+usage[list[0]].draws;
        uint32_t score1=(uint32_t)usage[list[1]].plays+usage[list[1]].losses+usage[list[1]].draws;
        if(score1<score0){best=1;second=0;uint32_t tmp=score0;score0=score1;score1=tmp;}
        for(unsigned i=2;i<count;++i) {
            unsigned id=list[i];uint32_t score=(uint32_t)usage[id].plays+usage[id].losses+usage[id].draws;
            if(score<score0){second=best;score1=score0;best=i;score0=score;}
            else if(score<score1){second=i;score1=score;}
        }
        unsigned id=list[(next(rng)&1u)?second:best];
        chosen|=1u<<id;available&=~(1u<<id);extra=1;
    }
    unsigned need=free_count-extra;
    if(need) {
        uint16_t sorted[21];unsigned n=0;
        for(unsigned id=0;id<21;++id)if(available&(1u<<id)) {
            uint16_t value=met[id];unsigned j=n++;
            while(j && sorted[j-1]>value){sorted[j]=sorted[j-1];--j;}
            sorted[j]=value;
        }
        if(n<need)return;
        uint16_t threshold=sorted[need-1];count=0;
        for(unsigned id=0;id<21;++id)
            if((available&(1u<<id)) && met[id]<=threshold)list[count++]=id;
        for(unsigned i=0;i<need;++i)chosen|=1u<<draw(list,&count,rng);
    }
    count=0;for(unsigned id=0;id<21;++id)if(chosen&(1u<<id))list[count++]=id;
    for(unsigned i=0;i<free_count;++i) {
        unsigned id=draw(list,&count,rng),slot=slots[i];
        unsigned costume=config->team_costume[side][slot]&1u;
        for(unsigned j=0;j<config->team_size[other];++j)
            if(config->team_member[other][j]==id && config->team_costume[other][j]==costume){costume^=1u;break;}
        config->team_member[side][slot]=(uint8_t)id;
        config->team_costume[side][slot]=(uint8_t)costume;
    }
    for(unsigned i=0;i<size;++i)++met[config->team_member[side][i]];
}
