/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * Adapted from the pinned Tekken3Remake attachment dynamics (FUN_80037F10,
 * FUN_80038684, FUN_800388C0; docs/research/formats/animation.md, Costume
 * attachments). Changes: C with caller-owned tables; the square root is an
 * integer root rather than the original's table. See NOTICE.md. */
#include "psx_attachment.h"
#include <string.h>

enum { SLOT_NO_YAW_0=0x0E,SLOT_NO_YAW_PARTS=0x0F,SLOT_NO_YAW_2=0x1B,SLOT_FLIP=0x26,SLOT_CLAMP_A=0x1A,
       SLOT_CLAMP_B0=0x24,SLOT_CLAMP_B1=0x29,WEIGHT_ONE=0x100,MODE_TARGET=1,
       REC_LIMIT=0,REC_INERTIA=2,REC_GRAVITY=3,REC_LENGTH=4,REC_BALANCE=5,REC_MODE=6};

static int32_t w32(int64_t v) {return (int32_t)(uint32_t)(uint64_t)v;}
static int16_t s16(int32_t v) {return (int16_t)(uint16_t)(uint32_t)v;}
static int32_t asr(int32_t v,unsigned n) {return v>=0?(int32_t)((uint32_t)v>>n):~(int32_t)(~(uint32_t)v>>n);}
/* floor(sqrt(a)): the original's table gives the same to within a unit. */
static int32_t root(int32_t a) {
    uint32_t n,bit=1u<<30,r=0;
    if(a<=0)return 0;
    n=(uint32_t)a;
    while(bit>n)bit>>=2;
    while(bit) {
        if(n>=r+bit){n-=r+bit;r=(r>>1)+bit;}else r>>=1;
        bit>>=2;
    }
    return (int32_t)r;
}
/* libgte ratan2(y,x): the angle of (x,y) in 4096 units, the octant table being
 * the ground blob's atan bytes plus half the index. */
static int32_t ratan2(const t3_psx_ground_tables_t* g,int32_t y,int32_t x) {
    const int neg_x=x<0,neg_y=y<0;
    uint32_t a=(uint32_t)(neg_x?-x:x),b=(uint32_t)(neg_y?-y:y);
    int32_t v;
    if(!a && !b)return 0;
    if(b<a) {
        const uint32_t t=(b&0x7FE00000u)==0?(b<<10)/a:b/(a>>10);
        v=(int32_t)(uint16_t)(g->atan[t]+(t>>1));
    } else {
        const uint32_t t=(a&0x7FE00000u)==0?(a<<10)/b:a/(b>>10);
        v=0x400-(int32_t)(uint16_t)(g->atan[t]+(t>>1));
    }
    if(neg_x)v=0x800-v;
    if(neg_y)v=-v;
    return v;
}
/* GTE rotation times a 16-bit vector, and times a 32-bit one (ApplyMatrixLV). */
static void apply(const t3_psx_matrix_t* m,int32_t x,int32_t y,int32_t z,int32_t out[3]) {
    const int32_t v[3]={s16(x),s16(y),s16(z)};
    for(unsigned r=0;r<3;++r)out[r]=t3_psx_dot12(m->m[r],v);
}
static void apply_lv(const t3_psx_matrix_t* m,const int32_t v[3],int32_t out[3]) {
    int32_t hi[3],lo[3];
    for(unsigned k=0;k<3;++k) {
        const int32_t c=w32(v[k]);
        if(c>=0){hi[k]=c>>15;lo[k]=c&0x7FFF;}
        else{hi[k]=-((-c)>>15);lo[k]=-((-c)&0x7FFF);}
    }
    for(unsigned r=0;r<3;++r) {
        const int32_t h=m->m[r][0]*hi[0]+m->m[r][1]*hi[1]+m->m[r][2]*hi[2];
        const int32_t l=asr(m->m[r][0]*lo[0]+m->m[r][1]*lo[1]+m->m[r][2]*lo[2],12);
        out[r]=w32((int64_t)l+((int64_t)h<<3));
    }
}
static void transpose(const t3_psx_matrix_t* m,t3_psx_matrix_t* out) {
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)out->m[r][c]=m->m[c][r];
}
void t3_psx_attachment_reset(t3_psx_attachment_state_t* state) {memset(state,0,sizeof *state);}

