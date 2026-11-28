#ifndef T3_TEAM_FILL_H
#define T3_TEAM_FILL_H
#include <stdint.h>
#include "psx_match.h"

/* CPU team fill for Team Battle mode.
 * Ported from Tekken3Remake tools/research/screens_sim.py team_fill (verified against original FUN_800B2724).
 *
 * Original bug #60: the set-up passes the side's active flag (1 for human) instead of CPU flag (0 for CPU).
 * This means CPU teams never get the "least-used member" pick; they only get least-met picks.
 * Set fix_bug_60=1 to pass the correct CPU flag (active==0). */

/* Unlocked character bitmask: 0x800982D0 & 0x1F7FFF (21 bits for 21 chars) */
typedef uint32_t t3_unlocked_mask_t;

/* Met counts: u16 per character, 0x800AFFC4 */
typedef uint16_t t3_met_counts_t[21];

/* Usage stats for least-used: plays + losses + draws per character */
typedef struct {
    uint16_t plays;
    uint16_t losses;
    uint16_t draws;
} t3_usage_stats_t[21];

/* Fill a CPU team from the pool of available characters.
 * config: team_size[side] must be set; team_member[side][i] = 255 for free slots
 * unlocked: bitmask of unlocked characters
 * met_counts: u16 per character (updated in place)
 * usage_stats: plays/losses/draws per character (read only)
 * side: 0 or 1 (CPU side being filled)
 * is_cpu: 1 if this side is CPU-controlled, 0 if human (for bug #60)
 * fix_bug_60: if 1, pass CPU flag correctly; if 0, replicate original bug
 * rng_state: pointer to RNG state (x*5+1 generator at 0x8009F650) */
void t3_team_fill_cpu(t3_psx_match_config_t* config,
                      t3_unlocked_mask_t unlocked,
                      t3_met_counts_t met_counts,
                      const t3_usage_stats_t usage_stats,
                      unsigned side,
                      int is_cpu,
                      int fix_bug_60,
                      uint32_t* rng_state);

#endif