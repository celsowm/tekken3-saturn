#include "unlocks.h"
#include "select_grid.h"
#include <stdio.h>

static int g_failed;
#define CHECK(c) do{if(!(c)){printf("failed line %d: %s\n",__LINE__,#c);g_failed=1;}}while(0)
#define HAS(u,id) (((u).unlocked>>(id))&1u)

int main(void) {
    t3_unlocks_t u;
    t3_unlocks_init(&u);
    /* A new save: the ten original characters, Law's Start costume only, nothing new. */
    CHECK(u.unlocked==0x3FF && u.start_costumes==2u && u.new_char==22u && u.unlock_class==0u);
    /* The first clear of any character opens the first step (Kuma); the second, Julia. */
    t3_unlocks_arcade_clear(&u,0,0);
    CHECK(HAS(u,11) && !HAS(u,10) && u.new_char==11u);
    t3_unlocks_arcade_clear(&u,1,0);
    CHECK(HAS(u,10) && !HAS(u,16));
    /* Clearing the same character again adds nothing. */
    t3_unlocks_arcade_clear(&u,1,0);
    CHECK(!HAS(u,16));
    /* Ten distinct clears reach step 10: Tekken Ball, and every character through True Ogre. */
    for(unsigned c=2;c<10u;++c)t3_unlocks_arcade_clear(&u,c,0);
    CHECK(HAS(u,16) && HAS(u,15) && HAS(u,18) && HAS(u,12) && HAS(u,13) && HAS(u,14) && HAS(u,20));
    CHECK(u.ball_new==1u && u.theater_new==1u);                  /* Theater: all ten originals cleared */
    CHECK(!HAS(u,17) && !HAS(u,19));                             /* Gon and Doctor B. never come from clears */
    CHECK((u.start_costumes&0x100u)==0u);                        /* Tiger is step 11 */
    /* Mokujin (15) counts towards the clear steps, Kuma's Panda and Eddy's Tiger are second clears. */
    t3_unlocks_arcade_clear(&u,15,0);
    CHECK((u.start_costumes&0x100u)==0u);                        /* 11 distinct clears still give n = 10 */
    for(unsigned c=10;c<15u;++c)t3_unlocks_arcade_clear(&u,c,0);
    CHECK((u.start_costumes&0x100u)!=0u);                        /* 16 give step 11: Tiger */
    t3_unlocks_arcade_clear(&u,8,2);
    CHECK((u.cleared2&0x100u)!=0u && (u.cleared&0x100u)!=0u);
    CHECK(!HAS(u,17) && !HAS(u,19));
    /* Gon: beating him as the CPU opponent. */
    t3_unlocks_beat(&u,3);
    CHECK(!HAS(u,17));
    t3_unlocks_beat(&u,17);
    CHECK(HAS(u,17) && u.new_char==17u);
    t3_unlocks_doctor(&u);
    CHECK(HAS(u,19) && u.unlock_class==2u);
    /* Play-count steps: 100 statistics updates open one more schedule step, then every 50. */
    t3_unlocks_init(&u);
    for(unsigned i=0;i<99u;++i)t3_unlocks_played(&u,3);
    CHECK(!HAS(u,11) && u.play_steps==0u);
    t3_unlocks_played(&u,3);
    CHECK(HAS(u,11) && u.play_steps==1u && u.since_unlock==0u);
    for(unsigned i=0;i<49u;++i)t3_unlocks_played(&u,3);
    CHECK(!HAS(u,10));
    t3_unlocks_played(&u,3);
    CHECK(HAS(u,10) && u.play_steps==2u);
    /* Start costumes by use: Jin at 50. */
    t3_unlocks_init(&u);
    for(unsigned i=0;i<49u;++i)t3_unlocks_played(&u,9);
    CHECK((u.start_costumes&0x200u)==0u);
    t3_unlocks_played(&u,9);
    CHECK((u.start_costumes&0x200u)!=0u || (0x50382u&0x200u)==0u);   /* masked by the Start-costume characters */
    /* The whole schedule opens by playing. */
    t3_unlocks_init(&u);
    for(unsigned i=0;i<100u+50u*13u;++i)t3_unlocks_played(&u,0);
    CHECK(u.play_steps==14u && u.unlocked==T3_UNLOCK_ALL && u.unlock_class==2u);
    /* The record survives a round trip, and a damaged or foreign one is refused. */
    uint8_t blob[T3_UNLOCK_BYTES];
    t3_unlocks_t back;
    CHECK(t3_unlocks_pack(&u,blob));
    t3_unlocks_init(&back);
    CHECK(t3_unlocks_unpack(blob,sizeof blob,&back));
    CHECK(back.unlocked==u.unlocked && back.play_steps==u.play_steps && back.usage[0]==u.usage[0] && back.ball_new==u.ball_new);
    blob[10]^=1u;
    t3_unlocks_init(&back);
    CHECK(!t3_unlocks_unpack(blob,sizeof blob,&back) && back.unlocked==0x3FFu);
    CHECK(!t3_unlocks_unpack(blob,sizeof blob-1u,&back));
    /* Select grid over the unlocked set: Gon's hidden cell and locked cells are skipped. */
    const uint32_t start=T3_UNLOCK_START;
    t3_select_cursor_t c=t3_select_find_unlocked(9,start);
    CHECK(t3_select_id(c)==9);
    c=t3_select_move_unlocked(c,1,0,start);                       /* past Jin: Gon is locked, so the ring wraps to Xiaoyu */
    CHECK(t3_select_id(c)==7);
    c=t3_select_move_unlocked(c,-1,0,start);
    CHECK(t3_select_id(c)==9);
    c=t3_select_move_unlocked(c,0,1,start);                       /* the bottom row holds no original: the cursor stays */
    CHECK(c.row==0u && t3_select_id(c)==9);
    const uint32_t kuma=start|(1u<<11);
    c=t3_select_move_unlocked(c,0,1,kuma);                        /* Kuma is the only cell below: the nearest one */
    CHECK(t3_select_id(c)==11);
    c=t3_select_find_unlocked(14,start);                          /* Ogre is locked: the first unlocked cell */
    CHECK(t3_select_cell_unlocked(c,start));
    const uint32_t gon=start|(1u<<17);
    c=t3_select_move_unlocked(t3_select_find_unlocked(9,gon),1,0,gon);
    CHECK(t3_select_id(c)==17);
    if(!g_failed)printf("unlocks ok\n");
    return g_failed;
}
