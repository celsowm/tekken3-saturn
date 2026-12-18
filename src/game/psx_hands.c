/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * Adapted from pinned Tekken3Remake fighter_hands.gd and move_events.gd's
 * documented HandFaceCommand (0x800346F8) and FighterHandPoses (0x80034BC4)
 * hand channels (docs/research/formats/3dmk-models.md, vertex variants).
 * Changes: compact C state; the face shapes and True Ogre's level are kept
 * elsewhere. NOTICE.md. */
#include "psx_hands.h"

enum { FIST=0x200, HAND_FIRST=14u, HAND_LAST=61u, HAND_RESET=20u, HAND_COSTUME=21u };

static int16_t s16(int32_t v){return (int16_t)(uint16_t)(uint32_t)v;}
static int div_trunc(int a,int b){return a/b;}

void t3_psx_hands_command(t3_psx_hands_t* h,unsigned which,unsigned shape,int speed) {
    if(shape>=8u)return;
    for(unsigned c=0;c<2u;++c) {
        if(!(which&(c+1u)))continue;
        const int value=shape==0u?0:shape==1u?FIST:(int)shape+FIST-1;
        if(h->current[c]<=FIST && value<=FIST) {
            if(speed)h->rate[c]=s16(speed<0?div_trunc(FIST,1-speed):div_trunc(FIST,speed+1));
        } else {
            h->current[c]=(int16_t)value;
            h->rate[c]=0;
        }
        h->target[c]=(int16_t)value;
    }
}

int t3_psx_hands_event(t3_psx_hands_t* h,uint16_t event,unsigned costume_shape) {
    const unsigned hi=(unsigned)event>>8u,lo=event&0xFFu;
    if(hi<HAND_FIRST || hi>HAND_LAST)return 0;
    const unsigned cmd=hi-HAND_FIRST;
    unsigned which=cmd>>4u;
    if(!which)which=3u;
    unsigned shape=cmd&7u;
    int speed=(int8_t)lo;
    if(hi==HAND_RESET){shape=0u;speed=(int)lo;}
    else if(hi==HAND_COSTUME){shape=costume_shape;speed=(int)lo;}
    t3_psx_hands_command(h,which,shape,speed);
    return 1;
}

static uint8_t variant_of(int value) {
    if(value>FIST)return (uint8_t)(value-(FIST-3));
    const int v=value>>7;
    return (uint8_t)(v?v-1:0);
}

void t3_psx_hands_step(t3_psx_hands_t* h) {
    for(unsigned c=0;c<2u;++c) {
        if(h->current[c]<h->target[c]) {
            h->current[c]=s16(h->current[c]+h->rate[c]);
            if(!(h->current[c]<h->target[c])){h->rate[c]=0;h->current[c]=h->target[c];}
        } else if(h->target[c]<h->current[c]) {
            h->current[c]=s16(h->current[c]-h->rate[c]);
            if(!(h->target[c]<h->current[c])){h->rate[c]=0;h->current[c]=h->target[c];}
        }
        h->variant[c]=variant_of(h->current[c]);
    }
}

/* The frame lists at 0x80095CAC and 0x80095CC0 (the same bytes in both releases); 255 ends one. */
static const uint8_t WING_OPEN[20]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,255,255,0};
static const uint8_t WING_BEAT[36]={16,17,18,18,19,20,20,21,22,22,23,24,24,25,26,26,27,28,28,29,30,30,31,32,32,33,34,34,35,36,36,37,38,38,39,255};

void t3_psx_wings_step(t3_psx_hands_t* h,int air_free) {
    if(!h->wing_phase) {
        if(!air_free){if(h->wing_frame)--h->wing_frame;}
        else {
            h->wing_frame=(uint8_t)(h->wing_frame+2u);
            if(h->wing_frame>=sizeof WING_OPEN || WING_OPEN[h->wing_frame]==255){h->wing_phase=1;h->wing_frame=0;h->wing_first=1;}
        }
    } else {
        unsigned steps=1u;
        if(h->wing_first){steps=2u;h->wing_first=0;}
        h->wing_frame=(uint8_t)(h->wing_frame+steps);
        if(h->wing_frame>=sizeof WING_BEAT || WING_BEAT[h->wing_frame]==255) {
            if(!air_free){h->wing_frame=0x10;h->wing_phase=0;}
            else h->wing_frame=0;
        }
    }
    /* Channel 0 of True Ogre (row 22): current approaches target; variant (current >> 7) - 1. */
    if(h->current[0]<h->target[0]) {
        h->current[0]=s16(h->current[0]+h->rate[0]);
        if(!(h->current[0]<h->target[0])){h->rate[0]=0;h->current[0]=h->target[0];}
    } else if(h->target[0]<h->current[0]) {
        h->current[0]=s16(h->current[0]-h->rate[0]);
        if(!(h->target[0]<h->current[0])){h->rate[0]=0;h->current[0]=h->target[0];}
    }
    {const int v=h->current[0]>>7;h->variant[0]=(uint8_t)(v?v-1:0);}
    h->wing_variant=h->wing_phase?WING_BEAT[h->wing_frame]:WING_OPEN[h->wing_frame];
}
