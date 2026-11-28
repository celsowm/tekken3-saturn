#ifndef T3_TEAM_MET_SAVE_H
#define T3_TEAM_MET_SAVE_H
#include "saturn/core.h"
#include "saturn/save.h"

/* Team Battle met counts: u16 per character (21 characters = 42 bytes).
 * Matches original PS1 0x800AFFC4. Incremented per member after team battle. */
#define T3_TEAM_MET_COUNT 21
#define T3_TEAM_MET_BYTES (T3_TEAM_MET_COUNT * 2)

typedef uint16_t t3_team_met_t[T3_TEAM_MET_COUNT];

/* Load team battle met counts from backup. Returns SAT_OK on success, zeroes out on failure. */
sat_result_t t3_team_met_load(t3_team_met_t out, void* workspace, unsigned bytes);

/* Store team battle met counts to backup. */
sat_result_t t3_team_met_store(const t3_team_met_t in, void* workspace, unsigned bytes);


#endif
