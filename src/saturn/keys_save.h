#ifndef T3_SATURN_KEYS_SAVE_H
#define T3_SATURN_KEYS_SAVE_H
#include "key_config.h"
#include "saturn/core.h"
/* KEY CONFIGURATION in the internal backup, as options_save.h: only our own record is read or replaced, and the Boot ROM's
 * backup library runs from `workspace`. A missing record, or a damaged one, gives the default layout. */
sat_result_t t3_keys_save_load(t3_key_config_t* out,void* workspace,unsigned bytes);
sat_result_t t3_keys_save_store(const t3_key_config_t* in,void* workspace,unsigned bytes);
#endif
