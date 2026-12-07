/* Console frame timeline: docs/FRAME_TIMELINE_CONSOLE.md. */
#include "frame_timeline.h"
#if defined(T3_POSE_HELPER)
#include "pose_helper.h"
#endif
#if defined(T3_FRAME_TIMELINE)
#include "saturn/color.h"
#include "saturn/parallel.h"
#include "saturn/time.h"
#include "saturn/timeline.h"
#include "saturn/vdp1.h"
#include "saturn/video.h"
#include "sim_profile.h"
#if defined(T3_PC_SAMPLE)
#include "saturn/pc_sample.h"
#endif

#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))

enum {
    SPANS=24, CLOCK_TASK=0x103u, SYNC_ROUNDS=16, SPIN_LIMIT=4000u,
    PAGE_FIELDS=360u, WINDOW_FIELDS=60u,
    BAR_X=16, BAR_W=296, BAR_FIELDS=10, ROW=12,
};
/* The pages, in their order on screen: the usual report first (main.c draws it). */
enum { PAGE_REPORT, PAGE_TIMELINE, PAGE_PARTS, PAGE_PC_MASTER, PAGE_PC_SLAVE };
static const uint8_t g_pages[]={
    PAGE_REPORT,PAGE_TIMELINE,
#if defined(T3_SIM_PROFILE)
    PAGE_PARTS,
#endif
#if defined(T3_PC_SAMPLE)
    PAGE_PC_MASTER,PAGE_PC_SLAVE,
#endif
};
enum { PAGES=sizeof g_pages };
static unsigned page_id(void) {
    return g_pages[(sat_field_count()/PAGE_FIELDS)%PAGES];
}

#if defined(T3_PC_SAMPLE)
/* Where each CPU runs (saturn/pc_sample.h): the Slave in 256-byte blocks, the Master, which mostly
 * waits for it, in 512-byte ones. The program's code is at most PC_TEXT_BYTES from its load address. */
enum { PC_TASK=0x104u, PC_BASE=0x06004000u, PC_TEXT_BYTES=0x90000u, PC_PERIOD=192u,
       PC_MASTER_SHIFT=9u, PC_SLAVE_SHIFT=8u, PC_ROWS=12u, PC_COLUMNS=3u };
extern const char t3_code_end[] __asm__("__data_start");   /* the end of the code (saturn.ld) */
sat_pc_sample_t g_t3_pc_master,g_t3_pc_slave;
uint16_t g_t3_pc_master_blocks[PC_TEXT_BYTES>>PC_MASTER_SHIFT],g_t3_pc_slave_blocks[PC_TEXT_BYTES>>PC_SLAVE_SHIFT];
static sat_result_t g_pc_slave_started=SAT_ERR_NOT_INITIALIZED;
static uint32_t pc_blocks(unsigned shift,uint32_t capacity) {
    const uint32_t bytes=(uint32_t)(uintptr_t)t3_code_end-PC_BASE;
    const uint32_t n=(bytes+(1u<<shift)-1u)>>shift;
    return n<capacity?n:capacity;
}
static sat_result_t pc_task(const void* input,uint32_t bytes,void* output,uint32_t capacity,uint32_t* written) {
    (void)input;(void)bytes;(void)output;(void)capacity;
    *written=0u;
    return sat_pc_sample_start(&g_t3_pc_slave,g_t3_pc_slave_blocks,
        pc_blocks(PC_SLAVE_SHIFT,sizeof g_t3_pc_slave_blocks/sizeof g_t3_pc_slave_blocks[0]),
        PC_BASE,PC_SLAVE_SHIFT,PC_PERIOD);
}
static void pc_start(void) {
    static uint32_t in,out;
    sat_parallel_handle_t handle=0;
    (void)sat_pc_sample_start(&g_t3_pc_master,g_t3_pc_master_blocks,
        pc_blocks(PC_MASTER_SHIFT,sizeof g_t3_pc_master_blocks/sizeof g_t3_pc_master_blocks[0]),
        PC_BASE,PC_MASTER_SHIFT,PC_PERIOD);
    if(sat_parallel_submit(PC_TASK,&in,sizeof in,&out,sizeof out,&handle)!=SAT_OK)return;
    sat_result_t st=sat_parallel_wait(handle,60000u);
    if(st==SAT_OK){uint32_t size=0u;st=sat_parallel_result(handle,&size);}
    (void)sat_parallel_release(handle);
    g_pc_slave_started=st;
}
#endif

