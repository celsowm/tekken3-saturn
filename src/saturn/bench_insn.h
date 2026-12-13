#ifndef T3_BENCH_INSN_H
#define T3_BENCH_INSN_H
/* Bench disc page (T3_BENCH_INSN, docs/PERF_PLAN_2026-12-11.md, "After trip 3"): what each kind of SH-2
 * instruction costs on the console, on the Master and on the Slave, by LibSaturn's saturn/insnbench.h.
 * A measurement build, never a release. */
#include "saturn/core.h"
#include "saturn/hud.h"

/* With the Slave idle (after an image's join): times every instruction kind on the Master, then on
 * the Slave. Takes a few tens of ms with interrupts masked on each CPU. */
sat_result_t t3_bench_insn_run(void);
/* The result page: ns x10 per unit, Master then Slave, rows as in saturn/insnbench.h. */
sat_result_t t3_bench_insn_draw(sat_hud_t* hud);
#endif
