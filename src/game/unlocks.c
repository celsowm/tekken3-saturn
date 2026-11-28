/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * https://polyformproject.org/licenses/noncommercial/1.0.0/
 * C adaptation of ArcadeUnlocks, FUN_800B2350, FUN_800567A0 and FUN_8005696C from pinned Tekken3Remake
 * docs/research/code/modes.md and tools/research/screens_sim.py. The schedule table (Rev.1 0x800985F4) is
 * rebuilt from the documented step list. */
#include "unlocks.h"

enum { KIND_CHAR=1, KIND_COSTUME=2, KIND_THEATER=3, KIND_BALL=4, KIND_ALL=5, STEPS=14, START_MASK=0x50382 };

static const uint8_t g_schedule[STEPS][2]={
    {KIND_CHAR,11},{KIND_CHAR,10},{KIND_CHAR,16},{KIND_CHAR,15},{KIND_CHAR,18},{KIND_CHAR,12},{KIND_CHAR,13},
    {KIND_CHAR,14},{KIND_CHAR,20},{KIND_BALL,0},{KIND_COSTUME,8},{KIND_CHAR,17},{KIND_CHAR,19},{KIND_ALL,0},
};

static unsigned popcount(uint32_t v) {unsigned n=0;for(;v;v&=v-1u)++n;return n;}

static void unlock_char(t3_unlocks_t* u,unsigned c) {
    const uint32_t bit=1u<<(c&31u);
    if(!(u->unlocked&bit)) {u->new_char=(uint8_t)c;u->since_unlock=0;}
    u->unlocked|=bit;
}

static void unlock_class(t3_unlocks_t* u) {
    u->unlock_class=(u->unlocked&0x80000u)?2u:(popcount(u->unlocked)>=15u?1u:0u);
}

static void start_costume(t3_unlocks_t* u,unsigned bit) {
    const uint32_t mask=1u<<bit;
    if(!(u->start_costumes&mask))u->since_unlock=0;
    u->start_costumes=(u->start_costumes|mask)&START_MASK;
}

static void flag(t3_unlocks_t* u,uint8_t* f) {if(!*f){*f=1;u->since_unlock=0;}}

void t3_unlocks_init(t3_unlocks_t* u) {
    *u=(t3_unlocks_t){0};
    u->unlocked=T3_UNLOCK_START;u->start_costumes=2u;u->new_char=22u;
    unlock_class(u);
}

void t3_unlocks_apply(t3_unlocks_t* u,unsigned n) {
    if(n>STEPS)n=STEPS;
    for(unsigned step=0;step<n;++step) {
        const unsigned kind=g_schedule[step][0],value=g_schedule[step][1];
        if(kind==KIND_CHAR)unlock_char(u,value);
        else if(kind==KIND_COSTUME)start_costume(u,value);
        else if(kind==KIND_THEATER) {if((u->cleared&0x3FFu)==0x3FFu)flag(u,&u->theater_new);}
        else if(kind==KIND_BALL)flag(u,&u->ball_new);
        else if(kind==KIND_ALL) {
            for(unsigned c=0;c<T3_UNLOCK_CHARACTERS;++c) {
                if(T3_UNLOCK_ALL>>c&1u)unlock_char(u,c);
                if(START_MASK>>c&1u)start_costume(u,c);
            }
            flag(u,&u->ball_new);flag(u,&u->theater_new);
            unlock_class(u);
        }
    }
    if((u->cleared&0x3FFu)==0x3FFu)flag(u,&u->theater_new);   /* all ten clears open Theater */
    unlock_class(u);
}

void t3_unlocks_arcade_clear(t3_unlocks_t* u,unsigned c,unsigned costume) {
    uint32_t d8=u->cleared,dc=u->cleared2;
    u->new_char=22u;
    if(c==11) {if(costume==1)dc|=0x800u;else d8|=0x800u;}            /* Kuma: Panda is the second */
    else if(c==8) {if(costume<2)d8|=0x100u;else dc|=0x100u;}         /* Eddy: Tiger is the second */
    else if(c==16) {if(!(d8&0x10000u))d8|=0x10000u;else dc|=0x10000u;}
    else d8|=1u<<(c&31u);
    u->cleared=d8&T3_UNLOCK_ALL;u->cleared2=dc&T3_UNLOCK_ALL;
    const unsigned k=popcount((d8|dc)&T3_UNLOCK_ALL);
    unsigned n=0;
    for(unsigned i=0;i<k;++i)if((1u<<i)&0x83FFu)++n;
    t3_unlocks_apply(u,n);
}