/* Master lane: Master only. Slave lane and spans: through the cache-through alias on both CPUs. */
static sat_timeline_lane_t g_master,g_slave;
static sat_timeline_span_t g_master_spans[SPANS],g_slave_spans[SPANS];
static struct { volatile uint32_t request,reply; volatile uint16_t remote; } g_sync;
static uint16_t g_offset,g_sync_trip=0xFFFFu,g_field_ticks;
static uint8_t g_synced;
static uint32_t g_page_epoch;

/* The last completed image, as drawn. */
static sat_timeline_span_t g_shown_master[SPANS],g_shown_slave[SPANS];
static uint16_t g_shown_master_count,g_shown_slave_count;
static uint32_t g_shown_fields,g_shown_ticks;

/* Sums over about a second, and the view computed from the last one. */
typedef struct {
    uint32_t master[T3_TL_MASTER_TAGS],slave[T3_TL_SLAVE_TAGS];
    uint32_t solo,solo_n,par,par_n,images,fields,ticks,errors;
    uint32_t started;
} sums_t;
static sums_t g_sum;
static struct {
    uint32_t master[T3_TL_MASTER_TAGS],slave[T3_TL_SLAVE_TAGS];
    uint32_t solo,par,solo_n,par_n,fields_x10,ticks_x10,image,errors;
} g_view;

#if defined(T3_SIM_PROFILE)
static uint32_t g_parts_base[T3_SIM_STAGES],g_parts_base_ticks,g_parts_view[T3_SIM_STAGES],g_parts_ticks;
#endif

static uint32_t tenth_ms(uint32_t ticks,uint32_t n) {
    const uint64_t per=(uint64_t)sat_time_frequency_hz()*n;
    return per?(uint32_t)(((uint64_t)ticks*10000u+per/2u)/per):0u;
}

static sat_result_t clock_task(const void* input,uint32_t bytes,void* output,uint32_t capacity,
        uint32_t* written) {
    volatile uint32_t* request=UNCACHED(volatile uint32_t,&g_sync.request);
    volatile uint32_t* reply=UNCACHED(volatile uint32_t,&g_sync.reply);
    volatile uint16_t* remote=UNCACHED(volatile uint16_t,&g_sync.remote);
    (void)input;(void)bytes;(void)output;(void)capacity;
    for(uint32_t i=1u;i<=SYNC_ROUNDS;++i) {
        const uint16_t from=sat_time_frc();
        while(*request!=i)
            if((uint16_t)(sat_time_frc()-from)>SPIN_LIMIT)return SAT_ERR_TIMEOUT;
        *remote=sat_time_frc();
        *reply=i;
    }
    *written=0u;
    return SAT_OK;
}

