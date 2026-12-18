/* KEY CONFIGURATION: the pack, the layout's attacks and the STEP key helper (fighter_input.gd). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "key_config.h"
#include "saturn/input.h"

int main(void) {
    t3_key_config_t k,back;
    t3_key_config_default(&k);
    assert(k.action[0][3]==T3_KEY_LP && k.action[0][4]==T3_KEY_RP && k.action[0][0]==T3_KEY_LK && k.action[0][1]==T3_KEY_RK);
    assert(k.action[1][2]==T3_KEY_NONE);
    uint8_t packed[T3_KEY_BYTES];
    t3_key_config_pack(&k,packed);
    assert(t3_key_config_unpack(packed,&back) && !memcmp(&k,&back,sizeof k));
    const uint8_t zero[T3_KEY_BYTES]={0};
    assert(!t3_key_config_unpack(zero,&back));                 /* a cold boot's argument is no layout */
    for(unsigned a=0;a<T3_KEY_ACTIONS;++a) {
        k.action[1][5]=(uint8_t)a;t3_key_config_pack(&k,packed);
        assert(t3_key_config_unpack(packed,&back) && back.action[1][5]==a);
    }
    uint8_t bad[T3_KEY_BYTES];memcpy(bad,packed,sizeof bad);bad[0]=0xE1;   /* action 13 */
    assert(!t3_key_config_unpack(bad,&back));
    /* The layout's attacks. */
    t3_key_config_default(&k);
    assert(t3_key_config_attacks(k.action[0],SAT_PAD_X)==T3_IN_LP);
    assert(t3_key_config_attacks(k.action[0],SAT_PAD_X|SAT_PAD_B)==(T3_IN_LP|T3_IN_RK));
    assert(t3_key_config_attacks(k.action[0],SAT_PAD_C|SAT_PAD_L)==0);
    k.action[0][5]=T3_KEY_LP_RK;
    assert(t3_key_config_attacks(k.action[0],SAT_PAD_Z)==(T3_IN_LP|T3_IN_RK));
    /* STEP: a press taps the direction for its own frame (the timer starts at 0x23 and the tap lasts while it is above
     * 0x21 after the decrement), then the held key drops the stick until released. */
    k.action[0][7]=T3_KEY_STEP_UP;k.action[0][6]=T3_KEY_STEP_DOWN;
    t3_key_step_t step={0,0};
    unsigned suppress;
    t3_input_t in=t3_key_config_step(k.action[0],&step,SAT_PAD_R,SAT_PAD_R,1,&suppress);
    assert((in.held&T3_IN_LEFT) && !(in.held&T3_IN_RIGHT) && suppress);
    in=t3_key_config_step(k.action[0],&step,SAT_PAD_R,0,0,&suppress);
    assert(!(in.held&T3_IN_LEFT) && suppress);                   /* the key still held: the stick is dropped */
    in=t3_key_config_step(k.action[0],&step,SAT_PAD_R|SAT_PAD_X,0,0,&suppress);
    assert((in.held&T3_IN_LP) && !suppress);                     /* an attack held lets the stick through */
    in=t3_key_config_step(k.action[0],&step,0,0,0,&suppress);
    assert(!suppress && !in.held);
    memset(&step,0,sizeof step);
    in=t3_key_config_step(k.action[0],&step,SAT_PAD_L,SAT_PAD_L,1,&suppress);
    assert((in.held&T3_IN_RIGHT) && !(in.held&T3_IN_LEFT));      /* STEP down */
    for(unsigned f=0;f<0x30;++f)t3_key_config_step(k.action[0],&step,0,0,0,&suppress);
    assert(step.timer==0);
    /* A batch's later ticks do not see the press again. */
    memset(&step,0,sizeof step);
    in=t3_key_config_step(k.action[0],&step,0,SAT_PAD_R,0,&suppress);
    assert(!(in.held&(T3_IN_LEFT|T3_IN_RIGHT)) && step.timer==0);
    puts("key_config ok");
    return 0;
}
