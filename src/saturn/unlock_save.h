#ifndef T3_SATURN_UNLOCK_SAVE_H
#define T3_SATURN_UNLOCK_SAVE_H
#include "unlocks.h"
#include "saturn/core.h"
#include "saturn/save.h"
/* The unlocked characters and the arcade statistics in the internal backup, as ball_save.h: only our own record is
 * read or replaced, and the Boot ROM's backup library runs from `workspace`. A missing record gives a fresh start
 * (`out` initialised); a damaged one is refused and `out` keeps the fresh start too. */
sat_result_t t3_unlock_save_load(t3_unlocks_t* out,void* workspace,unsigned bytes);
sat_result_t t3_unlock_save_store(const t3_unlocks_t* in,void* workspace,unsigned bytes);
#endif
