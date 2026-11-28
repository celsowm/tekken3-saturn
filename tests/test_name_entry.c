/* The ranking's name entry (src/game/name_entry.c). */
#include "name_entry.h"
#include <assert.h>
#include <string.h>

/* Moves the cursor to `c` from where it is (right only) and enters it. */
static int type(t3_name_entry_t* e,char c,int* gon) {
    while(t3_name_entry_alphabet[e->cursor]!=c)(void)t3_name_entry_step(e,1,0,gon);
    return t3_name_entry_step(e,0,1,gon);
}

int main(void) {
    t3_name_entry_t e;int gon=0;
    assert(strlen(t3_name_entry_alphabet)==T3_NAME_ENTRY_SYMBOLS);
    /* The cursor wraps both ways, and its symbol shows at the entry position. */
    t3_name_entry_init(&e,"HWOARANG");
    assert(!t3_name_entry_step(&e,-1,0,&gon) && e.cursor==39u && e.moved && e.name[0]==' ');
    assert(!t3_name_entry_step(&e,1,0,&gon) && e.cursor==0u && e.name[0]=='A');
    /* Three letters complete the name. */
    assert(!type(&e,'C',&gon) && !type(&e,'E',&gon) && type(&e,'L',&gon));
    assert(!strcmp(e.name,"CEL") && e.pos==3u && !gon);
    /* `<` steps back, `=` ends with spaces. */
    t3_name_entry_init(&e,"LEI");
    assert(!type(&e,'X',&gon) && !type(&e,'Y',&gon) && !type(&e,'<',&gon) && e.pos==1u);
    assert(type(&e,'=',&gon) && !strcmp(e.name,"X  "));
    /* Rejected names become the character's first three letters. */
    t3_name_entry_init(&e,"HWOARANG");
    assert(!type(&e,'S',&gon) && !type(&e,'O',&gon) && type(&e,'B',&gon) && !strcmp(e.name,"HWO"));
    t3_name_entry_init(&e,"LEI");
    assert(type(&e,'=',&gon) && !strcmp(e.name,"LEI"));   /* "   " is rejected too */
    /* GON unlocks Gon only when typed out, not when ended with `=`. */
    t3_name_entry_init(&e,"PAUL");gon=0;
    assert(!type(&e,'G',&gon) && !type(&e,'O',&gon) && type(&e,'N',&gon) && gon && !strcmp(e.name,"GON"));
    /* Timeout and START. */
    t3_name_entry_init(&e,"KING");
    assert(!type(&e,'Q',&gon));t3_name_entry_timeout(&e);assert(!strcmp(e.name,"Q  "));
    t3_name_entry_init(&e,"KING");t3_name_entry_default(&e);assert(!strcmp(e.name,"KIN") && e.pos==3u);
    return 0;
}
