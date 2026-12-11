#include "bench_kernels.h"
#include <saturn/parallel.h>
#include <saturn/time.h>

/* Shared words go past both caches: the Master writes the gate, the Slave the sums. */
#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))
static volatile uint32_t g_gate;
static volatile uint32_t g_sum[T3_KERNELS][T3_KERNEL_WAYS];
static volatile uint32_t g_samples;
static uint32_t g_calls;   /* the Slave's */

int t3_bench_kernels_sample(void) {
    if(!*UNCACHED(volatile uint32_t,&g_gate))return 0;
    if((g_calls++&7u)!=0u)return 0;
    ++*UNCACHED(volatile uint32_t,&g_samples);
    return 1;
}
uint16_t t3_bench_kernels_now(void) {return sat_time_frc();}
void t3_bench_kernels_purge(void) {sat_parallel_purge_cache();}
void t3_bench_kernels_add(unsigned kernel,unsigned way,uint16_t ticks) {
    *UNCACHED(volatile uint32_t,&g_sum[kernel][way])+=ticks;
}
void t3_bench_kernels_gate(int on) {*UNCACHED(volatile uint32_t,&g_gate)=on?1u:0u;}
void t3_bench_kernels_totals(uint32_t sum[T3_KERNELS][T3_KERNEL_WAYS],uint32_t* samples) {
    for(unsigned k=0;k<T3_KERNELS;++k)
        for(unsigned w=0;w<T3_KERNEL_WAYS;++w)sum[k][w]=*UNCACHED(volatile uint32_t,&g_sum[k][w]);
    *samples=*UNCACHED(volatile uint32_t,&g_samples);
}
