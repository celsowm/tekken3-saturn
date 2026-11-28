#include "run_records.h"
static uint32_t checksum(const uint8_t* p,unsigned n){uint32_t h=0x811C9DC5u;for(unsigned i=0;i<n;++i)h=(h^p[i])*0x01000193u;return h;}
static void put32(uint8_t* p,uint32_t x){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(x>>(24u-8u*i));}
static uint32_t get32(const uint8_t* p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
int t3_run_records_pack(const t3_run_records_t* in,uint8_t out[T3_RUN_RECORDS_BYTES]){
    if(!in||!out||in->attack_seconds>T3_RUN_RECORDS_MAX_SECONDS)return 0;
    for(unsigned i=0;i<T3_RUN_CHARACTERS;++i)if(in->character_seconds[i]>T3_RUN_RECORDS_MAX_SECONDS)return 0;
    for(unsigned i=0;i<T3_RUN_SURVIVORS;++i)if(in->survivor_character[i]>=T3_RUN_CHARACTERS)return 0;
    out[0]='T';out[1]='3';out[2]='R';out[3]='R';out[4]=3;out[5]=in->survival_wins;
    out[6]=(uint8_t)(in->attack_seconds>>8);out[7]=(uint8_t)in->attack_seconds;
    put32(out+8,0);put32(out+12,checksum(out,12));
    for(unsigned i=0;i<T3_RUN_SURVIVORS;++i){out[16+i]=in->survivor_wins[i];out[26+i]=in->survivor_character[i];}
    for(unsigned i=0;i<T3_RUN_CHARACTERS;++i){out[36+2*i]=(uint8_t)(in->character_seconds[i]>>8);out[37+2*i]=(uint8_t)in->character_seconds[i];}
    put32(out+80,checksum(out+16,64));
    for(unsigned i=0;i<T3_RUN_SURVIVORS;++i)for(unsigned k=0;k<T3_RUN_NAME;++k)out[84+3*i+k]=(uint8_t)in->survivor_name[i][k];
    for(unsigned i=0;i<T3_RUN_CHARACTERS;++i)for(unsigned k=0;k<T3_RUN_NAME;++k)out[114+3*i+k]=(uint8_t)in->character_name[i][k];
    put32(out+180,checksum(out+84,96));return 1;
}
int t3_run_records_unpack(const uint8_t* in,uint32_t bytes,t3_run_records_t* out){
    if(!in||!out||(bytes!=T3_RUN_RECORDS_V1_BYTES&&bytes!=T3_RUN_RECORDS_V2_BYTES&&bytes!=T3_RUN_RECORDS_BYTES)||
       in[0]!='T'||in[1]!='3'||in[2]!='R'||
       in[3]!='R'||get32(in+8)||get32(in+12)!=checksum(in,12))return 0;
    const unsigned seconds=(unsigned)in[6]<<8|in[7];
    if(seconds>T3_RUN_RECORDS_MAX_SECONDS)return 0;
    if(bytes==T3_RUN_RECORDS_V1_BYTES){
        if(in[4]!=1)return 0;
        *out=(t3_run_records_t){.survival_wins=in[5],.attack_seconds=(uint16_t)seconds};
        if(in[5]){out->survivor_wins[0]=in[5];}
        return 1;
    }
    /* v2 has no names; v3 adds them after the same 84 bytes. */
    if(in[4]!=(bytes==T3_RUN_RECORDS_V2_BYTES?2:3)||get32(in+80)!=checksum(in+16,64))return 0;
    if(bytes==T3_RUN_RECORDS_BYTES&&get32(in+180)!=checksum(in+84,96))return 0;
    t3_run_records_t r={.survival_wins=in[5],.attack_seconds=(uint16_t)seconds};
    for(unsigned i=0;i<T3_RUN_SURVIVORS;++i){
        r.survivor_wins[i]=in[16+i];r.survivor_character[i]=in[26+i];
        if(r.survivor_character[i]>=T3_RUN_CHARACTERS)return 0;
    }
    for(unsigned i=0;i<T3_RUN_CHARACTERS;++i){
        r.character_seconds[i]=(uint16_t)((unsigned)in[36+2*i]<<8|in[37+2*i]);
        if(r.character_seconds[i]>T3_RUN_RECORDS_MAX_SECONDS)return 0;
    }
    if(bytes==T3_RUN_RECORDS_BYTES) {
        for(unsigned i=0;i<T3_RUN_SURVIVORS;++i)for(unsigned k=0;k<T3_RUN_NAME;++k)r.survivor_name[i][k]=(char)in[84+3*i+k];
        for(unsigned i=0;i<T3_RUN_CHARACTERS;++i)for(unsigned k=0;k<T3_RUN_NAME;++k)r.character_name[i][k]=(char)in[114+3*i+k];
    }
    *out=r;return 1;
}
int t3_run_records_survival_row(t3_run_records_t* records,unsigned wins,unsigned character,int* row){
    if(row)*row=-1;
    if(wins>T3_RUN_RECORDS_MAX_WINS)wins=T3_RUN_RECORDS_MAX_WINS;
    if(!wins)return 0;
    if(character>=T3_RUN_CHARACTERS)character=0;
    /* Stable: a tie goes below the entries already there. */
    unsigned at=0;while(at<T3_RUN_SURVIVORS&&records->survivor_wins[at]>=wins)++at;
    if(at<T3_RUN_SURVIVORS){
        for(unsigned i=T3_RUN_SURVIVORS-1;i>at;--i){
            records->survivor_wins[i]=records->survivor_wins[i-1];records->survivor_character[i]=records->survivor_character[i-1];
            for(unsigned k=0;k<T3_RUN_NAME;++k)records->survivor_name[i][k]=records->survivor_name[i-1][k];
        }
        records->survivor_wins[at]=(uint8_t)wins;records->survivor_character[at]=(uint8_t)character;
        for(unsigned k=0;k<T3_RUN_NAME;++k)records->survivor_name[at][k]=0;
        if(row)*row=(int)at;
    }
    if(wins<=records->survival_wins)return 0;
    records->survival_wins=(uint8_t)wins;return 1;
}
int t3_run_records_survival_by(t3_run_records_t* records,unsigned wins,unsigned character){
    return t3_run_records_survival_row(records,wins,character,0);
}
int t3_run_records_survival(t3_run_records_t* records,unsigned wins){
    return t3_run_records_survival_by(records,wins,0);
}
int t3_run_records_attack_row(t3_run_records_t* records,unsigned seconds,int completed,unsigned character,int* row){
    if(row)*row=-1;
    if(!completed||!seconds)return 0;
    if(seconds>T3_RUN_RECORDS_MAX_SECONDS)seconds=T3_RUN_RECORDS_MAX_SECONDS;
    if(character<T3_RUN_CHARACTERS&&(!records->character_seconds[character]||seconds<records->character_seconds[character])) {
        records->character_seconds[character]=(uint16_t)seconds;
        for(unsigned k=0;k<T3_RUN_NAME;++k)records->character_name[character][k]=0;
        if(row)*row=(int)character;
    }
    if(records->attack_seconds && seconds>=records->attack_seconds)return 0;
    records->attack_seconds=(uint16_t)seconds;return 1;
}
int t3_run_records_attack_by(t3_run_records_t* records,unsigned seconds,int completed,unsigned character){
    return t3_run_records_attack_row(records,seconds,completed,character,0);
}
int t3_run_records_attack(t3_run_records_t* records,unsigned seconds,int completed){
    return t3_run_records_attack_by(records,seconds,completed,T3_RUN_CHARACTERS);
}
