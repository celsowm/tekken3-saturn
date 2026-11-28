#include "run_records.h"
#include <assert.h>
#include <string.h>
int main(void){
    t3_run_records_t r={0},back={.survival_wins=1,.attack_seconds=1};
    uint8_t block[T3_RUN_RECORDS_BYTES];
    /* Survival: only more wins beat the record; none is no record. */
    assert(!t3_run_records_survival(&r,0));
    assert(t3_run_records_survival(&r,3) && r.survival_wins==3);
    assert(!t3_run_records_survival(&r,3) && !t3_run_records_survival(&r,2));
    assert(t3_run_records_survival(&r,9999) && r.survival_wins==255);
    /* Time Attack: only a completed run counts, and only a faster one beats the record. */
    assert(!t3_run_records_attack(&r,90,0) && !t3_run_records_attack(&r,0,1));
    assert(t3_run_records_attack(&r,300,1) && r.attack_seconds==300);
    assert(!t3_run_records_attack(&r,300,1) && !t3_run_records_attack(&r,301,1));
    assert(t3_run_records_attack(&r,299,1) && r.attack_seconds==299);
    assert(t3_run_records_attack(&r,99999,1)==0 && r.attack_seconds==299);
    /* The record survives a round trip and refuses damage, a wrong size and out-of-range times. */
    assert(t3_run_records_pack(&r,block) && t3_run_records_unpack(block,sizeof block,&back));
    assert(back.survival_wins==255 && back.attack_seconds==299);
    for(unsigned i=0;i<sizeof block;++i){
        uint8_t bad[T3_RUN_RECORDS_BYTES];memcpy(bad,block,sizeof bad);bad[i]^=1u;
        assert(!t3_run_records_unpack(bad,sizeof bad,&back));
    }
    assert(!t3_run_records_unpack(block,sizeof block-1,&back));
    t3_run_records_t high={.attack_seconds=T3_RUN_RECORDS_MAX_SECONDS+1u};
    assert(!t3_run_records_pack(&high,block));
    /* The ranking tables: a stable top ten by wins, and each character's own fastest time. */
    t3_run_records_t k={0};
    for(unsigned i=0;i<12;++i)(void)t3_run_records_survival_by(&k,5u+i,i%22u);
    assert(k.survivor_wins[0]==16 && k.survivor_character[0]==11 && k.survivor_wins[9]==7);
    (void)t3_run_records_survival_by(&k,16,3);
    assert(k.survivor_wins[1]==16 && k.survivor_character[1]==3 && k.survivor_wins[9]==8);
    assert(!t3_run_records_survival_by(&k,1,4) && k.survivor_wins[9]==8);
    assert(t3_run_records_attack_by(&k,400,1,5) && k.character_seconds[5]==400);
    assert(!t3_run_records_attack_by(&k,500,1,6) && k.character_seconds[6]==500 && k.attack_seconds==400);
    assert(t3_run_records_attack_by(&k,350,1,5) && k.character_seconds[5]==350);
    assert(t3_run_records_pack(&k,block) && t3_run_records_unpack(block,sizeof block,&back));
    assert(back.survivor_wins[1]==16 && back.survivor_character[1]==3 && back.character_seconds[6]==500);
    for(unsigned i=0;i<sizeof block;++i){
        uint8_t bad[T3_RUN_RECORDS_BYTES];memcpy(bad,block,sizeof bad);bad[i]^=1u;
        assert(!t3_run_records_unpack(bad,sizeof bad,&back));
    }
    /* A version 1 record still loads its survival best. */
    uint8_t v1[T3_RUN_RECORDS_V1_BYTES];t3_run_records_t old={.survival_wins=7,.attack_seconds=90};
    assert(t3_run_records_pack(&old,block));
    memcpy(v1,block,sizeof v1);v1[4]=1;
    { uint32_t h=0x811C9DC5u;for(unsigned i=0;i<12;++i)h=(h^v1[i])*0x01000193u;
      for(unsigned i=0;i<4;++i)v1[12+i]=(uint8_t)(h>>(24u-8u*i)); }
    assert(t3_run_records_unpack(v1,sizeof v1,&back) && back.survival_wins==7 && back.attack_seconds==90);
    /* Version 3: the rows that take a name, and the names round trip; a version 2 record loads without names. */
    t3_run_records_t n={0};int row=0;
    (void)t3_run_records_survival_row(&n,9,2,&row);assert(row==0);
    memcpy(n.survivor_name[0],"ABC",3);
    (void)t3_run_records_survival_row(&n,12,4,&row);assert(row==0 && !n.survivor_name[0][0] && !memcmp(n.survivor_name[1],"ABC",3));
    (void)t3_run_records_survival_row(&n,0,4,&row);assert(row==-1);
    assert(t3_run_records_attack_row(&n,200,1,7,&row) && row==7);
    memcpy(n.character_name[7],"XYZ",3);
    assert(!t3_run_records_attack_row(&n,201,1,7,&row) && row==-1 && !memcmp(n.character_name[7],"XYZ",3));
    assert(t3_run_records_pack(&n,block) && t3_run_records_unpack(block,sizeof block,&back));
    assert(!memcmp(back.survivor_name[1],"ABC",3) && !memcmp(back.character_name[7],"XYZ",3));
    uint8_t v2[T3_RUN_RECORDS_V2_BYTES];memcpy(v2,block,sizeof v2);v2[4]=2;
    { uint32_t h=0x811C9DC5u;for(unsigned i=0;i<12;++i)h=(h^v2[i])*0x01000193u;
      for(unsigned i=0;i<4;++i)v2[12+i]=(uint8_t)(h>>(24u-8u*i)); }
    assert(t3_run_records_unpack(v2,sizeof v2,&back) && back.survivor_wins[1]==9 && !back.survivor_name[1][0]);
    v2[4]=3;assert(!t3_run_records_unpack(v2,sizeof v2,&back));
    return 0;
}
