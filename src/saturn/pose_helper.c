#include "pose_helper.h"
#include <saturn/parallel.h>
#include "placement.h"

/* Handshake without test-and-set (TAS.B is not reliable on the Saturn's bus):
 * every shared word is read and written past both caches, and each job has a
 * sequence number. The Slave posts the job (posted=seq). The Master claims it
 * (claimed=seq), then reads taken; the Slave, when it needs the result, writes
 * taken=seq, then reads claimed. The two SH-2s are in order on one bus, so at
 * least one of them sees the other's write:
 *   - the Master sees taken==seq: it declines (done=seq, no result) and the
 *     Slave computes, waiting first for the verdict if it saw the claim;
 *   - otherwise the Slave sees claimed==seq and waits for done=seq with the
 *     Master's result.
 * A posted job is always settled before the next is written, so the Master
 * never reads a job while the Slave rewrites it. */
#define UNCACHED(type,p) ((type*)((uintptr_t)(p)|0x20000000u))
enum { VERDICT_DECLINED=0u,VERDICT_DONE=1u,VERDICT_FAILED=2u };
typedef struct {
    uint32_t posted,taken;   /* the Slave's */
    uint32_t claimed,done;   /* the Master's; done is seq<<2|verdict */
    uint32_t helped,declined;
    uint32_t phase,by_phase[16];   /* Master's frame phase; jobs declined in each */
    t3_motion_stream_t stream;
    t3_psx_pose_job_t job;
    t3_psx_pose_result_t result;
    /* The job's placement: written by the Slave before placed=seq. */
    uint32_t placed;
    t3_psx_pose_place_t place;
    t3_psx_matrix_t limbs[8],delta[17];
} shared_t;
static shared_t g_shared __attribute__((aligned(16))) T3_HOT_WRAM;
#define SHARED UNCACHED(volatile shared_t,&g_shared)

/* The Slave's: the last posted job and whether it is settled. */
static uint32_t g_seq,g_open;
/* The Master's knot cursor (the Slave keeps its own in the local pose cache). */
static t3_motion_cursor_t g_master_cursor T3_HOT_WRAM;

/* Slave: settle the open job. Returns the verdict, with the result in out
 * when the Master did the job. */
static unsigned settle(t3_psx_pose_result_t* out) {
    volatile shared_t* s=SHARED;
    const uint32_t seq=g_seq;
    g_open=0;
    s->taken=seq;
    if(s->claimed!=seq) {
        ++s->declined;
        ++s->by_phase[s->phase&15u];
        return VERDICT_DECLINED;
    }
    uint32_t done;
    while(((done=s->done)>>2)!=seq) {}
    const unsigned verdict=done&3u;
    if(verdict==VERDICT_DONE) {
        if(out) {
            const volatile uint32_t* from=(const volatile uint32_t*)&s->result;
            uint32_t* to=(uint32_t*)out;
            for(unsigned i=0;i<sizeof(*out)/4u;++i)to[i]=from[i];
        }
    } else ++s->declined;
    return verdict;
}
static void post(void* user,const t3_psx_pose_job_t* job) {
    (void)user;
    volatile shared_t* s=SHARED;
    if(g_open)(void)settle(NULL);
    const uint32_t seq=++g_seq;
    {
        const uint32_t* from=(const uint32_t*)job->stream;
        volatile uint32_t* to=(volatile uint32_t*)&s->stream;
        for(unsigned i=0;i<sizeof(t3_motion_stream_t)/4u;++i)to[i]=from[i];
    }
    s->job.stream=&g_shared.stream;
    s->job.frame=job->frame;s->job.spline=job->spline;
    s->job.trig=job->trig;s->job.ik=job->ik;
    s->posted=seq;
    g_open=1;
}
static void copy_out(volatile void* to,const void* from,unsigned bytes) {
    volatile uint16_t* t=to;const uint16_t* f=from;
    for(unsigned i=0;i<bytes/2u;++i)t[i]=f[i];
}
static void copy_in(void* to,const volatile void* from,unsigned bytes) {
    uint16_t* t=to;const volatile uint16_t* f=from;
    for(unsigned i=0;i<bytes/2u;++i)t[i]=f[i];
}
/* Slave, after placing the open job's fighter. Once the Master has the
 * placement it no longer reads the packet, and the Slave writes the next one
 * only after settling this job. */
