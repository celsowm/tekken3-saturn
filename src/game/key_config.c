/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * Adapted from the pinned Tekken3Remake key configuration (FUN_8002A014's button map, FUN_800DE7B4) and
 * fighter_input.gd's STEP key helper (CpuOrPadInput, 0x8002C4CC). Changes: Saturn pad bits; NOTICE.md. */
#include "key_config.h"
#include "saturn/input.h"

static const uint16_t g_mask[T3_KEY_BUTTONS]={SAT_PAD_A,SAT_PAD_B,SAT_PAD_C,SAT_PAD_X,SAT_PAD_Y,SAT_PAD_Z,SAT_PAD_L,SAT_PAD_R};
/* The attack buttons each action presses (the pad words at 0x800B9AF0); STEP and NO USE press none. */
static const uint16_t g_bits[T3_KEY_ACTIONS]={
    T3_IN_LP,T3_IN_RP,T3_IN_LK,T3_IN_RK,T3_IN_LP|T3_IN_RP,T3_IN_LK|T3_IN_RK,T3_IN_LP|T3_IN_LK,T3_IN_RP|T3_IN_RK,
    T3_IN_LP|T3_IN_RK,T3_IN_LK|T3_IN_RP,0,0,0};

uint16_t t3_key_config_mask(unsigned button){return button<T3_KEY_BUTTONS?g_mask[button]:0u;}

void t3_key_config_default(t3_key_config_t* k) {
    for(unsigned p=0;p<2u;++p)for(unsigned b=0;b<T3_KEY_BUTTONS;++b)k->action[p][b]=T3_KEY_NONE;
    for(unsigned p=0;p<2u;++p){
        k->action[p][3]=T3_KEY_LP;k->action[p][4]=T3_KEY_RP;k->action[p][0]=T3_KEY_LK;k->action[p][1]=T3_KEY_RK;
    }
}
void t3_key_config_pack(const t3_key_config_t* k,uint8_t out[T3_KEY_BYTES]) {
    for(unsigned i=0;i<T3_KEY_BYTES;++i)
        out[i]=(uint8_t)((k->action[i>>2][(i&3u)*2u]+1u)|(k->action[i>>2][(i&3u)*2u+1u]+1u)<<4);
}
int t3_key_config_unpack(const uint8_t in[T3_KEY_BYTES],t3_key_config_t* k) {
    t3_key_config_t t;
    for(unsigned i=0;i<T3_KEY_BYTES;++i){
        t.action[i>>2][(i&3u)*2u]=(uint8_t)((in[i]&15u)-1u);t.action[i>>2][(i&3u)*2u+1u]=(uint8_t)((in[i]>>4)-1u);
    }
    for(unsigned p=0;p<2u;++p)for(unsigned b=0;b<T3_KEY_BUTTONS;++b)if(t.action[p][b]>=T3_KEY_ACTIONS)return 0;
    *k=t;return 1;
}

uint16_t t3_key_config_attacks(const uint8_t action[T3_KEY_BUTTONS],uint16_t mask) {
    uint16_t bits=0;
    for(unsigned b=0;b<T3_KEY_BUTTONS;++b)if(mask&g_mask[b])bits|=g_bits[action[b]];
    return bits;
}

__attribute__((optimize("Os")))
t3_input_t t3_key_config_step(const uint8_t action[T3_KEY_BUTTONS],t3_key_step_t* step,uint16_t held,uint16_t pressed,
                              unsigned first,unsigned* suppress) {
    t3_input_t out={0,0};
    unsigned holding=0,press_side=0,pressed_step=0;
    *suppress=0;
    for(unsigned b=0;b<T3_KEY_BUTTONS;++b) {
        const unsigned a=action[b];
        if(held&g_mask[b])out.held|=g_bits[a];
        if(pressed&g_mask[b]) {
            out.pressed|=g_bits[a];
            if(a==T3_KEY_STEP_UP || a==T3_KEY_STEP_DOWN){pressed_step=1;press_side=a==T3_KEY_STEP_DOWN;}
        }
    }
    /* STEP: a new press starts 0x23 frames; the first two tap the direction, and while the key is held without an
     * attack the stick's own directions are dropped. */
    if(first && pressed_step){step->side=(uint8_t)press_side;step->timer=0x23;}
    if(step->timer) {
        const unsigned want=step->side?T3_KEY_STEP_DOWN:T3_KEY_STEP_UP;
        --step->timer;
        if(step->timer>0x21u)out.held|=step->side?T3_IN_RIGHT:T3_IN_LEFT;
        for(unsigned b=0;b<T3_KEY_BUTTONS;++b)if(action[b]==want && (held&g_mask[b]))holding=1;
        if(holding && !(out.held&(T3_IN_LP|T3_IN_RP|T3_IN_LK|T3_IN_RK)))*suppress=1;
    }
    return out;
}
