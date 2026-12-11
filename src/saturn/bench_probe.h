#ifndef T3_BENCH_PROBE_H
#define T3_BENCH_PROBE_H
/* The bench disc's probes (T3_BENCH, docs/REAL_HARDWARE.md): where each CPU
 * spends the measured fight, and what each kind of memory access costs, shown
 * on result pages that a photo reads. A measurement build, never a release. */
#include <stdint.h>
#include "saturn/core.h"
#include "saturn/hud.h"

/* With the Slave idle (after the image's join). */
sat_result_t t3_bench_probe_start(void);   /* the window opens: both samplers start */
void t3_bench_probe_zoom(void);            /* halfway: recount the busiest blocks finely */
sat_result_t t3_bench_probe_finish(void);  /* the window closes: samplers stop, memory costs run */

/* Result pages after the summary (page 0, drawn by main.c). */
enum { T3_BENCH_PROBE_PAGES = 3 };
sat_result_t t3_bench_probe_draw(sat_hud_t* hud, unsigned page);

#endif
