#include "sim_profile.h"
#include "psx_pose.h"
#include "psx_le.h"
#include <saturn/int_math.h>
#include <stdint.h>

#if defined(T3_SH2_KERNEL_VERIFY)
volatile uint32_t t3_sh2_kernel_verify[T3_SH2_VERIFY_COUNTERS];
/* The runtime has no memcmp. */
static int bytes_differ(const void* a,const void* b,size_t n) {
    const uint8_t* x=a;const uint8_t* y=b;
    while(n--)if(*x++!=*y++)return 1;
    return 0;
}
#endif
/* On the SH-2 the C definitions of the assembly kernels only serve the
 * verify build, which has no room for them at -O3. */
#if defined(__sh__) && defined(T3_SH2_KERNEL_VERIFY)
#define T3_REFERENCE __attribute__((optimize("Os"),noinline))
#else
#define T3_REFERENCE
#endif

static const uint8_t k_slots[10]={0u,1u,11u,2u,3u,7u,6u,10u,14u,17u};
/* The mask of k_slots. */
#define T3_PSX_FK_SLOTS UINT32_C(0x24CCF)
/* The other rotation slots, which FK leaves zero. */
static const uint8_t k_zero_slots[8]={4u,5u,8u,9u,12u,13u,15u,16u};

static int16_t sat16(int32_t v) {
    return (int16_t)(v>32767 ? 32767 : (v< -32768 ? -32768 : v));
}
static int16_t wrap16(int32_t v) {
    uint16_t w=(uint16_t)v;
    return (int16_t)(w<0x8000u?(int32_t)w:(int32_t)w-65536);
}
static int16_t gpf(int32_t a,int32_t b) {
    /* Both operands originate in signed 16-bit GTE IR registers. */
    return sat16(sat_floor_shift_i32(a*b,12u));
}
static int16_t sine(const t3_psx_trig_t* table,uint16_t angle,unsigned cos) {
    size_t index=(size_t)(((uint32_t)angle>>3u)&0x1FFEu)+
                 (cos?0x800u:0u);
    return t3_psx_le16(table->data+index);
}
static int valid_table(const t3_psx_trig_t* table) {
    return table && table->data && table->size==T3_PSX_TRIG_BYTES &&
        T3_PSX_LE_ALIGNED(table->data);
}

int t3_psx_euler_matrix(int16_t x,int16_t y,int16_t z,
                  const t3_psx_trig_t* trig,t3_psx_matrix_t* out) {
    if(!valid_table(trig) || !out)return 0;
    /* Port of the original GTE sequence documented in
     * Tekken3Remake tools/research/pose.py EulerToMatrix.
     * GPF (IR) saturation happens at each intermediate multiply. */
    int16_t sx=sine(trig,(uint16_t)x,0u),cx=sine(trig,(uint16_t)x,1u);
    int16_t sy=sine(trig,(uint16_t)y,0u),cy=sine(trig,(uint16_t)y,1u);
    int16_t sz=sine(trig,(uint16_t)z,0u),cz=sine(trig,(uint16_t)z,1u);
    int16_t a1=gpf(sx,cz),a2=gpf(sx,sz),a3=gpf(sx,cy);
    int16_t b1=gpf(sy,a1),b2=gpf(sy,a2);
    int16_t cxcz=gpf(cx,cz);
    int16_t b3=gpf(sy,cxcz),c1=gpf(cy,cz),c2=gpf(cy,sz),c3=gpf(cy,cx);
    int16_t cxsz=gpf(cx,sz);
    out->m[2][1]=a3;
    out->m[2][0]=wrap16(-sy);
    out->m[0][1]=wrap16((int32_t)b1-cxsz);
    out->m[1][1]=wrap16((int32_t)cxcz+b2);
    out->m[0][2]=wrap16((int32_t)a2+b3);
    out->m[1][2]=wrap16(sat_floor_shift_i32((int32_t)cxsz*sy,12u)-a1);
    out->m[0][0]=c1;
    out->m[1][0]=c2;
    out->m[2][2]=c3;
    return 1;
}
static T3_REFERENCE void fk_c(const int16_t pose[T3_PSX_POSE_CHANNELS],
                 const t3_psx_trig_t* table,t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS]) {
    for(unsigned i=0;i<10u;++i) {
        unsigned ch=19u+3u*i;
        t3_psx_euler_matrix(pose[ch],pose[ch+1u],pose[ch+2u],table,&out[k_slots[i]]);
    }
}
#if defined(__sh__)
/* psx_pose_sh2.s: the ten matrices of fk_c for a table whose entries are all
 * within +-4096, where no GTE product saturates. */
