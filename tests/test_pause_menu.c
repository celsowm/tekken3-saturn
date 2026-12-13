/* The fight's pause menu: opening, the cursor's wrap, the inert frames, CANCEL, COMMAND and RESET. */
#include <assert.h>
#include <stdio.h>
#include "pause_menu.h"

static t3_pause_menu_t m;

static void idle(unsigned frames) {
    for(unsigned i=0;i<frames;++i)assert(t3_pause_menu_step(&m,0)==T3_PAUSE_NONE);
}

int main(void) {
    /* Opening: CANCEL under the cursor, and the first presses are inert. */
    t3_pause_menu_open(&m,1);
    assert(m.open && m.who==1 && m.cursor==T3_PAUSE_CANCEL && m.inert==T3_PAUSE_INERT_FRAMES);
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_NONE && m.open);
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_NONE && m.open);
    idle(0);
    /* Now OK on CANCEL resumes. */
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_RESUME && !m.open);

    /* The cursor wraps both ways. */
    t3_pause_menu_open(&m,0);
    idle(T3_PAUSE_INERT_FRAMES);
    assert(t3_pause_menu_step(&m,T3_PAUSE_UP)==T3_PAUSE_NONE && m.cursor==T3_PAUSE_RESET);
    assert(t3_pause_menu_step(&m,T3_PAUSE_DOWN)==T3_PAUSE_NONE && m.cursor==T3_PAUSE_CANCEL);
    assert(t3_pause_menu_step(&m,T3_PAUSE_DOWN)==T3_PAUSE_NONE && m.cursor==T3_PAUSE_COMMAND);

    /* COMMAND hands the list to the caller; presses are ignored while it shows. */
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_COMMAND_LIST && m.command);
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_NONE && m.command && m.open);
    t3_pause_menu_command_done(&m);
    assert(!m.command && m.open && m.cursor==T3_PAUSE_COMMAND);
    idle(T3_PAUSE_INERT_FRAMES);

    /* RESET leaves the fight. */
    assert(t3_pause_menu_step(&m,T3_PAUSE_DOWN)==T3_PAUSE_NONE && m.cursor==T3_PAUSE_RESET);
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK)==T3_PAUSE_LEAVE && !m.open);

    /* Closed, the menu takes nothing. */
    assert(t3_pause_menu_step(&m,T3_PAUSE_OK|T3_PAUSE_UP)==T3_PAUSE_NONE && !m.open);

    printf("pause menu: ok\n");
    return 0;
}
