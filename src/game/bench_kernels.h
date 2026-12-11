#ifndef T3_BENCH_KERNELS_H
#define T3_BENCH_KERNELS_H
/* Bench disc (T3_BENCH_KERNELS, docs/PERF_PLAN_2026-12-11.md): the Slave times two pure tick kernels
 * three ways on sampled ticks: as the game finds the caches (NAT), again at once (WARM), and after
 * purging its cache (COLD). Their ratio tells cache misses from instruction cost on the console. */
#include <stdint.h>

enum { T3_KERNEL_POSE, T3_KERNEL_COMPOSE, T3_KERNELS };
enum { T3_KERNEL_NAT, T3_KERNEL_WARM, T3_KERNEL_COLD, T3_KERNEL_WAYS };

#if defined(T3_BENCH_KERNELS)
/* Slave: is this tick sampled (the Master opened the window, every 8th call)? */
int t3_bench_kernels_sample(void);
uint16_t t3_bench_kernels_now(void);
void t3_bench_kernels_purge(void);
void t3_bench_kernels_add(unsigned kernel,unsigned way,uint16_t ticks);
/* Master. */
void t3_bench_kernels_gate(int on);
void t3_bench_kernels_totals(uint32_t sum[T3_KERNELS][T3_KERNEL_WAYS],uint32_t* samples);
#endif
#endif