/* The Slave's counter against the Master's: the sample with the shortest round trip. */
static void calibrate(void) {
    static uint32_t in,out;
    volatile uint32_t* request=UNCACHED(volatile uint32_t,&g_sync.request);
    volatile uint32_t* reply=UNCACHED(volatile uint32_t,&g_sync.reply);
    volatile uint16_t* remote=UNCACHED(volatile uint16_t,&g_sync.remote);
    sat_parallel_handle_t handle=0;
    *request=0u;*reply=0u;
    g_synced=0;g_sync_trip=0xFFFFu;
    if(sat_parallel_submit(CLOCK_TASK,&in,sizeof in,&out,sizeof out,&handle)!=SAT_OK)return;
    int ok=1;
    for(uint32_t i=1u;i<=SYNC_ROUNDS && ok;++i) {
        const uint16_t before=sat_time_frc();
        *request=i;
        while(*reply!=i) {
            (void)sat_parallel_service();
            if((uint16_t)(sat_time_frc()-before)>SPIN_LIMIT){ok=0;break;}
        }
        if(!ok)break;
        const uint16_t after=sat_time_frc();
        if((uint16_t)(after-before)<g_sync_trip) {
            g_sync_trip=(uint16_t)(after-before);
            g_offset=sat_timeline_clock_offset(before,*remote,after);
        }
    }
    const sat_result_t st=sat_parallel_wait(handle,60000u);
    (void)sat_parallel_release(handle);
    g_synced=(uint8_t)(ok && st==SAT_OK);
}

static void open_window(void) {
    g_sum=(sums_t){0};
    g_sum.started=sat_field_count();
#if defined(T3_SIM_PROFILE)
    t3_sim_profile_totals(g_parts_base,&g_parts_base_ticks);
#endif
}

sat_result_t t3_tl_start(void) {
    static uint8_t registered;
    if(!registered) {
        sat_result_t st=sat_parallel_register_task(CLOCK_TASK,clock_task);
#if defined(T3_PC_SAMPLE)
        if(st==SAT_OK)st=sat_parallel_register_task(PC_TASK,pc_task);
#endif
        if(st!=SAT_OK)return st;
        registered=1;
    }
    sat_timeline_init(&g_master,g_master_spans,SPANS);
    sat_timeline_init(UNCACHED(sat_timeline_lane_t,&g_slave),UNCACHED(sat_timeline_span_t,g_slave_spans),SPANS);
    g_field_ticks=(uint16_t)(sat_time_frequency_hz()/sat_video_refresh_hz());
    calibrate();
#if defined(T3_PC_SAMPLE)
    pc_start();
#endif
    open_window();
    return SAT_OK;
}

unsigned t3_tl_page(void) {
    return page_id();
}

void t3_tl_frame_begin(void) {
    const uint32_t epoch=sat_field_count()/PAGE_FIELDS;
#if defined(T3_SIM_PROFILE)
    /* Only the tick-parts page pays for the per-call profile. */
    t3_sim_profile_enable(page_id()==PAGE_PARTS);
#endif
    if(epoch!=g_page_epoch) {   /* a new page starts a clean window */
        g_page_epoch=epoch;
        open_window();
#if defined(T3_PC_SAMPLE)
        /* Each profile page counts its own 6 s; the samplers run on every page. */
        if(page_id()==PAGE_PC_MASTER)sat_pc_sample_clear(&g_t3_pc_master);
        if(page_id()==PAGE_PC_SLAVE)sat_pc_sample_clear(&g_t3_pc_slave);
#endif
    }
    const uint16_t zero=sat_time_frc();
    sat_timeline_reset(&g_master,zero);
    sat_timeline_reset(UNCACHED(sat_timeline_lane_t,&g_slave),(uint16_t)(zero+g_offset));   /* the Slave is idle */
    sat_timeline_begin(&g_master,T3_TL_TOP,zero);
#if defined(T3_POSE_HELPER)
    t3_pose_helper_phase(T3_TL_TOP);
#endif
}

void t3_tl_phase(unsigned tag) {
#if defined(T3_POSE_HELPER)
    t3_pose_helper_phase(tag);
#endif
    const uint16_t now=sat_time_frc();
    if(g_master.open)sat_timeline_end(&g_master,now);
    sat_timeline_begin(&g_master,(uint16_t)tag,now);
}

void t3_tl_slave_begin(unsigned tag) {
    sat_timeline_begin(UNCACHED(sat_timeline_lane_t,&g_slave),(uint16_t)tag,sat_time_frc());
}

void t3_tl_slave_end(void) {
    sat_timeline_end(UNCACHED(sat_timeline_lane_t,&g_slave),sat_time_frc());
}

