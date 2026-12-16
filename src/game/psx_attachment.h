/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * Adapted from the pinned Tekken3Remake attachment dynamics (FUN_80037F10,
 * docs/research/formats/animation.md, Costume attachments). See NOTICE.md. */
#ifndef T3_PSX_ATTACHMENT_H
#define T3_PSX_ATTACHMENT_H
#include "psx_blend_math.h"
#include "psx_ground.h"

enum { T3_PSX_ATTACHMENTS=4, T3_PSX_ATTACHMENT_FIRST=18, T3_PSX_ATTACHMENT_RECORD=12,
       T3_PSX_ATTACHMENT_LIMITS=10 };
/* One character's data, as the fighter pack stores it (big endian, 168 bytes):
 * its costume slot, a bit per attachment that has a dynamics record, the
 * records, the signs of the ten limit records and the two clamp pairs. */
typedef struct {
    uint8_t slot,mask;
    int16_t record[T3_PSX_ATTACHMENTS][T3_PSX_ATTACHMENT_RECORD];
    int8_t limit[T3_PSX_ATTACHMENT_LIMITS][6];
    uint8_t pad[2];
    int16_t clamp[4];
} t3_psx_attachment_data_t;
/* What the dynamics keep from one image to the next, per fighter. */
typedef struct {
    uint8_t started[T3_PSX_ATTACHMENTS];
} t3_psx_attachment_state_t;
typedef struct {
    const t3_psx_trig_t* trig;
    const t3_psx_ground_tables_t* ground; /* the atan table */
    const t3_psx_rsqrt_t* rsqrt;
} t3_psx_attachment_tables_t;

void t3_psx_attachment_reset(t3_psx_attachment_state_t* state);
/* The local rotation of attachment `i` (0..3) this image into `out`. `parent`
 * is its parent joint (this image), `previous` its own joint on the previous
 * image and `offset` its local translation. Returns 0, leaving `out`, when the
 * attachment keeps its rest rotation: it has no record, or it is one of the
 * cases not ported (aimed at another joint, slots 0x26, and the first
 * attachment of slots 0x24 and 0x29). */
int t3_psx_attachment_update(const t3_psx_attachment_data_t* data,t3_psx_attachment_state_t* state,
                             unsigned i,const int16_t rest[3],const t3_psx_joint_t* parent,
                             const t3_psx_joint_t* previous,const int32_t offset[3],
                             const t3_psx_attachment_tables_t* tables,t3_psx_matrix_t* out);
#endif