static void place(void* user,const t3_psx_pose_place_t* p,const t3_psx_matrix_t limbs[8],
                  const t3_psx_matrix_t delta[17]) {
    (void)user;
    if(!g_open)return;
    volatile shared_t* s=SHARED;
    copy_out(&s->place,p,sizeof(*p));
    if(p->limbs_valid)copy_out(s->limbs,limbs,sizeof(s->limbs));
    if(p->rsqrt && p->blend_mode)copy_out(s->delta,delta,sizeof(s->delta));
    s->placed=g_seq;
}
static int collect(void* user,t3_psx_pose_result_t* out) {
    (void)user;
    if(!g_open)return 0;
    switch(settle(out)) {
    case VERDICT_DONE:return 1;
    case VERDICT_FAILED:return -1;
    default:return 0;
    }
}
const t3_psx_pose_helper_t t3_pose_helper={post,collect,place,0};

int t3_pose_helper_serve(void) {
    volatile shared_t* s=SHARED;
    const uint32_t seq=s->posted;
    if(!seq || s->claimed==seq || s->taken==seq)return 0;
    s->claimed=seq;
    if(s->taken==seq) {
        s->done=seq<<2|VERDICT_DECLINED;
        return 0;
    }
    /* The job's stream, tables and the bank bytes it points at may sit in
     * stale lines of this CPU's cache. */
    sat_parallel_purge_cache();
    t3_psx_pose_job_t job;
    t3_motion_stream_t stream;
    job.frame=s->job.frame;job.spline=s->job.spline;job.trig=s->job.trig;job.ik=s->job.ik;
    {
        const volatile uint32_t* from=(const volatile uint32_t*)&s->stream;
        uint32_t* to=(uint32_t*)&stream;
        for(unsigned i=0;i<sizeof(stream)/4u;++i)to[i]=from[i];
    }
    t3_psx_pose_result_t r;
    int ok=t3_psx_local_pose_direct(&stream,job.frame,job.spline,job.trig,job.ik,
        &g_master_cursor,r.pose,r.complete,&r.fk_mask,&r.mask,&r.root_xx);
    r.placed=0;
    if(ok && s->placed==seq) {
        /* The placement came in time: place the pose too. The packet was
         * written past both caches before placed, and the rsqrt table is
         * immutable. */
        t3_psx_pose_place_t p;
        t3_psx_matrix_t limbs[8],delta[17];
        copy_in(&p,&s->place,sizeof(p));
        if(p.limbs_valid)copy_in(limbs,s->limbs,sizeof(limbs));
        if(p.rsqrt && p.blend_mode)copy_in(delta,s->delta,sizeof(delta));
        ok=t3_psx_pose_place(&p,limbs,delta,r.pose,job.trig,&r.root,r.complete,&r.mask);
        r.placed=1;
    }
    if(ok) {
        const uint32_t* from=(const uint32_t*)&r;
        volatile uint32_t* to=(volatile uint32_t*)&s->result;
        for(unsigned i=0;i<sizeof(r)/4u;++i)to[i]=from[i];
        ++s->helped;
    }
    s->done=seq<<2|(ok?VERDICT_DONE:VERDICT_FAILED);
    return ok;
}
void t3_pose_helper_phase(unsigned tag) {SHARED->phase=tag;}
uint32_t t3_pose_helper_declined_in(unsigned tag) {return SHARED->by_phase[tag&15u];}
void t3_pose_helper_counts(uint32_t* helped,uint32_t* declined) {
    *helped=SHARED->helped;*declined=SHARED->declined;
}
