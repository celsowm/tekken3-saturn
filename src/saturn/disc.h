#ifndef T3_SATURN_DISC_H
#define T3_SATURN_DISC_H
#include "saturn/cdfs.h"
#include "saturn/cd_block.h"

/* One CD block and ISO volume mounted on first use and shared by every
 * boot-time loader. Not reentrant; call only from the Master during boot. */
sat_result_t t3_disc_volume(sat_cdfs_volume_t** out_volume);
sat_result_t t3_disc_block(sat_cd_block_t** out_block);

/* MENU.BIN caches the root sectors for repeated asset lookups. */
sat_result_t t3_menu_cache_directory(void);
sat_result_t t3_menu_lookup(const char* name,sat_cdfs_file_t* file);

#endif
