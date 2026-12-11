/* The bench disc's probes: bench_probe.h. */
#include "bench_probe.h"
#if defined(T3_BENCH)
#include "fighter_pack.h"
#include "saturn/membench.h"
#include "saturn/parallel.h"
#include "saturn/pc_sample.h"

#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))

/* Samplers: 512-byte blocks over the program's code, then 16-byte fine blocks in the busiest eight,
 * counted in the same array. High WRAM has no room for the arrays: they and the Low WRAM write buffer
 * take the fighter arena's unused tail (t3_fighter_pack_bench_arena_tail). */
enum { PC_BASE=0x06004000u, PC_TEXT_BYTES=0x90000u, PC_SHIFT=9u, PC_ZOOM_SHIFT=4u, PC_PERIOD=192u,
       PC_BLOCKS=PC_TEXT_BYTES>>PC_SHIFT,
       PC_FINE=SAT_PC_SAMPLE_ZOOM_BLOCKS<<(PC_SHIFT-PC_ZOOM_SHIFT),
       TASK_PC_START=0x110u, TASK_PC_STOP=0x111u, TASK_CONTEND=0x112u,
       WAIT_MS=60000u, ROW=12, ROWS=11, COLUMNS=3 };
extern const char t3_code_end[] __asm__("__data_start");   /* the end of the code (saturn.ld) */

_Static_assert(PC_FINE<=PC_BLOCKS,"the fine counts share the block array");
typedef struct {
    sat_pc_sample_t sampler;
    uint16_t* blocks;             /* PC_BLOCKS block counts, then the fine counts */
    uint32_t total_at_zoom;   /* samples before the zoom, so the fine counts compare with what followed */
} pc_cpu_t;
static pc_cpu_t g_pc[2];      /* 0 Master, 1 Slave */
static sat_result_t g_slave_started=SAT_ERR_NOT_INITIALIZED;
static uint32_t* g_lo_scratch;

/* Memory costs. Reads go over program memory (code in High WRAM, the fighter arena in Low WRAM).
 * Writes go over a buffer on the Master stack (the window is closed, the stack has room) and over
 * one in the arena tail. */
enum { MEM_COUNT=8192u, HI_READ=0x06010000u, LO_READ=0x00260000u, HI_LOAD=0x06050000u, LO_LOAD=0x002A0000u,
       SPAN=0x20000u, THROUGH=0x20000000u };
enum { HI_SCRATCH_BYTES=512u, LO_SCRATCH_BYTES=256u };
enum { LOAD_NONE, LOAD_LOW, LOAD_HIGH };
typedef struct { const char* label; uintptr_t address; uint32_t span, stride; uint8_t op, load; } mem_test_t;
static const mem_test_t g_tests[]={
    {"HI HIT R32 ",HI_READ,1024u,4u,SAT_MEMBENCH_READ32,LOAD_NONE},
    {"HI MISS R32 ",HI_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_NONE},
    {"LO MISS R32 ",LO_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_NONE},
    {"HI SEQ R8 ",HI_READ,SPAN,1u,SAT_MEMBENCH_READ8,LOAD_NONE},
    {"LO SEQ R8 ",LO_READ,SPAN,1u,SAT_MEMBENCH_READ8,LOAD_NONE},
    {"HI UNC R32 ",HI_READ|THROUGH,SPAN,4u,SAT_MEMBENCH_READ32,LOAD_NONE},
    {"LO UNC R32 ",LO_READ|THROUGH,SPAN,4u,SAT_MEMBENCH_READ32,LOAD_NONE},
    {"HI W32 ",0u,HI_SCRATCH_BYTES,4u,SAT_MEMBENCH_WRITE32,LOAD_NONE},
    {"LO W32 ",1u,LO_SCRATCH_BYTES,4u,SAT_MEMBENCH_WRITE32,LOAD_NONE},
    {"HI MISS SL ",HI_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_LOW},
    {"LO MISS SL ",LO_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_LOW},
    {"LO SEQ8 SL ",LO_READ,SPAN,1u,SAT_MEMBENCH_READ8,LOAD_LOW},
    {"HI MISS SH ",HI_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_HIGH},
    {"LO MISS SH ",LO_READ,SPAN,16u,SAT_MEMBENCH_READ32,LOAD_HIGH},
};
enum { MEM_TESTS=sizeof g_tests/sizeof g_tests[0] };
static uint32_t g_ns10[MEM_TESTS];
static volatile uint32_t g_contend_stop,g_contend_running;