void t3_unlocks_played(t3_unlocks_t* u,unsigned c) {
    if(c<T3_UNLOCK_CHARACTERS && u->usage[c]<65535u)++u->usage[c];
    static const struct {uint8_t character,need,bit;} start[4]={{9,50,9},{7,50,7},{18,25,18},{16,10,16}};
    for(unsigned i=0;i<4;++i)if(u->usage[start[i].character]>=start[i].need)start_costume(u,start[i].bit);
    unlock_class(u);
    if(u->since_unlock<65535u)++u->since_unlock;
    const unsigned need=u->play_seen?50u:100u;
    if(u->since_unlock>=need) {
        u->play_seen=1;
        const unsigned steps=u->play_steps<STEPS?(unsigned)u->play_steps+1u:STEPS;
        u->since_unlock=0;u->play_steps=(uint8_t)steps;
        t3_unlocks_apply(u,steps);
    }
}

void t3_unlocks_beat(t3_unlocks_t* u,unsigned c) {
    if(c==T3_UNLOCK_GON && !(u->unlocked&(1u<<T3_UNLOCK_GON))) {
        u->unlocked|=1u<<T3_UNLOCK_GON;u->new_char=T3_UNLOCK_GON;u->since_unlock=0;
    }
}

void t3_unlocks_doctor(t3_unlocks_t* u) {unlock_char(u,T3_UNLOCK_DOCTOR);unlock_class(u);}

static void put32(uint8_t* p,uint32_t v) {p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
static uint32_t get32(const uint8_t* p) {return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}

/* "U1", the fields, then a negated byte sum so a torn write is refused. */
int t3_unlocks_pack(const t3_unlocks_t* u,uint8_t out[T3_UNLOCK_BYTES]) {
    if(!u||!out)return 0;
    for(unsigned i=0;i<T3_UNLOCK_BYTES;++i)out[i]=0;
    out[0]='U';out[1]='1';
    put32(out+2,u->unlocked);put32(out+6,u->start_costumes);put32(out+10,u->cleared);put32(out+14,u->cleared2);
    out[18]=(uint8_t)(u->since_unlock>>8);out[19]=(uint8_t)u->since_unlock;
    out[20]=u->play_steps;out[21]=u->play_seen;out[22]=u->ball_new;out[23]=u->theater_new;out[24]=u->new_char;
    for(unsigned i=0;i<T3_UNLOCK_CHARACTERS;++i) {out[26+2*i]=(uint8_t)(u->usage[i]>>8);out[27+2*i]=(uint8_t)u->usage[i];}
    uint8_t sum=0;
    for(unsigned i=0;i<T3_UNLOCK_BYTES-1u;++i)sum=(uint8_t)(sum+out[i]);
    out[T3_UNLOCK_BYTES-1]=(uint8_t)(0u-sum);
    return 1;
}

int t3_unlocks_unpack(const uint8_t* in,uint32_t bytes,t3_unlocks_t* u) {
    if(!in||!u||bytes!=T3_UNLOCK_BYTES||in[0]!='U'||in[1]!='1')return 0;
    uint8_t sum=0;
    for(unsigned i=0;i<T3_UNLOCK_BYTES;++i)sum=(uint8_t)(sum+in[i]);
    if(sum)return 0;
    t3_unlocks_t v={0};
    v.unlocked=get32(in+2)|T3_UNLOCK_START;v.start_costumes=get32(in+6);v.cleared=get32(in+10);v.cleared2=get32(in+14);
    v.since_unlock=(uint16_t)((in[18]<<8)|in[19]);
    v.play_steps=in[20];v.play_seen=in[21];v.ball_new=in[22];v.theater_new=in[23];v.new_char=in[24];
    if(v.play_steps>STEPS||v.new_char>22u)return 0;
    for(unsigned i=0;i<T3_UNLOCK_CHARACTERS;++i)v.usage[i]=(uint16_t)((in[26+2*i]<<8)|in[27+2*i]);
    unlock_class(&v);
    *u=v;
    return 1;
}
