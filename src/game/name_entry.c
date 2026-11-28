/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 *
 * Rules adapted from the pinned Tekken3Remake research (docs/research/code/modes.md "Ranking screen" and
 * tools/research/screens_sim.py name_init/name_entry); see NOTICE.md. The alphabet and the rejected names were read
 * from the USA disc's ranking overlay. */
#include "name_entry.h"

const char t3_name_entry_alphabet[T3_NAME_ENTRY_SYMBOLS+1u]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789<=. ";
static const char rejected[5][4]={"   ","AAA","SEX","SOB","AUM"};

void t3_name_entry_init(t3_name_entry_t* e,const char* character_name) {
    *e=(t3_name_entry_t){.name={' ',' ',' ',0}};
    for(unsigned i=0;i<3u;++i) {
        const char c=character_name?character_name[i]:0;
        e->fallback[i]=c?c:' ';
        if(!c)character_name=0;
    }
}

void t3_name_entry_default(t3_name_entry_t* e) {
    for(unsigned i=0;i<3u;++i)e->name[i]=e->fallback[i];
    e->name[3]=0;e->pos=3;
}

/* The rest becomes spaces; a rejected name is replaced by the character's. */
static void finish(t3_name_entry_t* e) {
    for(unsigned i=e->pos;i<3u;++i)e->name[i]=' ';
    e->name[3]=0;e->pos=3;
    for(unsigned k=0;k<5u;++k)
        if(e->name[0]==rejected[k][0] && e->name[1]==rejected[k][1] && e->name[2]==rejected[k][2]) {
            t3_name_entry_default(e);
            return;
        }
}

void t3_name_entry_timeout(t3_name_entry_t* e) {e->pressed=e->moved=0;finish(e);}

int t3_name_entry_step(t3_name_entry_t* e,int step,int face,int* unlock_gon) {
    e->pressed=e->moved=0;
    if(e->pos>=3u)return 1;
    if(step)e->moved=1;
    e->cursor=(uint8_t)(((int)e->cursor+(step>0?1:step<0?-1:0)+(int)T3_NAME_ENTRY_SYMBOLS)%(int)T3_NAME_ENTRY_SYMBOLS);
    const char c=t3_name_entry_alphabet[e->cursor];
    e->name[e->pos]=c;
    if(!face)return 0;
    e->pressed=1;
    if(c=='<') {
        if(e->pos){e->name[e->pos]=' ';--e->pos;}
        return 0;
    }
    if(c=='='){finish(e);return 1;}
    if(++e->pos<3u)return 0;
    if(unlock_gon && e->name[0]=='G' && e->name[1]=='O' && e->name[2]=='N')*unlock_gon=1;
    finish(e);
    return 1;
}