/* Ticks of a Slave span during which the Master only waited for the Slave. */
static uint32_t waited_over(const sat_timeline_span_t* s) {
    uint32_t total=0u;
    for(uint16_t i=0u;i<g_master.count;++i) {
        const sat_timeline_span_t* m=&g_master_spans[i];
        if(m->tag!=T3_TL_LEAD && m->tag!=T3_TL_JOIN)continue;
        const uint16_t a=s->start>m->start?s->start:m->start;
        const uint16_t b=s->end<m->end?s->end:m->end;
        if(b>a)total+=(uint16_t)(b-a);
    }
    return total;
}

static void close_window(void) {
    const uint32_t n=g_sum.images;
    for(unsigned i=0;i<T3_TL_MASTER_TAGS;++i)g_view.master[i]=tenth_ms(g_sum.master[i],n);
    for(unsigned i=0;i<T3_TL_SLAVE_TAGS;++i)g_view.slave[i]=tenth_ms(g_sum.slave[i],n);
    g_view.solo=tenth_ms(g_sum.solo,g_sum.solo_n);
    g_view.par=tenth_ms(g_sum.par,g_sum.par_n);
    g_view.solo_n=g_sum.solo_n;g_view.par_n=g_sum.par_n;
    g_view.fields_x10=n?(g_sum.fields*10u+n/2u)/n:0u;
    g_view.ticks_x10=n?(g_sum.ticks*10u+n/2u)/n:0u;
    uint32_t all=0u;
    for(unsigned i=0;i<T3_TL_MASTER_TAGS;++i)all+=g_sum.master[i];
    g_view.image=tenth_ms(all,n);
    g_view.errors=g_sum.errors;
#if defined(T3_SIM_PROFILE)
    uint32_t now[T3_SIM_STAGES],ticks=0u;
    t3_sim_profile_totals(now,&ticks);
    const uint32_t done=ticks-g_parts_base_ticks;
    const uint64_t per=(uint64_t)sat_time_frequency_hz()*done;
    for(unsigned i=0;i<T3_SIM_STAGES;++i) {
        const uint32_t d=now[i]-g_parts_base[i];
        g_parts_view[i]=per?(uint32_t)(((uint64_t)d*1000000u+per/2u)/per):0u;   /* microseconds per tick */
    }
    g_parts_ticks=done;
#endif
    open_window();
}

void t3_tl_frame_end(uint32_t fields,uint32_t ticks) {
    const sat_timeline_lane_t* slave=UNCACHED(sat_timeline_lane_t,&g_slave);
    const sat_timeline_span_t* slave_spans=UNCACHED(sat_timeline_span_t,g_slave_spans);
    if(g_master.open)sat_timeline_end(&g_master,sat_time_frc());
    g_shown_master_count=g_master.count;
    for(uint16_t i=0u;i<g_master.count;++i) {
        const sat_timeline_span_t s=g_master_spans[i];
        g_shown_master[i]=s;
        if(s.tag<T3_TL_MASTER_TAGS)g_sum.master[s.tag]+=(uint16_t)(s.end-s.start);
    }
    const uint16_t count=slave->count<SPANS?slave->count:SPANS;
    g_shown_slave_count=count;
    for(uint16_t i=0u;i<count;++i) {
        const sat_timeline_span_t s=slave_spans[i];
        const uint32_t length=(uint16_t)(s.end-s.start);
        g_shown_slave[i]=s;
        if(s.tag<T3_TL_SLAVE_TAGS)g_sum.slave[s.tag]+=length;
        if(s.tag==T3_TL_S_TICK && length) {
            /* Alone: the Master only waited throughout; beside: it worked throughout. */
            const uint32_t waited=waited_over(&s);
            if(waited*10u>=length*9u){g_sum.solo+=length;++g_sum.solo_n;}
            else if(waited*10u<=length){g_sum.par+=length;++g_sum.par_n;}
        }
    }
    g_sum.errors+=g_master.errors+g_master.dropped+slave->errors+slave->dropped;
    g_shown_fields=fields;g_shown_ticks=ticks;
    ++g_sum.images;g_sum.fields+=fields;g_sum.ticks+=ticks;
    if(sat_field_count()-g_sum.started>=WINDOW_FIELDS)close_window();
}

