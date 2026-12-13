/* GAME OPTION: the defaults, the value counts, the round's timer, and the packing round trip over every value. */
#include <assert.h>
#include <stdio.h>
#include "game_options.h"

int main(void) {
    t3_game_options_t o, p;
    uint8_t bytes[T3_GAME_OPTIONS_BYTES];

    /* The original's defaults: MEDIUM, 2 rounds, 40 seconds, the toggles off, ARRANGE, STEREO. */
    t3_game_options_default(&o);
    assert(o.difficulty==T3_DIFFICULTY_MEDIUM && t3_game_options_rounds(&o)==2);
    assert(t3_game_options_round_frames(&o)==2400 && !t3_game_options_infinite(&o));
    assert(o.character_change==0 && o.guard_damage==0 && o.cursor_hold==0 && o.quick_select==0);
    assert(o.bgm==T3_BGM_ARRANGE && o.speaker==T3_SPEAKER_STEREO);

    /* The value counts the page wraps through. */
    assert(t3_game_options_values(T3_OPT_DIFFICULTY)==3);
    assert(t3_game_options_values(T3_OPT_FIGHT_COUNT)==5);
    assert(t3_game_options_values(T3_OPT_ROUND_TIME)==6);
    assert(t3_game_options_values(T3_OPT_BGM)==3);
    assert(t3_game_options_values(T3_OPT_SPEAKER)==2);
    for(unsigned item=T3_OPT_CHARACTER_CHANGE;item<=T3_OPT_QUICK_SELECT;++item)assert(t3_game_options_values(item)==2);
    assert(t3_game_options_values(T3_OPT_ITEMS)==0);

    /* The round time: 20 to 60 seconds, then infinity (the longest value, stopped). */
    const unsigned seconds[]={1200,1800,2400,3000,3600,4200};
    for(unsigned v=0;v<6;++v) {
        o.round_time=(uint8_t)v;
        assert(t3_game_options_round_frames(&o)==seconds[v]);
        assert(t3_game_options_infinite(&o)==(v==T3_ROUND_TIME_INFINITE));
    }

    /* Every field can be reached through its item, and writes go to the right place. */
    t3_game_options_default(&o);
    for(unsigned item=0;item<T3_OPT_ITEMS;++item) {
        uint8_t* field=t3_game_options_field(&o,item);
        assert(field!=NULL);
        *field=(uint8_t)(t3_game_options_values(item)-1u);
    }
    assert(o.difficulty==2 && o.fight_count==4 && o.round_time==5 && o.character_change==1 &&
           o.guard_damage==1 && o.cursor_hold==1 && o.quick_select==1 && o.bgm==2 && o.speaker==1);
    assert(t3_game_options_field(&o,T3_OPT_ITEMS)==NULL);
    assert(t3_game_options_rounds(&o)==5);

    /* Every combination of values survives the packing. */
    unsigned combinations=0;
    for(unsigned d=0;d<3;++d)for(unsigned f=0;f<5;++f)for(unsigned r=0;r<6;++r)for(unsigned t=0;t<16;++t)
    for(unsigned b=0;b<3;++b)for(unsigned s=0;s<2;++s) {
        o=(t3_game_options_t){(uint8_t)d,(uint8_t)f,(uint8_t)r,(uint8_t)(t&1),(uint8_t)((t>>1)&1),
            (uint8_t)((t>>2)&1),(uint8_t)((t>>3)&1),(uint8_t)b,(uint8_t)s};
        t3_game_options_pack(&o,bytes);
        assert(bytes[1]<0x80u);
        assert(t3_game_options_unpack(bytes,&p)==1);
        assert(p.difficulty==o.difficulty && p.fight_count==o.fight_count && p.round_time==o.round_time &&
               p.character_change==o.character_change && p.guard_damage==o.guard_damage &&
               p.cursor_hold==o.cursor_hold && p.quick_select==o.quick_select && p.bgm==o.bgm &&
               p.speaker==o.speaker);
        ++combinations;
    }
    assert(combinations==3*5*6*16*3*2);

    /* A damaged record is refused and gives the defaults. */
    const uint8_t bad_difficulty[2]={3,0};
    p.difficulty=9;
    assert(t3_game_options_unpack(bad_difficulty,&p)==0);
    t3_game_options_default(&o);
    assert(p.difficulty==o.difficulty && p.bgm==o.bgm && p.speaker==o.speaker);
    const uint8_t bad_fight[2]={(uint8_t)(5u<<2),0};            /* fight count 5 is past the page's values */
    assert(t3_game_options_unpack(bad_fight,&p)==0);
    const uint8_t bad_bgm[2]={0,(uint8_t)(3u<<4)};
    assert(t3_game_options_unpack(bad_bgm,&p)==0);
    const uint8_t spare_bit[2]={0,0x80u};
    assert(t3_game_options_unpack(spare_bit,&p)==0);

    /* The defaults pack to the default bytes, so a fresh record reads back as the defaults. */
    t3_game_options_default(&o);
    t3_game_options_pack(&o,bytes);
    assert(t3_game_options_unpack(bytes,&p)==1 && p.round_time==2 && p.fight_count==1);

    printf("game options: ok\n");
    return 0;
}