void t3_psx_pose_fk_sh2(const int16_t pose[T3_PSX_POSE_CHANNELS],const uint8_t* trig_data,
                        t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS]);
/* The last table found to hold only unit entries; checked once per table. */
static const uint8_t* g_unit_trig;
static int unit_trig(const t3_psx_trig_t* table) {
    if(table->data==g_unit_trig)return 1;
    for(size_t k=0;k<T3_PSX_TRIG_BYTES;k+=2u) {
        const int32_t v=t3_psx_le16(table->data+k);
        if(v>4096 || v< -4096)return 0;
    }
    g_unit_trig=table->data;
    return 1;
}
#endif
int T3_SIM_IMPL(t3_psx_pose_fk)(const int16_t pose[T3_PSX_POSE_CHANNELS],
                   const t3_psx_trig_t* table,
                   t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS],
                   uint32_t* valid_slots) {
    static const t3_psx_matrix_t zero;
    unsigned i;
    if (!pose || !valid_table(table) || !out || !valid_slots) return 0;
    /* Nothing fails past the checks above, so the matrices go straight to out
     * (Work RAM is write-through: no zero-fill and copy of a private array). */
#if defined(__sh__)
    if(unit_trig(table)) {
        t3_psx_pose_fk_sh2(pose,table->data,out);
#if defined(T3_SH2_KERNEL_VERIFY)
        t3_psx_matrix_t reference[T3_PSX_ROTATION_SLOTS];
        fk_c(pose,table,reference);
        ++t3_sh2_kernel_verify[T3_SH2_VERIFY_FK_CALLS];
        for(i=0;i<10u;++i)
            if(bytes_differ(&reference[k_slots[i]],&out[k_slots[i]],sizeof reference[0])) {
                ++t3_sh2_kernel_verify[T3_SH2_VERIFY_FK_DIFFS];
                break;
            }
#endif
    } else
#endif
    fk_c(pose,table,out);
    for(i=0;i<8u;++i)t3_psx_matrix_copy(&out[k_zero_slots[i]],&zero);
    *valid_slots=T3_PSX_FK_SLOTS;
    return 1;
}
T3_SIM_WRAP(int,t3_psx_pose_fk,T3_SIM_FK,
    (const int16_t pose[T3_PSX_POSE_CHANNELS],
                   const t3_psx_trig_t* table,
                   t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS],
                   uint32_t* valid_slots),
    (pose,table,out,valid_slots))

#define T3_BITS4(n) UINT32_C(1)<<(n),UINT32_C(1)<<((n)+1),UINT32_C(1)<<((n)+2),UINT32_C(1)<<((n)+3)
const uint32_t t3_psx_bits[32]={T3_BITS4(0),T3_BITS4(4),T3_BITS4(8),T3_BITS4(12),
    T3_BITS4(16),T3_BITS4(20),T3_BITS4(24),T3_BITS4(28)};
#undef T3_BITS4

#if defined(__sh__)
/* psx_pose_sh2.s: the parts loop of compose for a table whose topology was
 * checked. The rotation product is LibSaturn's (saturn/gte.h). */
int32_t t3_psx_compose_parts_sh2(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
    const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],uint32_t valid_slots,
    const t3_psx_joint_t* root,t3_psx_joint_t result[T3_PSX_DRAW_PARTS]);
#endif

/* Where the C loop of compose is built: the host, a build without the
 * topology fast path, and the verify build's reference. */