static const uint16_t g_master_colour[T3_TL_MASTER_TAGS]={
    SAT_RGB555(8,8,12),   /* TOP */
    SAT_RGB555(28,28,28), /* LOGIC */
    SAT_RGB555(31,4,4),   /* LEAD */
    SAT_RGB555(31,24,0),  /* MTICK */
    SAT_RGB555(4,26,6),   /* PREP */
    SAT_RGB555(0,24,28),  /* FLUSH */
    SAT_RGB555(24,8,28),  /* HUD */
    SAT_RGB555(12,18,6),  /* LIGHT */
    SAT_RGB555(20,0,0),   /* JOIN */
    SAT_RGB555(18,14,10), /* POST */
    SAT_RGB555(14,14,14), /* DIAG */
    SAT_RGB555(31,14,0),  /* PRESENT */
};
static const char* const g_master_name[T3_TL_MASTER_TAGS]={
    "TOP ","LOGIC ","LEAD ","MTICK ","PREP ","FLUSH ","HUD ","LIGHT ","JOIN ","POST ","DIAG ","PRES "};

static uint16_t slave_colour(const sat_timeline_span_t* s,unsigned* tick) {
    if(s->tag==T3_TL_S_TICK)return (*tick)++&1u?SAT_RGB555(2,16,4):SAT_RGB555(8,31,10);
    if(s->tag==T3_TL_S_PREP)return SAT_RGB555(4,26,6);
    return SAT_RGB555(0,24,28);
}

static sat_result_t lane(const sat_timeline_span_t* spans,uint16_t count,int y,int master) {
    const uint16_t window=(uint16_t)(g_field_ticks*BAR_FIELDS);
    sat_result_t st=sat_draw_rect_screen(BAR_X,(int16_t)y,BAR_W,10u,SAT_RGB555(3,3,6));
    unsigned tick=0u;
    for(uint16_t i=0u;i<count && st==SAT_OK;++i) {
        const sat_timeline_span_t* s=&spans[i];
        const uint16_t x0=sat_timeline_column(s->start,window,BAR_W);
        uint16_t x1=sat_timeline_column(s->end,window,BAR_W);
        if(x0>=BAR_W)continue;
        if(x1<=x0)x1=(uint16_t)(x0+1u);
        const uint16_t colour=master?(s->tag<T3_TL_MASTER_TAGS?g_master_colour[s->tag]:0x8000u):slave_colour(s,&tick);
        st=sat_draw_rect_screen((int16_t)(BAR_X+x0),(int16_t)y,(uint16_t)(x1-x0),10u,colour);
    }
    return st;
}

