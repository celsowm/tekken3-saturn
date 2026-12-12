/* T3_SH2_KERNEL_VERIFY: fuzz the SH-2 pose kernels once at boot. psx_pose.c runs the C
 * definition beside every kernel call and counts differences in t3_sh2_kernel_verify; this
 * feeds those calls random and edge inputs (saturating products, coordinates at the limit,
 * arbitrary part trees) before the game starts. A probe dumps the counters. */
#include "kernel_verify.h"
#include "psx_pose.h"
#include "t3_local_divmot.h"

#if defined(T3_SH2_KERNEL_VERIFY)
static uint32_t g_state=0x2545F491u;
static uint32_t next(void) {
    g_state^=g_state<<13;g_state^=g_state>>17;g_state^=g_state<<5;
    return g_state;
}
static int16_t entry(void) {
    static const int16_t edge[8]={-32768,32767,-32767,4096,-4096,0,16384,-16385};
    const uint32_t r=next();
    switch(r&7u) {
    case 0u: return edge[(r>>3)&7u];
    case 1u: case 2u: return (int16_t)(r>>16);
    default: return (int16_t)((int32_t)((r>>16)%8193u)-4096);
    }
}
static void matrix(t3_psx_matrix_t* m) {
    for(unsigned i=0;i<3u;++i)for(unsigned j=0;j<3u;++j)m->m[i][j]=entry();
}
static int32_t coordinate(void) {
    const uint32_t r=next();
    switch(r&7u) {
    case 0u: return (r&8u)?T3_PSX_UNIT_LIMIT:-T3_PSX_UNIT_LIMIT;
    case 1u: return (int32_t)((r>>8)%2000001u)-T3_PSX_UNIT_LIMIT;
    default: return (int32_t)((r>>8)%4001u)-2000;
    }
}
static int16_t angle(void) {
    static const uint16_t edge[8]={0u,0x8000u,0x7FFFu,0xFFFFu,0x0400u,0x0C00u,0x0007u,0xFFF8u};
    const uint32_t r=next();
    return (int16_t)((r&3u)?r>>16:edge[(r>>2)&7u]);
}
void t3_kernel_verify_fuzz(void) {
    /* On the boot stack: neither Work RAM has room for static buffers. */
    t3_psx_part_t parts[T3_PSX_DRAW_PARTS];
    t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS];
    t3_psx_joint_t out[T3_PSX_DRAW_PARTS];
    t3_psx_matrix_t a,b,product;
    for(uint32_t n=0;n<T3_KERNEL_VERIFY_PRODUCTS;++n) {
        matrix(&a);matrix(&b);
        switch(n&7u) {
        case 0u: (void)t3_psx_mul_rot(&a,&b,&a);break;
        case 1u: (void)t3_psx_mul_rot(&a,&b,&b);break;
        case 2u: (void)t3_psx_mul_rot(&a,&a,&product);break;
        default: (void)t3_psx_mul_rot(&a,&b,&product);break;
        }
    }
    for(uint32_t n=0;n<T3_KERNEL_VERIFY_COMPOSES;++n) {
        t3_psx_joint_t root;
        uint32_t mask=0u;
        for(unsigned i=0;i<T3_PSX_DRAW_PARTS;++i) {
            parts[i].parent=(int8_t)(i==0u?-1:(int)(next()%(i+1u))-1);
            parts[i].slot=(uint8_t)((next()&3u)?next()%18u:next()%22u);
            parts[i].offset=(t3_vec3i_t){coordinate(),coordinate(),coordinate()};
        }
        for(unsigned i=0;i<T3_PSX_ROTATION_SLOTS;++i)matrix(&slots[i]);
        __builtin_memset(&root,0,sizeof root);
        matrix(&root.rotation);
        root.origin=(t3_vec3i_t){coordinate(),coordinate(),coordinate()};
        t3_psx_pose_topology_reset();
        (void)t3_psx_compose_parts(parts,slots,(next()&1u)?0x3FFFFu:next()&0x3FFFFu,&root,out,&mask);
    }
    /* FK over the game's own trig table (the kernel's precondition) and any angles. */
    {
        const t3_psx_trig_t trig={t3_local_trig_blob,T3_LOCAL_TRIG_BYTES};
        int16_t pose[T3_PSX_POSE_CHANNELS];
        for(uint32_t n=0;n<T3_KERNEL_VERIFY_FKS;++n) {
            uint32_t mask=0u;
            for(unsigned i=0;i<T3_PSX_POSE_CHANNELS;++i)pose[i]=angle();
            (void)t3_psx_pose_fk(pose,&trig,slots,&mask);
        }
    }
}
#endif