#if !defined(__sh__) || !defined(T3_POSE_TOPOLOGY_FAST) || defined(T3_SH2_KERNEL_VERIFY)
#define T3_COMPOSE_C 1
#endif
#if !defined(__sh__) || defined(T3_COMPOSE_C)
/* The definition: r is neither a nor b. */
static T3_REFERENCE void mul_rot_c(const t3_psx_matrix_t* a,const t3_psx_matrix_t* b,
                      t3_psx_matrix_t* r) {
    sat_gte_mul_rot_c(a,b,r);
}
#endif
int t3_psx_mul_rot(const t3_psx_matrix_t* a,const t3_psx_matrix_t* b,
                   t3_psx_matrix_t* out) {
    if(!a || !b || !out)return 0;
#if defined(T3_SH2_KERNEL_VERIFY)
    t3_psx_matrix_t reference;
    mul_rot_c(a,b,&reference);
    sat_gte_mul_rot(a,b,out);
    ++t3_sh2_kernel_verify[T3_SH2_VERIFY_MUL_CALLS];
    if(bytes_differ(&reference,out,sizeof reference))
        ++t3_sh2_kernel_verify[T3_SH2_VERIFY_MUL_DIFFS];
#else
    sat_gte_mul_rot(a,b,out);
#endif
    return 1;
}
static int valid_vec(t3_vec3i_t p) {
    return p.x>=-T3_PSX_UNIT_LIMIT && p.x<=T3_PSX_UNIT_LIMIT &&
           p.y>=-T3_PSX_UNIT_LIMIT && p.y<=T3_PSX_UNIT_LIMIT &&
           p.z>=-T3_PSX_UNIT_LIMIT && p.z<=T3_PSX_UNIT_LIMIT;
}
#if defined(T3_COMPOSE_C)
static int place(const t3_psx_joint_t* parent,const t3_vec3i_t* delta,
                 t3_vec3i_t* out) {
    int32_t coords[3];
    const int32_t x[3]={delta->x,delta->y,delta->z}; /* within the unit limit */
    unsigned i;
    for(i=0;i<3u;++i) {
        coords[i]=(i==0u?parent->origin.x:(i==1u?parent->origin.y:parent->origin.z))+
            t3_psx_dot12(parent->rotation.m[i],x);
        if(coords[i]<-T3_PSX_UNIT_LIMIT || coords[i]>T3_PSX_UNIT_LIMIT)
            return 0;
    }
    out->x=coords[0];
    out->y=coords[1];
    out->z=coords[2];
    return 1;
}
#endif
#if defined(T3_POSE_TOPOLOGY_FAST)
/* The part table whose topology was last checked, and the result. */
static const t3_psx_part_t* checked_parts;
static uint32_t checked_ok;
#endif
void t3_psx_pose_topology_reset(void) {
#if defined(T3_POSE_TOPOLOGY_FAST)
    checked_parts=0;checked_ok=0u;
#endif
}
/* The definition of the parts loop. It writes only the parts it composes
 * (rotation, zero pad, origin) into result and their mask into *mask, and
 * returns 0 when a part fails its checks (when check_topology) or a
 * coordinate leaves the limit. psx_pose_sh2.s does the same for a checked table. */
#if defined(T3_COMPOSE_C)
static T3_REFERENCE int compose_loop(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                        const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                        uint32_t valid_slots,const t3_psx_joint_t* root,
                        t3_psx_joint_t result[T3_PSX_DRAW_PARTS],
                        uint32_t* mask_out,int check_topology) {
    uint32_t mask=0u;
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i) {
        const t3_psx_part_t* p=&parts[i];
        const t3_psx_joint_t* par;
        if(check_topology && (p->parent < -1 || p->parent >= (int)i ||
           p->slot>=T3_PSX_DRAW_PARTS || !valid_vec(p->offset)))
            return 0;
        /* Slots 18..21 are costume-attachment rotations: no IK/FK
         * equivalent until attachment dynamics are implemented. */
        if(p->slot>=T3_PSX_ROTATION_SLOTS ||
           !(valid_slots & t3_psx_bit(p->slot)))continue;
        if(p->parent>=0 && !(mask & t3_psx_bit((unsigned)p->parent)))continue;
        par=p->parent<0?root:&result[p->parent];
        mul_rot_c(&par->rotation,&slots[p->slot],&result[i].rotation);
        if(!place(par,&p->offset,&result[i].origin))return 0;
        __builtin_memset((uint8_t*)&result[i]+sizeof(t3_psx_matrix_t),0,
                         offsetof(t3_psx_joint_t,origin)-sizeof(t3_psx_matrix_t));
        mask|=t3_psx_bit(i);
    }
    *mask_out=mask;
    return 1;
}
#endif
/* Composes into the caller's private array: only the parts in *mask_out are
 * written, and a written part's padding is zeroed with it (callers compare
 * joints as bytes). The public calls below publish from it, so a failed call
 * leaves their output as it was. */
