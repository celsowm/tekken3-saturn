/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * The pause menu of a fight (every mode but practice, which has its own), as the original runs it
 * (Tekken3Remake docs/research/code/modes.md, "Pause": FUN_8002B9EC, FUN_80078498, FUN_8007854C and the
 * item handler FUN_800B4EF8). Start from an active player opens it during a round; a face button or
 * Start picks the cursor's item; only CANCEL resumes. Items: CANCEL, COMMAND, RESET. The fight stands
 * still while it is open. See NOTICE.md. */
#ifndef T3_PAUSE_MENU_H
#define T3_PAUSE_MENU_H
#include <stdint.h>

/* The pad's edges, as the practice menu reads them. */
enum { T3_PAUSE_UP=1,T3_PAUSE_DOWN=2,T3_PAUSE_OK=4 };
/* The items, top to bottom. */
enum { T3_PAUSE_CANCEL,T3_PAUSE_COMMAND,T3_PAUSE_RESET,T3_PAUSE_ITEMS };
/* What a step asks the caller to do. */
enum { T3_PAUSE_NONE=0,T3_PAUSE_RESUME,T3_PAUSE_COMMAND_LIST,T3_PAUSE_LEAVE };
/* A press is ignored for this many frames after the menu opens or a page closes (the original's inert frames). */
enum { T3_PAUSE_INERT_FRAMES=2 };

typedef struct {
    uint8_t open;      /* the menu shows and the fight stands still */
    uint8_t who;       /* the pausing player, 0 or 1 */
    uint8_t cursor;    /* T3_PAUSE_CANCEL..T3_PAUSE_RESET */
    uint8_t inert;     /* frames left in which presses are ignored */
    uint8_t command;   /* the COMMAND list shows (the caller drives it) */
} t3_pause_menu_t;

/* Start during a round opens the menu for `who` with the cursor on CANCEL. */
void t3_pause_menu_open(t3_pause_menu_t* m,unsigned who);
/* One frame of the pausing player's pad edges (T3_PAUSE_*). Returns what the caller must do. */
unsigned t3_pause_menu_step(t3_pause_menu_t* m,unsigned pressed);
/* The caller closed the COMMAND list: back to the menu, on COMMAND, inert again. */
void t3_pause_menu_command_done(t3_pause_menu_t* m);

#endif
