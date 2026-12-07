#ifndef T3_HW_DIAG_H
#define T3_HW_DIAG_H

/* The hardware diagnostic disc (T3_HW_DIAGNOSTICS): pages shown by INTRO.BIN before the movies, written on a
 * VDP2 bitmap so they stay readable when the VDP1 draws nothing. See docs/HW_DIAGNOSTIC_DISC.md. */
#include "saturn/cd_block.h"
#include "saturn/cdfs.h"
#include "saturn/movie.h"

/* The system page, then the CD read test. Returns when the player presses START on the last page. */
void t3_hw_diag_run(sat_cdfs_volume_t* volume, sat_cd_block_t* block);

/* The movie report on the same VDP2 page; START continues. */
void t3_hw_diag_movie_report(const char* name, sat_result_t status, const sat_movie_stats_t* stats, uint8_t skipped);

#ifdef T3_HW_SOUND_TEST
/* The sound test, in place of the pages above: runs its tests and shows the summary; never returns. */
void t3_hw_sound_run(sat_cdfs_volume_t* volume, sat_cd_block_t* block, sat_movie_player_t* player,
                     const sat_movie_play_options_t* options);
#endif

#endif
