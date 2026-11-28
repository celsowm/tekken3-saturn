#ifndef T3_TEAM_DATA_H
#define T3_TEAM_DATA_H
#include <stdint.h>
#include "saturn/core.h"
#include "team_battle.h"
#include "boot_arg.h"
#include "saturn/exec.h"
_Static_assert(BOOT_ARG_BYTES+sizeof(t3_team_handoff_t)<=SAT_EXEC_ARG_MAX,
               "team handoff must fit in sat_exec arguments");

/* Menu selection values before packing them into the executable handoff. */
enum { T3_TEAM_MAX_MEMBERS=8 };

typedef struct {
    uint8_t  team_size[2]; /* 1-8 per side */
    uint8_t  member[2][T3_TEAM_MAX_MEMBERS];  /* character ids */
    uint8_t  costume[2][T3_TEAM_MAX_MEMBERS]; /* 0-3 */
    uint8_t  human_mask;   /* bit 0 = side 0 human, bit 1 = side 1 human */
} t3_team_data_t;

#endif
