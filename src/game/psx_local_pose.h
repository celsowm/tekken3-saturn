#ifndef T3_PSX_LOCAL_POSE_H
#define T3_PSX_LOCAL_POSE_H
#include "psx_ik.h"
#include "psx_blend_math.h"

/* Field order packs the small key bytes into the padding after slots. */
typedef struct {
    int16_t pose[T3_PSX_POSE_CHANNELS];
    t3_psx_matrix_t slots[T3_PSX_ROTATION_SLOTS];
    uint8_t frame,frames;
    const uint8_t* stream; /* the stream's first key; NULL means empty */
    uint32_t fk_mask,mask;
    int16_t root_xx;
    uint8_t recent; /* a set's first way records the way used last */
} t3_psx_local_pose_entry_t;
/* Knot cursors for the streams sampled most recently: both fighters' moves
 * and a blend source. */
enum { T3_PSX_LOCAL_POSE_CURSORS=4 };
typedef struct {
    const uint8_t *fk_trig,*ik_trig,*ik_blob,*spline;
    size_t fk_size,ik_trig_size,ik_size,spline_size;
    t3_psx_local_pose_entry_t* entries;
    unsigned capacity,sets,ways,set_mask;
    uint32_t hits,misses,evictions;
    uint32_t cursor_used[T3_PSX_LOCAL_POSE_CURSORS],cursor_clock;
    t3_motion_cursor_t cursor[T3_PSX_LOCAL_POSE_CURSORS];
} t3_psx_local_pose_cache_t;

/* Derived, caller-owned data outside the match transaction: one stream
 * frame's sampled pose and its raw local FK/IK result. Blend, tracking,
 * placement and contacts stay live. Bank and table bytes must stay immutable.
 * Initialize before first use and again after editing/reloading bytes at the
 * same address; table pointer/size changes invalidate automatically.
 * An even capacity of two or more is two-way set-associative, with
 * consecutive frames of a stream in consecutive sets. A miss samples with a
 * knot cursor (t3_motion_sample_cursor) of the same stream, or the least
 * recently used one. No allocation or threading. A NULL cache computes the
 * same operation without retaining it. */
void t3_psx_local_pose_cache_init(t3_psx_local_pose_cache_t* cache,
    t3_psx_local_pose_entry_t* entries,unsigned capacity);
/* Sample the stream at frame (clamped to N-1), then FK and IK. Returns 1, or
 * 0 with the outputs unchanged when sampling or the solver fails. */
int t3_psx_local_pose(const t3_motion_stream_t* stream,unsigned frame,
    const t3_motion_tables_t* spline,
    const t3_psx_trig_t* fk_trig,const t3_psx_ik_tables_t* ik,
    t3_psx_local_pose_cache_t* cache,int16_t pose[T3_PSX_POSE_CHANNELS],
    t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS],
    uint32_t* fk_mask,uint32_t* mask,int16_t* root_xx);
/* The same result without a cache: what a miss computes, with the caller's
 * knot cursor (or NULL), which only shortens the walk. Touches nothing else,
 * so another processor can run it on its own cursor. */
int t3_psx_local_pose_direct(const t3_motion_stream_t* stream,unsigned frame,
    const t3_motion_tables_t* spline,
    const t3_psx_trig_t* fk_trig,const t3_psx_ik_tables_t* ik,
    t3_motion_cursor_t* cursor,int16_t pose[T3_PSX_POSE_CHANNELS],
    t3_psx_matrix_t out[T3_PSX_ROTATION_SLOTS],
    uint32_t* fk_mask,uint32_t* mask,int16_t* root_xx);

/* One fighter's local pose computed by a helper (the other SH-2) while the
 * simulation places and composes the other fighter. post hands over the job
 * (the stream is copied: it must not be read later); collect returns 1 with
 * the result, 0 when the helper did not take the job (the caller computes it
 * itself), or -1 when the helper failed. The result is the same either way. */
typedef struct {
    const t3_motion_stream_t* stream;
    unsigned frame;
    const t3_motion_tables_t* spline;
    const t3_psx_trig_t* trig;
    const t3_psx_ik_tables_t* ik;
} t3_psx_pose_job_t;
/* The fighter's placement once the simulation has placed it (compose's world
 * root, limbs and blend inputs). With it the helper also places the pose. */
typedef struct {
    const t3_psx_rsqrt_t* rsqrt; /* NULL: no blend */
    t3_vec3i_t anchor,origin;
    uint16_t facing,heading,scale_percent;
    int16_t blend_weight;
    uint8_t limbs_valid,blend_mode;
} t3_psx_pose_place_t;
typedef struct {
    int16_t pose[T3_PSX_POSE_CHANNELS];
    int16_t root_xx;
    uint32_t fk_mask,mask;
    uint32_t placed; /* root is set and complete holds the limbs and the blend */
    t3_psx_joint_t root;
    t3_psx_matrix_t complete[T3_PSX_ROTATION_SLOTS];
} t3_psx_pose_result_t;
/* place hands over the placement of the posted job's fighter, before collect.
 * The helper uses it only when it gets it in time; placed says so. */
typedef struct {
    void (*post)(void* user,const t3_psx_pose_job_t* job);
    int (*collect)(void* user,t3_psx_pose_result_t* out);
    void (*place)(void* user,const t3_psx_pose_place_t* place,const t3_psx_matrix_t limbs[8],
                  const t3_psx_matrix_t delta[17]);
    void* user;
} t3_psx_pose_helper_t;
/* Compose's step after the local pose: the world root, the previous frame's
 * limb for each short or singular one (limbs), then the blend (when rsqrt, by
 * delta). Returns 1, or 0 when it fails. The caller keeps limbs and the
 * blend's previous slots. */
int t3_psx_pose_place(const t3_psx_pose_place_t* place,const t3_psx_matrix_t limbs[8],
    const t3_psx_matrix_t delta[17],const int16_t pose[T3_PSX_POSE_CHANNELS],
    const t3_psx_trig_t* trig,t3_psx_joint_t* root,
    t3_psx_matrix_t complete[T3_PSX_ROTATION_SLOTS],uint32_t* mask);
extern const uint8_t t3_psx_limb_slots[8];
#endif