static sat_result_t draw_timeline(sat_hud_t* hud) {
    typedef struct {const char* label;uint32_t value;} row_t;
    sat_result_t st;
    if((st=sat_hud_value(hud,"TIMELINE 10 FLD  IMG FLD ",g_shown_fields,4,66))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"TK ",g_shown_ticks,264,66))!=SAT_OK)return st;
    if((st=sat_hud_text(hud,"M",4,79))!=SAT_OK)return st;
    if((st=lane(g_shown_master,g_shown_master_count,78,1))!=SAT_OK)return st;
    if((st=sat_hud_text(hud,"S",4,93))!=SAT_OK)return st;
    if((st=lane(g_shown_slave,g_shown_slave_count,92,0))!=SAT_OK)return st;
    for(int f=0;f<=BAR_FIELDS;++f)
        if((st=sat_draw_rect_screen((int16_t)(BAR_X+f*BAR_W/BAR_FIELDS-(f==BAR_FIELDS)),104,1u,4u,
                                    SAT_RGB555(31,31,31)))!=SAT_OK)return st;
    /* Master phases: average 0.1 ms per image, in two columns, a colour key before each. */
    for(unsigned i=0;i<T3_TL_MASTER_TAGS;++i) {
        const int x=i<6u?4:110,y=112+ROW*(int)(i%6u);
        if((st=sat_draw_rect_screen((int16_t)x,(int16_t)(y+1),6u,6u,g_master_colour[i]))!=SAT_OK)return st;
        if((st=sat_hud_value(hud,g_master_name[i],g_view.master[i],x+9,y))!=SAT_OK)return st;
    }
    const row_t bottom[]={
        {"IMG ",g_view.image},{"TKx10 ",g_view.ticks_x10},
        {"FLDx10 ",g_view.fields_x10},{"SYNC ",g_synced?g_sync_trip:9999u}};
    for(unsigned i=0;i<sizeof bottom/sizeof bottom[0];++i)
        if((st=sat_hud_value(hud,bottom[i].label,bottom[i].value,(i&1u)?119:13,184+ROW*(int)(i/2u)))!=SAT_OK)
            return st;
    /* The Slave: 0.1 ms per image, then per tick alone and beside the Master's work. */
    const row_t right[]={
        {"S PREP ",g_view.slave[T3_TL_S_PREP]},{"S TICK ",g_view.slave[T3_TL_S_TICK]},
        {"S STG ",g_view.slave[T3_TL_S_STAGE]},{"SOLO ",g_view.solo},{"PAR ",g_view.par},
        {"SOLO N ",g_view.solo_n},{"PAR N ",g_view.par_n},{"ERR ",g_view.errors}};
    for(unsigned i=0;i<sizeof right/sizeof right[0];++i)
        if((st=sat_hud_value(hud,right[i].label,right[i].value,216,112+ROW*(int)i))!=SAT_OK)return st;
    return SAT_OK;
}

#if defined(T3_SIM_PROFILE)
static const char* const g_part_name[T3_SIM_STAGES]={
    NULL,"MATCH ","COPY ","MVBEG ","GRND ","ROOT ","MOTN ","FK ","IK ","BLEND ","HEAD ","PARTS ",
    "COMPO ","BODY ","CONTC ","HITS ","BRNCH ","BRDEC ","CMD ","BRIDG ",NULL,NULL,"STEP ","AI ","CAM ",
    "LPOSE ","WROOT ","SLOTS ","SHAPE ","SAMPL "};
_Static_assert(T3_SIM_STAGES==30,"one name per simulation stage");
static sat_result_t draw_parts(sat_hud_t* hud) {
    sat_result_t st;
    if((st=sat_hud_value(hud,"TICK PARTS US/TICK  TICK ",g_parts_view[T3_SIM_TICK],4,66))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"N ",g_parts_ticks,264,66))!=SAT_OK)return st;
    unsigned row=0u;
    for(unsigned i=0;i<T3_SIM_STAGES;++i) {
        if(!g_part_name[i])continue;
        const int x=4+106*(int)(row/10u),y=80+ROW*(int)(row%10u);
        if((st=sat_hud_value(hud,g_part_name[i],g_parts_view[i],x,y))!=SAT_OK)return st;
        ++row;
    }
#if defined(T3_POSE_HELPER)
    /* The second fighter's local poses the Master computed, and the Slave did itself (pose_helper.c). */
    {
        uint32_t helped,own;
        t3_pose_helper_counts(&helped,&own);
        if((st=sat_hud_value(hud,"HLP ",helped,4+106*2,80+ROW*8))!=SAT_OK)return st;
        if((st=sat_hud_value(hud,"OWN ",own,4+106*2,80+ROW*9))!=SAT_OK)return st;
        /* Where the Master was when a job went unserved. */
        static const struct { const char* name; unsigned tag; } where[]={
            {"TOP ",T3_TL_TOP},{"LOGC ",T3_TL_LOGIC},{"LEAD ",T3_TL_LEAD},{"MTCK ",T3_TL_MTICK},
            {"PREP ",T3_TL_PREP},{"FLSH ",T3_TL_FLUSH},{"HUD ",T3_TL_HUD},{"LGHT ",T3_TL_LIGHT},
            {"JOIN ",T3_TL_JOIN}};
        for(unsigned i=0;i<sizeof(where)/sizeof(where[0]);++i)
            if((st=sat_hud_value(hud,where[i].name,t3_pose_helper_declined_in(where[i].tag),
                                 4+80*(int)(i%4u),80+ROW*(int)(10u+i/4u)))!=SAT_OK)return st;
    }
