#ifndef T3_GAME_NAME_ENTRY_H
#define T3_GAME_NAME_ENTRY_H
/* The ranking's record name entry (ranking.ovl FUN_800C3438 and FUN_800C3480; modes.md "Ranking screen"). */
#include <stdint.h>

#define T3_NAME_ENTRY_SYMBOLS 40u
#define T3_NAME_ENTRY_FRAMES 3000u   /* the entry's timer; at 0 the name is completed with spaces */

typedef struct {
    char name[4];          /* three symbols and a terminator; the symbol under the cursor shows at `pos` */
    uint8_t pos;           /* letters entered, 3 once the name is complete */
    uint8_t cursor;        /* 0..39 in the alphabet */
    uint8_t pressed,moved; /* this frame: a face button was taken / the cursor moved (for the sounds) */
    char fallback[3];      /* the first three letters of the character's name */
} t3_name_entry_t;

/* The symbols, in the original's order. */
extern const char t3_name_entry_alphabet[T3_NAME_ENTRY_SYMBOLS+1u];

/* A blank name for the character whose name is `character_name` (any length; padded with spaces). */
void t3_name_entry_init(t3_name_entry_t* e,const char* character_name);
/* One frame: `step` -1/0/+1 moves the cursor (the pad's repeat, left/right), `face` a face button pressed. Returns 1
 * once the name is complete. A name typed as GON (not ended with `=`) sets *unlock_gon. */
int t3_name_entry_step(t3_name_entry_t* e,int step,int face,int* unlock_gon);
/* The timer ran out: the rest of the name becomes spaces. */
void t3_name_entry_timeout(t3_name_entry_t* e);
/* START during the entry: the character's name is taken. */
void t3_name_entry_default(t3_name_entry_t* e);
#endif