static int compose_result(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                         uint32_t valid_slots,const t3_psx_joint_t* root,
                         t3_psx_joint_t result[T3_PSX_DRAW_PARTS],
                         uint32_t* mask_out) {
    uint32_t mask=0u;
    if (!parts || !slots || !root ||
        !valid_vec(root->origin) || (valid_slots>>T3_PSX_ROTATION_SLOTS))
        return 0;
#if defined(T3_POSE_TOPOLOGY_FAST)
    /* W5.2/W5.3 of docs/POST_VRAM_FRAME_RATE_PLAN.md: the part table is
     * imported, immutable data. The parent/slot/offset checks cannot change
     * between ticks, so they run once per array address and the per-tick loop
     * keeps only the pose checks. Failure still returns 0 before any output. */
    if(parts!=checked_parts) {
        for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i) {
            const t3_psx_part_t* p=&parts[i];
            if(p->parent < -1 || p->parent >= (int)i ||
               p->slot>=T3_PSX_DRAW_PARTS || !valid_vec(p->offset)) {
                checked_ok=0u;checked_parts=parts;
                return 0;
            }
        }
        checked_ok=1u;checked_parts=parts;
    }
    const int check_topology=!checked_ok;
#else
    const int check_topology=1;
#endif
#if defined(__sh__) && defined(T3_POSE_TOPOLOGY_FAST)
    /* A table that failed its check fails again at that part (every part is
     * reached unless a coordinate fails first), so only a checked one runs. */
    if(check_topology)return 0;
    {
        const int32_t composed=t3_psx_compose_parts_sh2(parts,slots,valid_slots,root,result);
#if defined(T3_SH2_KERNEL_VERIFY)
        {
            /* On the stack: neither Work RAM has room for a static one. The
             * verify build checks the Slave stack's unused depth. */
            t3_psx_joint_t reference[T3_PSX_DRAW_PARTS];
            uint32_t reference_mask=0u;
            const int ok=compose_loop(parts,slots,valid_slots,root,reference,&reference_mask,0);
            int differs=ok!=(composed>=0) || (ok && reference_mask!=(uint32_t)composed);
            for(unsigned i=0;ok && !differs && i<T3_PSX_DRAW_PARTS;++i)
                if((reference_mask&t3_psx_bit(i)) &&
                   bytes_differ(&reference[i],&result[i],sizeof result[i]))differs=1;
            ++t3_sh2_kernel_verify[T3_SH2_VERIFY_COMPOSE_CALLS];
            if(differs)++t3_sh2_kernel_verify[T3_SH2_VERIFY_COMPOSE_DIFFS];
        }
#endif
        if(composed<0)return 0;
        mask=(uint32_t)composed;
    }
#else
    if(!compose_loop(parts,slots,valid_slots,root,result,&mask,check_topology))return 0;
