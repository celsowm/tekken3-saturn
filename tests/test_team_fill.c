#include "team_fill.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

int main(void) {
    t3_psx_match_config_t config={0};
    t3_met_counts_t met={0};
    uint32_t rng=1;
    config.team_size[0]=2;
    config.team_size[1]=3;
    memset(config.team_member,255,sizeof config.team_member);
    config.team_member[0][0]=0;
    config.team_member[0][1]=1;
    t3_team_fill_cpu(&config,0x1fffffu,met,0,1,1,0,&rng);
    /* screens_sim.team_fill, itself checked against original FUN_800B2724. */
    assert(config.team_member[1][0]==12 && config.team_member[1][1]==6 && config.team_member[1][2]==19);
    assert(rng==19531 && met[12]==1 && met[6]==1 && met[19]==1);
    for(unsigned i=0;i<3;++i)assert(config.team_member[1][i]<21);
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j)
        assert(config.team_member[1][i]!=config.team_member[1][j]);
    /* Opponents may share a character; the costume key must differ. */
    memset(&config,0,sizeof config);
    memset(met,0,sizeof met);
    memset(config.team_member,255,sizeof config.team_member);
    config.team_size[0]=config.team_size[1]=1;
    config.team_member[0][0]=0;
    rng=1;
    t3_team_fill_cpu(&config,1u,met,0,1,1,0,&rng);
    assert(config.team_member[1][0]==0 && config.team_costume[1][0]==1 && met[0]==1);
    return 0;
}
