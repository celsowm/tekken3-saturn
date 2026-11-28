#include "team_fill.h"
#include <stdio.h>
#include <string.h>
int main(void) {
    unsigned seed,size,unlocked,opponent,opcost,costume;
    while(scanf("%u%u%u%u%u%u",&seed,&size,&unlocked,&opponent,&opcost,&costume)==6) {
        t3_psx_match_config_t c={0};t3_met_counts_t met;
        for(unsigned i=0;i<21;++i){unsigned n;if(scanf("%u",&n)!=1)return 1;met[i]=(uint16_t)n;}
        memset(c.team_member,255,sizeof c.team_member);
        c.team_size[0]=(uint8_t)size;c.team_size[1]=1;
        c.team_member[1][0]=(uint8_t)opponent;c.team_costume[1][0]=(uint8_t)opcost;
        for(unsigned i=0;i<size;++i)c.team_costume[0][i]=(uint8_t)costume;
        uint32_t rng=seed;t3_team_fill_cpu(&c,unlocked,met,0,0,1,0,&rng);
        printf("%u",rng);
        for(unsigned i=0;i<size;++i)printf(" %u",c.team_member[0][i]*4u+c.team_costume[0][i]);
        for(unsigned i=0;i<21;++i)printf(" %u",met[i]);
        putchar('\n');
    }
    return 0;
}