int t3_psx_attachment_update(const t3_psx_attachment_data_t* data,t3_psx_attachment_state_t* st,
                             unsigned i,const int16_t rest[3],const t3_psx_joint_t* parent,
                             const t3_psx_joint_t* previous,const int32_t offset[3],
                             const t3_psx_attachment_tables_t* tb,t3_psx_matrix_t* out) {
    const int16_t* p;
    const int8_t* lim;
    t3_psx_matrix_t r0,world_rest,to_rest,turn;
    int32_t tip[3],pivot[3],d[3],dir[3],down[3]={0,0,0},mix[3],local[3];
    int32_t yaw,pitch,flat,hi,lo;
    int gravity_on=1;
    if(!data || !st || !rest || !parent || !previous || !offset || !tb || !out || i>=T3_PSX_ATTACHMENTS ||
       !tb->trig || !tb->ground || !tb->rsqrt)return 0;
    /* Not ported: the attachments aimed at another joint (mode 1), the flipping slot 0x26 and the
     * first attachment of slots 0x24/0x29 (they lean); the first two of slots 0x20/0x21 never move. */
    if(!(data->mask&(1u<<i)) || data->slot==SLOT_FLIP || ((data->slot==0x20 || data->slot==0x21) && i<2u) ||
       data->record[i][REC_MODE]==MODE_TARGET ||
       ((data->slot==SLOT_CLAMP_B0 || data->slot==SLOT_CLAMP_B1) && i==0))return 0;
    p=data->record[i];
    if(!t3_psx_euler_matrix(rest[0],rest[1],rest[2],tb->trig,&r0))return 0;
    if(!st->started[i]) {
        st->started[i]=1;
        memcpy(out,&r0,sizeof *out);return 1;
    }
    t3_psx_mul_rot(&parent->rotation,&r0,&world_rest);
    transpose(&world_rest,&to_rest);
    apply(&previous->rotation,p[REC_LENGTH],0,0,tip);
    tip[0]+=previous->origin.x;tip[1]+=previous->origin.y;tip[2]+=previous->origin.z;
    apply(&parent->rotation,offset[0],offset[1],offset[2],pivot);
    pivot[0]+=parent->origin.x;pivot[1]+=parent->origin.y;pivot[2]+=parent->origin.z;
    if(tip[1]>=0){gravity_on=0;tip[1]=0;}
    for(unsigned k=0;k<3;++k)d[k]=tip[k]-pivot[k];
    apply_lv(&to_rest,d,local);
    if(!t3_psx_vector_normal(local,tb->rsqrt,dir))return 0;
    if(gravity_on) {
        const int32_t side=s16(p[REC_BALANCE]>>4);
        apply(&to_rest,side,s16((WEIGHT_ONE-p[REC_BALANCE])*0x10),side,down);
    }
    for(unsigned k=0;k<3;++k) {
        const int32_t v=dir[k]*p[REC_INERTIA]+down[k]*p[REC_GRAVITY];
        mix[k]=asr(v<0?v+0xFF:v,8);
    }
    mix[0]+=(WEIGHT_ONE-(p[REC_INERTIA]+p[REC_GRAVITY]))*0x10;
    lim=data->limit[(unsigned)p[REC_LIMIT]<T3_PSX_ATTACHMENT_LIMITS?(unsigned)p[REC_LIMIT]:0u];
    flat=root(mix[0]*mix[0]+mix[2]*mix[2]);
    yaw=ratan2(tb->ground,lim[0]*mix[2],lim[1]*mix[0])*lim[4]*16;
    pitch=ratan2(tb->ground,lim[2]*mix[1],lim[3]*flat)*lim[5]*16;
    if(data->slot==SLOT_NO_YAW_0 && i==0)yaw=0;
    if(data->slot==SLOT_NO_YAW_PARTS && (i==1 || i==2))yaw=0;
    if(data->slot==SLOT_NO_YAW_2 && i==2)yaw=0;
    if(data->slot==SLOT_CLAMP_B0 || data->slot==SLOT_CLAMP_B1 || data->slot==SLOT_CLAMP_A) {
        const unsigned at=data->slot==SLOT_CLAMP_A?0u:2u;
        hi=data->clamp[at];lo=data->clamp[at+1u];
        if(yaw>hi)yaw=hi;else if(yaw<lo)yaw=lo;
        if(pitch>hi)pitch=hi;else if(pitch<lo)pitch=lo;
    }
    if(!t3_psx_euler_matrix(0,(int16_t)yaw,(int16_t)pitch,tb->trig,&turn))return 0;
    t3_psx_mul_rot(&r0,&turn,out);
    return 1;
}