#endif
    *mask_out=mask;
    return 1;
}
int T3_SIM_IMPL(t3_psx_compose_parts)(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                         uint32_t valid_slots,const t3_psx_joint_t* root,
                         t3_psx_joint_t out[T3_PSX_DRAW_PARTS],
                         uint32_t* valid_parts) {
    /* The parts not in mask are zeroed before the copy instead of zero-filling
     * the whole array first. */
    t3_psx_joint_t result[T3_PSX_DRAW_PARTS];
    uint32_t mask=0u;
    if(!out || !valid_parts || !compose_result(parts,slots,valid_slots,root,result,&mask))return 0;
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i)
        if(!(mask&t3_psx_bit(i)))__builtin_memset(&result[i],0,sizeof result[i]);
    __builtin_memcpy(out,result,sizeof(result)); /* one call, not one per part */
    *valid_parts=mask;
    return 1;
}
T3_SIM_WRAP(int,t3_psx_compose_parts,T3_SIM_PARTS,
    (const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                         uint32_t valid_slots,const t3_psx_joint_t* root,
                         t3_psx_joint_t out[T3_PSX_DRAW_PARTS],
                         uint32_t* valid_parts),
    (parts,slots,valid_slots,root,out,valid_parts))

int T3_SIM_IMPL(t3_psx_compose_slots)(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                         uint32_t valid_slots,const t3_psx_joint_t* root,
                         t3_psx_joint_t out[T3_PSX_DRAW_PARTS],
                         uint32_t* valid_parts,uint32_t* filled_slots) {
    /* Each joint is stored once, at its slot: on the console every store goes
     * out to the bus, and the Slave pays about 7.7 cycles for each
     * (docs/PERF_PLAN_2026-12-11.md). The slots are checked before out is
     * touched. */
    t3_psx_joint_t result[T3_PSX_DRAW_PARTS];
    uint32_t mask=0u,filled=0u,valid;
    if(!out || !valid_parts || !filled_slots ||
       !compose_result(parts,slots,valid_slots,root,result,&mask))return 0;
    valid=mask;
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i,valid>>=1)if(valid&1u) {
        const unsigned slot=parts[i].slot;
        if(slot>=T3_PSX_DRAW_PARTS || (filled&t3_psx_bit(slot)))return 0;
        filled|=t3_psx_bit(slot);
    }
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i)
        if(!(filled&t3_psx_bit(i)))__builtin_memset(&out[i],0,sizeof out[i]);
    valid=mask;
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i,valid>>=1)if(valid&1u)out[parts[i].slot]=result[i];
    *valid_parts=mask;*filled_slots=filled;
    return 1;
}
T3_SIM_WRAP(int,t3_psx_compose_slots,T3_SIM_PARTS,
    (const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS],
                         uint32_t valid_slots,const t3_psx_joint_t* root,
                         t3_psx_joint_t out[T3_PSX_DRAW_PARTS],
                         uint32_t* valid_parts,uint32_t* filled_slots),
    (parts,slots,valid_slots,root,out,valid_parts,filled_slots))

int t3_psx_parts_to_slots(const t3_psx_part_t parts[T3_PSX_DRAW_PARTS],
                         const t3_psx_joint_t in[T3_PSX_DRAW_PARTS],uint32_t valid_parts,
                         t3_psx_joint_t out[T3_PSX_DRAW_PARTS],uint32_t* valid_slots) {
    /* in and out may be the same array, hence the private result; slots no
     * part fills are zeroed at the copy instead of zero-filling it first. */
    t3_psx_joint_t result[T3_PSX_DRAW_PARTS];uint32_t mask=0;
    if(!parts || !in || !out || !valid_slots || (valid_parts>>T3_PSX_DRAW_PARTS))return 0;
    uint32_t valid=valid_parts;
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i,valid>>=1)if(valid&1u) {
        unsigned slot=parts[i].slot;
        if(slot>=T3_PSX_DRAW_PARTS || (mask&t3_psx_bit(slot)))return 0;
        result[slot]=in[i];mask|=t3_psx_bit(slot);
    }
    for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i)
        if(!(mask&t3_psx_bit(i)))__builtin_memset(&result[i],0,sizeof result[i]);
    __builtin_memcpy(out,result,sizeof(result));
    *valid_slots=mask;return 1;
}
unsigned t3_psx_count_parts(uint32_t mask) {
    unsigned n=0u;
    while(mask){n+=(unsigned)(mask&1u);mask>>=1u;}
    return n;
}
