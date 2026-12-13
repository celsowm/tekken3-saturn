#ifndef T3_SATURN_OPTIONS_SAVE_H
#define T3_SATURN_OPTIONS_SAVE_H
#include "game_options.h"
#include "saturn/core.h"
/* GAME OPTION in the internal backup, as unlock_save.h: only our own record is read or replaced, and the Boot ROM's
 * backup library runs from `workspace`. A missing record, or a damaged one, gives the defaults. */
sat_result_t t3_options_save_load(t3_game_options_t* out,void* workspace,unsigned bytes);
sat_result_t t3_options_save_store(const t3_game_options_t* in,void* workspace,unsigned bytes);
#endif
