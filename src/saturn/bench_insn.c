#include "bench_insn.h"
#if defined(T3_BENCH_INSN)
#include "fighter_pack.h"
#include "saturn/insnbench.h"
#include "saturn/parallel.h"
#include "saturn/time.h"

#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))

/* Rows: every op of insnbench.h, then a store over a Low WRAM buffer (the fighter arena's unused tail),
 * where a write-through store goes to the slower memory.
 * Columns: the Master (Slave idle on its own FRT), the Slave while the Master polls the mailbox
 * without a pause (sat_parallel_wait, as the game's join does), and the Slave again while the Master
 * spins on its own FRT and looks at the mailbox about once a millisecond (trip 4: the Slave's stores
 * cost 2.2 times the Master's). */
enum { GROUPS=2000u, WARM=250u, TASK=0x113u, WAIT_MS=60000u, LOW_ROW=SAT_INSNBENCH_OPS, ROWS=SAT_INSNBENCH_OPS+1u,
       ROW=11, FIRST_Y=24, COLS=3u, QUIET_TICKS=210u };
static volatile uint16_t g_ticks[COLS][ROWS];   /* FRT ticks, written past the caches */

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
    const uint32_t* const args=(const uint32_t*)in;
    run_cpu(args[1],args[0]);
    return SAT_OK;
}

/* Waits for the Slave without touching the bus between checks: the FRT is on the chip. */
static sat_result_t quiet_wait(sat_parallel_handle_t handle) {
    for(uint32_t checks=0u;checks<WAIT_MS;++checks) {
        const uint16_t begin=sat_time_frc();
        while((uint16_t)(sat_time_frc()-begin)<QUIET_TICKS) {}
        sat_result_t st=sat_parallel_service();
        if(st!=SAT_OK)return st;
        if(sat_parallel_done(handle))return sat_parallel_wait(handle,WAIT_MS);
    }
    return SAT_ERR_TIMEOUT;
}

static sat_result_t run_slave(uintptr_t low,unsigned column,int quiet) {
    uint32_t in[2],out;   /* the wait below ends before this returns */
    sat_parallel_handle_t handle=0;
    sat_result_t st;
    in[0]=(uint32_t)low;in[1]=column;
    if((st=sat_parallel_submit(TASK,in,sizeof in,&out,sizeof out,&handle))!=SAT_OK)return st;
    st=quiet?quiet_wait(handle):sat_parallel_wait(handle,WAIT_MS);
    if(st==SAT_OK){uint32_t size=0u;st=sat_parallel_result(handle,&size);}
    (void)sat_parallel_release(handle);
    return st;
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
    if((st=run_slave(low,1u,0))!=SAT_OK)return st;
    return run_slave(low,2u,1);
}

sat_result_t t3_bench_insn_draw(sat_hud_t* hud) {
    sat_result_t st;
    static const char* const kPrefix[COLS]={"","S ","Q "};
    static const int kX[COLS]={16,144,216};
    if((st=sat_hud_text(hud,"INSN NS X10 M / S / Q",24,12))!=SAT_OK)return st;
    uint32_t baseline[COLS];
    for(unsigned cpu=0;cpu<COLS;++cpu)baseline[cpu]=*UNCACHED(volatile uint16_t,&g_ticks[cpu][0]);
    for(unsigned i=0;i<ROWS;++i) {
        const sat_insnbench_op_t op=i==LOW_ROW?SAT_INSNBENCH_STOREL:(sat_insnbench_op_t)i;
        const int y=FIRST_Y+ROW*(int)i;
        char label[12]="LO ";
        const char* name=sat_insnbench_name(op);
        unsigned k=i==LOW_ROW?3u:0u;
        while(*name&&k<10u)label[k++]=*name++;
        label[k++]=' ';label[k]=0;
        for(unsigned cpu=0;cpu<COLS;++cpu) {
            const uint32_t ticks=*UNCACHED(volatile uint16_t,&g_ticks[cpu][i]);
            /* LOOP is the baseline: shown per pass (8 units). */
            const uint32_t v=i==0u?sat_insnbench_ns10(ticks,0u,GROUPS)*8u:sat_insnbench_ns10(ticks,baseline[cpu],GROUPS);
            if((st=sat_hud_value(hud,cpu==0u?label:kPrefix[cpu],v,kX[cpu],y))!=SAT_OK)return st;
        }
    }
    return SAT_OK;
}
#endif
