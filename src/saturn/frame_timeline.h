#ifndef T3_FRAME_TIMELINE_H
#define T3_FRAME_TIMELINE_H
/* Console frame timeline (T3_FRAME_TIMELINE, docs/FRAME_TIMELINE_CONSOLE.md).
 * Records when each stage of one image ran on the Master and on the Slave,
 * on one time axis (LibSaturn saturn/timeline.h), and shows it on DEBUG pages
 * that a photo or a video of a real console can read. A measurement build,
 * never a release. */
#include <stdint.h>
#include "saturn/core.h"
#include "saturn/hud.h"

/* Master phases, in loop order. Each phase ends where the next begins. */
enum {
    T3_TL_TOP,      /* wait for the VBlank, begin the frame */
    T3_TL_LOGIC,    /* pads, menus, sound, catch-up count */
    T3_TL_LEAD,     /* waiting for the Slave's leading ticks */
    T3_TL_MTICK,    /* t3_characters_tick per tick on the Master */
    T3_TL_PREP,     /* camera, stage, actors, particles */
    T3_TL_FLUSH,    /* sort and emit the scene */
    T3_TL_HUD,      /* the game's HUD */
    T3_TL_LIGHT,    /* work done while the Slave still runs (stage, relight) */
    T3_TL_JOIN,     /* waiting for the Slave's deferred ticks */
    T3_TL_POST,     /* stage sync and presentation bookkeeping */
    T3_TL_DIAG,     /* this report and the diagnostics */
    T3_TL_PRESENT,  /* VDP2 stage present and sat_end_frame */
    T3_TL_MASTER_TAGS
};
/* Slave spans. */
enum { T3_TL_S_PREP, T3_TL_S_TICK, T3_TL_S_STAGE, T3_TL_SLAVE_TAGS };

#if defined(T3_FRAME_TIMELINE)
/* After the simulation task is registered: registers the clock task and
 * measures the Slave's counter against the Master's. */
sat_result_t t3_tl_start(void);
void t3_tl_frame_begin(void);
void t3_tl_phase(unsigned tag);
/* After sat_end_frame: fields the image covered and ticks it simulated. */
void t3_tl_frame_end(uint32_t fields,uint32_t ticks);
/* Slave side. */
void t3_tl_slave_begin(unsigned tag);
void t3_tl_slave_end(void);
/* 0 the usual report (main.c draws it); the others are this file's (the
 * timeline, the tick parts, the Master and Slave profiles). Every 6 s. */
unsigned t3_tl_page(void);
sat_result_t t3_tl_draw(sat_hud_t* hud);
#define T3_TL(call) call
#else
#define T3_TL(call) ((void)0)
#endif
#endif
