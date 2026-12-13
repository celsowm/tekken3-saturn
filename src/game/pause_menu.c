/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * See pause_menu.h and Tekken3Remake docs/research/code/modes.md ("Pause"). */
#include "pause_menu.h"

void t3_pause_menu_open(t3_pause_menu_t* m,unsigned who) {
    m->open=1;
    m->who=(uint8_t)(who&1u);
    m->cursor=T3_PAUSE_CANCEL;
    m->inert=T3_PAUSE_INERT_FRAMES;
    m->command=0;
}

unsigned t3_pause_menu_step(t3_pause_menu_t* m,unsigned pressed) {
    if(!m->open)return T3_PAUSE_NONE;
    if(m->command)return T3_PAUSE_NONE;      /* the caller drives the list */
    if(m->inert) {--m->inert;return T3_PAUSE_NONE;}
    if(pressed&T3_PAUSE_UP)m->cursor=(uint8_t)(m->cursor?m->cursor-1u:T3_PAUSE_ITEMS-1u);
    if(pressed&T3_PAUSE_DOWN)m->cursor=(uint8_t)((m->cursor+1u)%T3_PAUSE_ITEMS);
    if(!(pressed&T3_PAUSE_OK))return T3_PAUSE_NONE;
    switch(m->cursor) {
    case T3_PAUSE_CANCEL:
        m->open=0;
        return T3_PAUSE_RESUME;
    case T3_PAUSE_COMMAND:
        m->command=1;
        return T3_PAUSE_COMMAND_LIST;
    default:
        m->open=0;
        return T3_PAUSE_LEAVE;
    }
}

void t3_pause_menu_command_done(t3_pause_menu_t* m) {
    m->command=0;
    m->cursor=T3_PAUSE_COMMAND;
    m->inert=T3_PAUSE_INERT_FRAMES;
}