#endif
    return SAT_OK;
}
#endif

#if defined(T3_PC_SAMPLE)
static char hex_digit(unsigned v) {return (char)(v<10u?'0'+v:'A'+v-10u);}
/* "PC SLAVE 256B N 12345 OUT 12", then the busiest blocks, busiest first, down each column:
 * the block's address (five hex digits: 06xxxxx without the 06), its samples per thousand, and a
 * check digit (the sum of the eight digits before it, modulo 16) that tells a misread from the video. */
static sat_result_t draw_pc(sat_hud_t* hud,const sat_pc_sample_t* sampler,unsigned shift,int slave) {
    enum { N=PC_ROWS*PC_COLUMNS };
    const sat_pc_sample_t* s=UNCACHED(const sat_pc_sample_t,sampler);
    static uint16_t index[N],hits[N];
    sat_result_t st;
    char line[16];
    if((st=sat_hud_text(hud,slave?"PC SLAVE":"PC MASTER",4,66))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"B ",1u<<shift,84,66))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"N ",s->total,140,66))!=SAT_OK)return st;
    if((st=sat_hud_value(hud,"OUT ",slave&&g_pc_slave_started!=SAT_OK?9999u:s->outside,236,66))!=SAT_OK)
        return st;
    const uint32_t total=s->total;
    const uint32_t found=total?sat_pc_sample_top(sampler,index,hits,N):0u;
    for(uint32_t i=0u;i<found;++i) {
        const uint32_t address=(PC_BASE+((uint32_t)index[i]<<shift))&0xFFFFFu;
        uint32_t per=(uint32_t)(((uint64_t)hits[i]*1000u+total/2u)/total);
        if(per>999u)per=999u;
        unsigned sum=0u,k=0u;
        for(int d=16;d>=0;d-=4){const unsigned v=(address>>d)&15u;sum+=v;line[k++]=hex_digit(v);}
        line[k++]=' ';
        const unsigned digits[3]={per/100u,per/10u%10u,per%10u};
        for(unsigned d=0;d<3u;++d){sum+=digits[d];line[k++]=(char)('0'+digits[d]);}
        line[k++]=' ';
        line[k++]=hex_digit(sum&15u);
        line[k]=0;
        const int x=4+108*(int)(i/PC_ROWS),y=82+ROW*(int)(i%PC_ROWS);
        if((st=sat_hud_text(hud,line,x,y))!=SAT_OK)return st;
    }
    return SAT_OK;
}
#endif

sat_result_t t3_tl_draw(sat_hud_t* hud) {
    sat_result_t st;
    switch(page_id()) {
#if defined(T3_SIM_PROFILE)
    case PAGE_PARTS: st=draw_parts(hud); break;
#endif
#if defined(T3_PC_SAMPLE)
    case PAGE_PC_MASTER: st=draw_pc(hud,&g_t3_pc_master,PC_MASTER_SHIFT,0); break;
    case PAGE_PC_SLAVE: st=draw_pc(hud,&g_t3_pc_slave,PC_SLAVE_SHIFT,1); break;
#endif
    default: st=draw_timeline(hud); break;
    }
    /* Out of report commands: the rest of the page is left out, the game goes on. */
    return st==SAT_ERR_CAPACITY?SAT_OK:st;
}
#endif
