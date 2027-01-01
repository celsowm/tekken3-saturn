#include "disc.h"
#include "saturn/cd_block.h"

/* Sound commands occupy the last Low WRAM margin. The mount record is
 * master-only and fits High WRAM after pruning unreachable sound scripts;
 * retain the linker's full 16 KiB stack reservation. */
static sat_cdfs_volume_t g_volume;
/* sat_exec stages the next program in Work RAM Low, so the volume, device and
 * CD block it reads through must live elsewhere. */
static sat_cd_block_t g_cd;
static sat_cd_device_t g_device;
static uint8_t g_mounted;

sat_result_t t3_disc_volume(sat_cdfs_volume_t** out_volume) {
    sat_result_t st;
    if(!out_volume)return SAT_ERR_INVALID_ARG;
    if(!g_mounted) {
        if((st=sat_cd_block_init(&g_cd,SAT_CD_BLOCK_DEFAULT_TIMEOUT))!=SAT_OK)return st;
        if((st=sat_cd_block_bind_device(&g_cd,&g_device,0))!=SAT_OK)return st;
        if((st=sat_cdfs_mount(&g_volume,&g_device))!=SAT_OK)return st;
        g_mounted=1;
    }
    *out_volume=&g_volume;
    return SAT_OK;
}

sat_result_t t3_disc_block(sat_cd_block_t** out_block) {
    sat_cdfs_volume_t* volume;
    if(!out_block)return SAT_ERR_INVALID_ARG;
    SAT_TRY(t3_disc_volume(&volume));
    *out_block=&g_cd;
    return SAT_OK;
}

/* The menu reads dozens of files. Keep the ISO directory in RAM and let
 * LibSaturn parse it as usual. The original device stays bound for sat_exec. */
static uint32_t g_directory[12u*SAT_CD_SECTOR_BYTES/4u];
static sat_cdfs_volume_t g_menu_volume;
static sat_cd_device_t g_menu_device;

static sat_result_t read_directory(void* context,uint32_t lba,uint32_t count,void* out) {
    const sat_cdfs_file_t* root=context;
    const uint32_t offset=lba-root->extent_lba;
    const uint32_t sectors=(root->size+SAT_CD_SECTOR_BYTES-1u)/SAT_CD_SECTOR_BYTES;
    if(offset>=sectors || count>sectors-offset)return sat_cd_read_sectors(&g_device,lba,count,out);
    __builtin_memcpy(out,(const uint8_t*)g_directory+offset*SAT_CD_SECTOR_BYTES,count*SAT_CD_SECTOR_BYTES);
    return SAT_OK;
}

sat_result_t t3_menu_cache_directory(void) {
    const uint32_t bytes=g_volume.root.size;
    if(!bytes || bytes>sizeof g_directory)return SAT_OK;
    const uint32_t sectors=(bytes+SAT_CD_SECTOR_BYTES-1u)/SAT_CD_SECTOR_BYTES;
    SAT_TRY(sat_cd_read_sectors(&g_device,g_volume.root.extent_lba,sectors,g_directory));
    SAT_TRY(sat_cd_device_init(&g_menu_device,read_directory,&g_volume.root,g_device.sector_count));
    g_menu_volume=g_volume;
    g_menu_volume.device=&g_menu_device;
    return SAT_OK;
}

sat_result_t t3_menu_lookup(const char* name,sat_cdfs_file_t* file) {
    return sat_cdfs_lookup(g_menu_volume.mounted?&g_menu_volume:&g_volume,name,file);
}