static uint32_t code_blocks(void) {
    const uint32_t n=((uint32_t)(uintptr_t)t3_code_end-PC_BASE+(1u<<PC_SHIFT)-1u)>>PC_SHIFT;
    return n<PC_BLOCKS?n:PC_BLOCKS;
}
static sat_result_t start_sampler(pc_cpu_t* cpu) {
    return sat_pc_sample_start(&cpu->sampler,cpu->blocks,code_blocks(),PC_BASE,PC_SHIFT,PC_PERIOD);
}
static sat_result_t pc_start_task(const void* in,uint32_t bytes,void* out,uint32_t capacity,uint32_t* written) {
    (void)in;(void)bytes;(void)out;(void)capacity;
    *written=0u;
    return start_sampler(&g_pc[1]);
}
static sat_result_t pc_stop_task(const void* in,uint32_t bytes,void* out,uint32_t capacity,uint32_t* written) {
    (void)in;(void)bytes;(void)out;(void)capacity;
    *written=0u;
    sat_pc_sample_stop();
    return SAT_OK;
}
static sat_result_t contend_task(const void* in,uint32_t bytes,void* out,uint32_t capacity,uint32_t* written) {
    (void)bytes;(void)out;(void)capacity;
    *written=0u;
    const uintptr_t address=*(const uint32_t*)in;
    *UNCACHED(volatile uint32_t,&g_contend_running)=1u;
    (void)sat_membench_contend(address,SPAN,&g_contend_stop);
    return SAT_OK;
}

/* Runs one Slave task and waits for it. */
static sat_result_t run_on_slave(uint16_t type,uint32_t argument) {
    static uint32_t in,out;
    sat_parallel_handle_t handle=0;
    in=argument;
    sat_result_t st=sat_parallel_submit(type,&in,sizeof in,&out,sizeof out,&handle);
    if(st!=SAT_OK)return st;
    st=sat_parallel_wait(handle,WAIT_MS);
    if(st==SAT_OK){uint32_t size=0u;st=sat_parallel_result(handle,&size);}
    (void)sat_parallel_release(handle);
    return st;
}

sat_result_t t3_bench_probe_start(void) {
    static uint8_t registered;
    if(!registered) {
        sat_result_t st=sat_parallel_register_task(TASK_PC_START,pc_start_task);
        if(st==SAT_OK)st=sat_parallel_register_task(TASK_PC_STOP,pc_stop_task);
        if(st==SAT_OK)st=sat_parallel_register_task(TASK_CONTEND,contend_task);
        if(st!=SAT_OK)return st;
        registered=1u;
    }
    uint32_t tail=0u;
    uint8_t* const arena=t3_fighter_pack_bench_arena_tail(&tail);
    if(!arena || tail<2u*PC_BLOCKS*sizeof(uint16_t)+LO_SCRATCH_BYTES)return SAT_ERR_CAPACITY;
    g_pc[0].blocks=(uint16_t*)arena;
    g_pc[1].blocks=g_pc[0].blocks+PC_BLOCKS;
    g_lo_scratch=(uint32_t*)(g_pc[1].blocks+PC_BLOCKS);
    sat_result_t st=start_sampler(&g_pc[0]);
    if(st!=SAT_OK)return st;
    g_slave_started=run_on_slave(TASK_PC_START,0u);
    return SAT_OK;
}

void t3_bench_probe_zoom(void) {
    for(unsigned c=0;c<2u;++c) {
        pc_cpu_t* const cpu=&g_pc[c];
        uint16_t index[SAT_PC_SAMPLE_ZOOM_BLOCKS],hits[SAT_PC_SAMPLE_ZOOM_BLOCKS];
        const uint32_t n=sat_pc_sample_top(&cpu->sampler,index,hits,SAT_PC_SAMPLE_ZOOM_BLOCKS);
        UNCACHED(pc_cpu_t,cpu)->total_at_zoom=UNCACHED(sat_pc_sample_t,&cpu->sampler)->total;
        (void)sat_pc_sample_zoom(&cpu->sampler,cpu->blocks,PC_BLOCKS,index,n,PC_ZOOM_SHIFT);
    }
}

static uintptr_t test_address(const mem_test_t* t,uint32_t* scratch) {
    return t->address==0u?(uintptr_t)scratch:t->address==1u?(uintptr_t)g_lo_scratch:t->address;
}

