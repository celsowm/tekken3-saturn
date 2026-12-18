#ifndef T3_SATURN_BACKUP_COPY_H
#define T3_SATURN_BACKUP_COPY_H
#include "saturn/core.h"
#include "saturn/save.h"
/* BACKUP MEMORY page: every Tekken 3 record ("T3..." in the BIOS directory) copied from one device to the other, the
 * Saturn's equivalent of the original's memory card SAVE and LOAD. `copied` receives how many records moved.
 * SAT_ERR_NOT_CONNECTED: no cartridge; SAT_ERR_NOT_FOUND: nothing of ours on the source. */
sat_result_t t3_backup_copy(sat_save_device_t from,sat_save_device_t to,void* workspace,unsigned bytes,unsigned* copied);
#endif
