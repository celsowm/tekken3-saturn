#ifndef T3_POSE_HELPER_H
#define T3_POSE_HELPER_H
#include "psx_local_pose.h"

/* The Master computes the second fighter's local pose while the Slave's
 * simulation tick places and composes the first (psx_match.c post_pose).
 * The Slave posts through t3_pose_helper (config->pose_helper); the Master
 * calls t3_pose_helper_serve while it waits for the Slave. A job the Master
 * does not take in time is computed by the Slave: same result either way. */
extern const t3_psx_pose_helper_t t3_pose_helper;
/* Master only. Returns 1 when it computed a job. */
int t3_pose_helper_serve(void);
/* Jobs the Master computed / the Slave computed itself, since start. */
void t3_pose_helper_counts(uint32_t* helped,uint32_t* declined);
/* Diagnostics: the Master's frame phase, and the jobs the Slave computed itself in each. */
void t3_pose_helper_phase(unsigned tag);
uint32_t t3_pose_helper_declined_in(unsigned tag);
#endif