sat_result_t t3_bench_probe_finish(void) {
    sat_pc_sample_stop();
    if(g_slave_started==SAT_OK)(void)run_on_slave(TASK_PC_STOP,0u);
    uint32_t scratch[HI_SCRATCH_BYTES/4u] __attribute__((aligned(16)));
    for(unsigned i=0;i<MEM_TESTS;++i) {
        const mem_test_t* const t=&g_tests[i];
        sat_parallel_handle_t handle=0;
        static uint32_t in,out;
        if(t->load!=LOAD_NONE) {
            *UNCACHED(volatile uint32_t,&g_contend_stop)=0u;
            *UNCACHED(volatile uint32_t,&g_contend_running)=0u;
            in=t->load==LOAD_LOW?LO_LOAD:HI_LOAD;
            if(sat_parallel_submit(TASK_CONTEND,&in,sizeof in,&out,sizeof out,&handle)!=SAT_OK){g_ns10[i]=0u;continue;}
            uint32_t spin=0u;
            while(!*UNCACHED(volatile uint32_t,&g_contend_running) && ++spin<2000000u) {}
        }
        (void)sat_membench_run(test_address(t,scratch),t->span,t->stride,MEM_COUNT/8u,(sat_membench_op_t)t->op);   /* warm */
        g_ns10[i]=sat_membench_ns10(
            sat_membench_run(test_address(t,scratch),t->span,t->stride,MEM_COUNT,(sat_membench_op_t)t->op),MEM_COUNT);
        if(handle) {
            *UNCACHED(volatile uint32_t,&g_contend_stop)=1u;
            (void)sat_parallel_wait(handle,WAIT_MS);
            (void)sat_parallel_release(handle);
        }
    }
    return SAT_OK;
}

static char hex_digit(unsigned v) {return (char)(v<10u?'0'+v:'A'+v-10u);}

/* "PC MASTER 16B N 12345 ZOOM 712", then the busiest 16-byte blocks, busiest first, down each column:
 * the address (five hex digits: 06xxxxx without the 06), its share of the samples taken since the zoom
 * per thousand, and a check digit (the sum of the eight digits before it, modulo 16). ZOOM is the share
 * of those samples that fell in the zoomed blocks at all. */
static sat_result_t draw_pc(sat_hud_t* hud,unsigned c) {
    enum { N=ROWS*COLUMNS };
    const pc_cpu_t* const cpu=UNCACHED(const pc_cpu_t,&g_pc[c]);
    const sat_pc_sample_t* const s=&cpu->sampler;
    static uint32_t address[N];
    static uint16_t hits[N];
    sat_result_t st;
    char line[16];
    const uint32_t after=s->total-cpu->total_at_zoom;
    if((st=sat_hud_text(hud,c?"PC SLAVE 16B":"PC MASTER 16B",4,40))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"N ",after,124,40))!=SAT_OK)return st;
    const uint32_t zoom=after?(uint32_t)(((uint64_t)s->zoom_hits*1000u+after/2u)/after):0u;
    if((st=sat_hud_value(hud,"ZOOM ",c&&g_slave_started!=SAT_OK?9999u:zoom,212,40))!=SAT_OK)return st;
    const uint32_t found=after?sat_pc_sample_zoom_top(&g_pc[c].sampler,address,hits,N):0u;
    for(uint32_t i=0u;i<found;++i) {
        const uint32_t a=address[i]&0xFFFFFu;
        uint32_t per=(uint32_t)(((uint64_t)hits[i]*1000u+after/2u)/after);
        if(per>999u)per=999u;
        unsigned sum=0u,k=0u;
        for(int d=16;d>=0;d-=4){const unsigned v=(a>>d)&15u;sum+=v;line[k++]=hex_digit(v);}
        line[k++]=' ';
        const unsigned digits[3]={per/100u,per/10u%10u,per%10u};
        for(unsigned d=0;d<3u;++d){sum+=digits[d];line[k++]=(char)('0'+digits[d]);}
        line[k++]=' ';
        line[k++]=hex_digit(sum&15u);
        line[k]=0;
        if((st=sat_hud_text(hud,line,4+108*(int)(i/ROWS),58+ROW*(int)(i%ROWS)))!=SAT_OK)return st;
    }
    return SAT_OK;
}

/* Nanoseconds per access, times 10. SL/SH: while the Slave reads Low/High WRAM a line apart. */
static sat_result_t draw_memory(sat_hud_t* hud) {
    sat_result_t st;
    if((st=sat_hud_text(hud,"MEMORIA NS X10 POR ACESSO",24,28))!=SAT_OK)return st;
    for(unsigned i=0;i<MEM_TESTS;++i)
        if((st=sat_hud_value(hud,g_tests[i].label,g_ns10[i],24+150*(int)(i/7u),48+14*(int)(i%7u)))!=SAT_OK)
            return st;
    return SAT_OK;
}

sat_result_t t3_bench_probe_draw(sat_hud_t* hud,unsigned page) {
    switch(page) {
    case 0: return draw_pc(hud,0u);
    case 1: return draw_pc(hud,1u);
    default: return draw_memory(hud);
    }
}
#endif
