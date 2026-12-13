#include "bench_insn.h"
#if defined(T3_BENCH_INSN)
#include "fighter_pack.h"
#include "saturn/insnbench.h"
#include "saturn/parallel.h"

#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))

/* Rows: every op of insnbench.h, then a store over a Low WRAM buffer (the fighter arena's unused tail),
 * where a write-through store goes to the slower memory. */
enum { GROUPS=2000u, WARM=250u, TASK=0x113u, WAIT_MS=60000u, LOW_ROW=SAT_INSNBENCH_OPS, ROWS=SAT_INSNBENCH_OPS+1u,
       ROW=11, FIRST_Y=24 };
static volatile uint16_t g_ticks[2][ROWS];   /* 0 Master, 1 Slave; FRT ticks, written past the caches */

static void run_cpu(unsigned cpu,uintptr_t low) {
    uint32_t scratch[8] __attribute__((aligned(16)));
    for(unsigned i=0;i<ROWS;++i) {
        const sat_insnbench_op_t op=i==LOW_ROW?SAT_INSNBENCH_STOREL:(sat_insnbench_op_t)i;
        const uintptr_t where=i==LOW_ROW?low:(uintptr_t)scratch;
        if(i==LOW_ROW && where==0u) {*UNCACHED(volatile uint16_t,&g_ticks[cpu][i])=0u;continue;}
        (void)sat_insnbench_run(op,where,WARM);   /* the code and the buffer into the cache */
        *UNCACHED(volatile uint16_t,&g_ticks[cpu][i])=(uint16_t)sat_insnbench_run(op,where,GROUPS);
    }
}
static sat_result_t slave_task(const void* in,uint32_t bytes,void* out,uint32_t capacity,uint32_t* written) {
    (void)bytes;(void)out;(void)capacity;
    *written=0u;
    run_cpu(1u,*(const uint32_t*)in);
    return SAT_OK;
}

sat_result_t t3_bench_insn_run(void) {
    static uint8_t registered;
    uint32_t tail=0u;
    uint8_t* const arena=t3_fighter_pack_bench_arena_tail(&tail);
    const uintptr_t low=arena&&tail>=32u?((uintptr_t)arena+3u)&~(uintptr_t)3u:0u;
    sat_result_t st;
    if(!registered) {
        if((st=sat_parallel_register_task(TASK,slave_task))!=SAT_OK)return st;
        registered=1u;
    }
    run_cpu(0u,low);
    uint32_t in,out;   /* the wait below ends before this returns */
    sat_parallel_handle_t handle=0;
    in=(uint32_t)low;
    if((st=sat_parallel_submit(TASK,&in,sizeof in,&out,sizeof out,&handle))!=SAT_OK)return st;
    st=sat_parallel_wait(handle,WAIT_MS);
    if(st==SAT_OK){uint32_t size=0u;st=sat_parallel_result(handle,&size);}
    (void)sat_parallel_release(handle);
    return st;
}

sat_result_t t3_bench_insn_draw(sat_hud_t* hud) {
    sat_result_t st;
    if((st=sat_hud_text(hud,"INSN NS X10 M / S",24,12))!=SAT_OK)return st;
    const uint32_t baseline[2]={*UNCACHED(volatile uint16_t,&g_ticks[0][0]),*UNCACHED(volatile uint16_t,&g_ticks[1][0])};
    for(unsigned i=0;i<ROWS;++i) {
        const sat_insnbench_op_t op=i==LOW_ROW?SAT_INSNBENCH_STOREL:(sat_insnbench_op_t)i;
        const int y=FIRST_Y+ROW*(int)i;
        char label[12]="LO ";
        const char* name=sat_insnbench_name(op);
        unsigned k=i==LOW_ROW?3u:0u;
        while(*name&&k<10u)label[k++]=*name++;
        label[k++]=' ';label[k]=0;
        for(unsigned cpu=0;cpu<2u;++cpu) {
            const uint32_t ticks=*UNCACHED(volatile uint16_t,&g_ticks[cpu][i]);
            /* LOOP is the baseline: shown per pass (8 units). */
            const uint32_t v=i==0u?sat_insnbench_ns10(ticks,0u,GROUPS)*8u:sat_insnbench_ns10(ticks,baseline[cpu],GROUPS);
            if(cpu==0u) {if((st=sat_hud_value(hud,label,v,16,y))!=SAT_OK)return st;}
            else if((st=sat_hud_value(hud,"S ",v,200,y))!=SAT_OK)return st;
        }
    }
    return SAT_OK;
}
#endif
