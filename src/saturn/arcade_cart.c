#include "arcade_cart.h"
#include "disc.h"
#include "saturn/cdfs.h"
#include "saturn/cd_block.h"
#include "saturn/saturn.h"
#include "saturn/vdp2.h"
#include "saturn/vdp2_layers.h"
#include "stage_format.h"
#include <stddef.h>

enum {
    CART_BASE=0x22400000u,
    CART_BYTES=4u*1024u*1024u,
    CART_HEADER_BYTES=2048u,
    CART_ENTRY_BYTES=16u,
    CART_ENTRIES_AT=0x20u,
    CART_MAX_STAGES=13u,
    CART_MASK_AT=0x18u,
    CART_MAGIC=0x54335331u /* 'T3S1' */
};
volatile uint32_t g_t3_arcade_cart_status,g_t3_arcade_cart_timing;
volatile uint32_t g_t3_arcade_cart_saroo,g_t3_arcade_cart_reads,g_t3_arcade_cart_stage_mask;
static uint8_t g_ready;
static uint32_t g_offset[CART_MAX_STAGES],g_size[CART_MAX_STAGES];

static uint32_t cart_read32(uint32_t offset) {
    return *(volatile const uint32_t*)(CART_BASE+offset);
}
static void cart_write32(uint32_t offset,uint32_t value) {
    *(volatile uint32_t*)(CART_BASE+offset)=value;
}
static uint8_t cart_probe_id(void) {
    return *(volatile const uint8_t*)0x24FFFFFFu;
}
static void cart_delay(void) {
    for(volatile uint32_t i=0;i<2000u;++i){}
}

/* A small read/write pattern test at the far end of the cart (away from the header). */
static int cart_pattern_test(void) {
    static const uint32_t offsets[4]={CART_BYTES-4096u,CART_BYTES-2052u,CART_BYTES-2048u,CART_BYTES-4u};
    uint32_t saved[4];
    for(unsigned i=0;i<4u;++i)saved[i]=cart_read32(offsets[i]);
    for(unsigned pass=0;pass<2u;++pass) {
        const uint32_t pattern=pass?0xA5A5A5A5u:0x5A5A5A5Au;
        for(unsigned i=0;i<4u;++i)cart_write32(offsets[i],pattern^(uint32_t)(i*0x11111111u));
        for(unsigned i=0;i<4u;++i)
            if(cart_read32(offsets[i])!=(pattern^(uint32_t)(i*0x11111111u))) {
                for(unsigned j=0;j<4u;++j)cart_write32(offsets[j],saved[j]);
                return 0;
            }
    }
    for(unsigned i=0;i<4u;++i)cart_write32(offsets[i],saved[i]);
    return 1;
}

/* TTT-style cart setup: SAROO is detected by its "SR" signature and gets its SS_CTRL
 * mapping plus its A-Bus timings first; an ordinary 4 MiB cart uses the official timing. */
int t3_arcade_cart_probe(void) {
    const int saro=(*(volatile const uint16_t*)0x25807000u)==0x5253u;
    g_t3_arcade_cart_saroo=(uint32_t)saro;
    if(saro) {
        volatile uint16_t* ctrl=(volatile uint16_t*)0x25897004u;
        *ctrl=(uint16_t)(*ctrl|0x3000u);
    }
    if(!saro && cart_probe_id()!=0x5Cu) {
        g_t3_arcade_cart_status=cart_probe_id()==0x5Au?5u:3u;
        return 0;
    }
    uint32_t timings[3];
    unsigned count=0;
    if(saro) {
        timings[count++]=0x34403440u;
        timings[count++]=0x38803880u;
        timings[count++]=0x23301FF0u;
    } else {
        timings[count++]=0x23301FF0u;
    }
    for(unsigned i=0;i<count;++i) {
        g_t3_arcade_cart_timing=timings[i];
        *(volatile uint16_t*)0x257EFFFEu=1u;
        *(volatile uint32_t*)0x25FE00B0u=timings[i];
        *(volatile uint32_t*)0x25FE00B8u=0x13u;
        cart_delay();
        if(cart_probe_id()!=0x5Cu)continue;
        if(!cart_pattern_test())continue;
        return 1;
    }
    g_t3_arcade_cart_status=6u;
    return 0;
}

static sat_result_t show_cart_warning(void) {
    sat_cdfs_volume_t* volume;
    sat_cdfs_file_t file;
    uint16_t rows[512u*2u];
    SAT_TRY(t3_disc_volume(&volume));
    SAT_TRY(sat_cdfs_lookup(volume,"GONCART.BIN",&file));
    if(file.size!=512u*224u*2u)return SAT_ERR_VERSION;
    for(uint32_t at=0;at<file.size;at+=sizeof rows) {
        uint32_t read=0;
        SAT_TRY(sat_cdfs_read_at(volume,&file,at,rows,sizeof rows,&read));
        if(read!=sizeof rows)return SAT_ERR_IO;
        SAT_TRY(sat_vdp2_vram_write_words(at/2u,rows,sizeof rows/2u));
    }
    sat_vdp2_layer_config_t layer;
    sat_vdp2_layer_config_default(SAT_VDP2_NBG0,&layer);
    layer.bitmap=1;
    layer.bitmap_size=SAT_VDP2_BITMAP_512X256;
    layer.color_mode=SAT_VDP2_COLOR_MODE_32768;
    layer.priority=7;
    layer.transparent=0;
    for(unsigned i=0;i<4;++i)layer.plane_address[i]=0;
    SAT_TRY(sat_vdp2_layer_configure(&layer));
    SAT_TRY(sat_vdp2_layer_set_enabled(SAT_VDP2_NBG0,1));
    return sat_vdp2_layers_commit();
}

_Noreturn void t3_arcade_cart_error(sat_hud_t* hud) {
    if(g_t3_arcade_cart_status!=4u && show_cart_warning()==SAT_OK) {
        for(;;)SAT_PANIC_IF_ERROR(sat_wait_vblank());
    }
    const char* detail="NO RAM CARTRIDGE DETECTED";
    if(g_t3_arcade_cart_status==5u)detail="1 MB CARTRIDGE DETECTED";
    if(g_t3_arcade_cart_status==6u)detail="CARTRIDGE MEMORY CHECK FAILED";
    if(g_t3_arcade_cart_status==4u)detail="STAGE DATA LOAD FAILED";
    SAT_PANIC_IF_ERROR(sat_set_clear_color(SAT_COLOR_BLACK));
    SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(SAT_COLOR_BLACK));
    for(;;) {
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
        SAT_PANIC_IF_ERROR(sat_begin_frame());
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(hud,"4 MB RAM CARTRIDGE REQUIRED",160,76));
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(hud,detail,160,104));
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(hud,"TURN OFF THE CONSOLE",160,148));
        SAT_PANIC_IF_ERROR(sat_end_frame());
    }
}

/* Only the directory is read at boot. Offset 0x18 is reserved on disc
 * and holds the resident stage mask in RAM. Match the build CRC as well
 * as the layout so a new bake cannot reuse the previous disc's slots. */
static sat_result_t mount_arena(const uint32_t* header,uint32_t available) {
    const uint32_t count=header[2],total=header[4];
    if(header[0]!=CART_MAGIC || header[1]!=1u || !count || count>CART_MAX_STAGES ||
       header[3]!=CART_HEADER_BYTES || total>available || header[6]!=0u)return SAT_ERR_VERSION;
    uint32_t mask=0u,end=CART_HEADER_BYTES;
    for(uint32_t i=0;i<count;++i) {
        const uint32_t* entry=header+(CART_ENTRIES_AT+i*CART_ENTRY_BYTES)/4u;
        const uint32_t stage=entry[0],offset=entry[1],size=entry[2];
        if(stage>=CART_MAX_STAGES || (mask&(1u<<stage)) || entry[3]!=0u ||
           offset!=end || size<T3_STAGE_CHARS_AT || size>T3_STAGE_CHARS_AT+T3_STAGE_MAX_CHARS*32u ||
           size%SAT_CD_SECTOR_BYTES || offset>total || size>total-offset)return SAT_ERR_VERSION;
        g_offset[stage]=offset;
        g_size[stage]=size;
        end=offset+size;
        mask|=1u<<stage;
    }
    if(end!=total)return SAT_ERR_VERSION;
    const uint32_t words=(CART_ENTRIES_AT+count*CART_ENTRY_BYTES)/4u;
    for(uint32_t i=0;i<words;++i) {
        if(i==CART_MASK_AT/4u || cart_read32(i*4u)==header[i])continue;
        cart_write32(0u,0u);
        for(uint32_t j=1;j<words;++j)cart_write32(j*4u,header[j]);
        cart_write32(0u,CART_MAGIC);
        break;
    }
    g_t3_arcade_cart_stage_mask=cart_read32(CART_MASK_AT)&mask;
    return SAT_OK;
}

static int stage_valid(unsigned stage) {
    const uint32_t offset=g_offset[stage],size=g_size[stage];
    const uint32_t chars=cart_read32(offset+4u*T3_STAGE_WORD_CHARS);
    const uint32_t x=cart_read32(offset+4u*T3_STAGE_WORD_FLOOR_TILE_UNITS);
    const uint32_t y=cart_read32(offset+4u*T3_STAGE_WORD_FLOOR_TILE_UNITS_Y);
    if(cart_read32(offset)!=T3_STAGE_MAGIC ||
       cart_read32(offset+4u*T3_STAGE_WORD_VERSION)!=T3_STAGE_ARCADE_VERSION ||
       cart_read32(offset+4u*T3_STAGE_WORD_NUMBER)!=stage ||
       cart_read32(offset+4u*T3_STAGE_WORD_SOURCE)!=T3_STAGE_SOURCE_ARCADE ||
       !chars || chars>T3_STAGE_MAX_CHARS ||
       size!=T3_STAGE_CHARS_AT+((chars*32u+T3_STAGE_HEAD_BYTES-1u)/T3_STAGE_HEAD_BYTES)*T3_STAGE_HEAD_BYTES ||
       !x || x>8192u || y>8192u ||
       cart_read32(offset+4u*T3_STAGE_WORD_COLUMN_OFFSET)>=T3_STAGE_PANO_COLUMNS)return 0;
    return 1;
}

/* Issue a single CD play for the whole stage. The drive can fill its
 * buffer while the SH-2 copies the previous batch to uncached cart RAM. */
static sat_result_t stream_stage(const sat_cdfs_file_t* file,unsigned stage,
                                 uint32_t* ring,uint32_t capacity) {
    sat_cd_block_t* block;
    uint32_t lba,left;
    const uint32_t sectors=capacity/SAT_CD_SECTOR_BYTES;
    uint32_t offset=g_offset[stage],cursor=0;
    SAT_TRY(t3_disc_block(&block));
    SAT_TRY(sat_cdfs_file_sectors(file,offset,g_size[stage],&lba,&left));
    SAT_TRY(sat_cd_stream_begin_ring(block,lba,left,ring,sectors));
    uint32_t last=sat_time_ms();
    while(left) {
        uint32_t remaining;
        SAT_TRY(sat_cd_stream_poll(block,sectors-cursor,&remaining));
        if(remaining==left) {
            if(sat_time_ms()-last<5000u)continue;
            (void)sat_cd_stream_abort(block);
            return SAT_ERR_TIMEOUT;
        }
        const uint32_t words=(left-remaining)*SAT_CD_SECTOR_BYTES/4u;
        const uint32_t* src=ring+cursor*SAT_CD_SECTOR_BYTES/4u;
        for(uint32_t i=0;i<words;++i)cart_write32(offset+i*4u,src[i]);
        offset+=words*4u;
        cursor+=left-remaining;
        if(cursor==sectors)cursor=0;
        left=remaining;
        last=sat_time_ms();
    }
    return SAT_OK;
}

static sat_result_t cache_stage(unsigned stage,void* scratch,uint32_t capacity) {
    sat_cdfs_volume_t* volume;
    sat_cdfs_file_t file;
    uint32_t read;
    if(!scratch || capacity<CART_HEADER_BYTES || ((uintptr_t)scratch&3u))return SAT_ERR_CAPACITY;
    SAT_TRY(t3_disc_volume(&volume));
    SAT_TRY(sat_cdfs_lookup(volume,"CART.BIN",&file));
    if(file.size<CART_HEADER_BYTES || file.size>CART_BYTES)return SAT_ERR_VERSION;
    SAT_TRY(sat_cdfs_read_at(volume,&file,0,scratch,CART_HEADER_BYTES,&read));
    if(read!=CART_HEADER_BYTES)return SAT_ERR_IO;
    SAT_TRY(mount_arena(scratch,file.size));
    if(!g_size[stage])return SAT_ERR_NOT_FOUND;
    const uint32_t bit=1u<<stage;
    if((g_t3_arcade_cart_stage_mask&bit) && stage_valid(stage)) {
        g_t3_arcade_cart_status=1u;
        return SAT_OK;
    }
    /* An interrupted transfer must never advertise a complete stage. */
    g_t3_arcade_cart_stage_mask&=~bit;
    cart_write32(CART_MASK_AT,g_t3_arcade_cart_stage_mask);
    SAT_TRY(stream_stage(&file,stage,scratch,capacity));
    if(!stage_valid(stage))return SAT_ERR_VERSION;
    g_t3_arcade_cart_stage_mask|=bit;
    cart_write32(CART_MASK_AT,g_t3_arcade_cart_stage_mask);
    g_t3_arcade_cart_status=2u;
    return SAT_OK;
}

sat_result_t t3_arcade_cart_prepare(unsigned stage,void* scratch,uint32_t capacity) {
    if(!t3_arcade_cart_probe())return SAT_ERR_NOT_CONNECTED;
    if(stage>=CART_MAX_STAGES)return SAT_OK;
    const sat_result_t st=cache_stage(stage,scratch,capacity);
    if(st!=SAT_OK)g_t3_arcade_cart_status=4u;
    g_ready=st==SAT_OK;
    return st;
}

sat_result_t t3_arcade_cart_stage_info(unsigned stage,uint32_t* offset,uint32_t* size) {
    if(!g_ready || stage>=CART_MAX_STAGES || !(g_t3_arcade_cart_stage_mask&(1u<<stage)))
        return SAT_ERR_NOT_FOUND;
    if(!offset || !size)return SAT_ERR_INVALID_ARG;
    *offset=g_offset[stage];*size=g_size[stage];
    return SAT_OK;
}

sat_result_t t3_arcade_cart_read(uint32_t offset,void* out,uint32_t bytes) {
    if(!g_ready || !out || offset>CART_BYTES || bytes>CART_BYTES-offset)return SAT_ERR_INVALID_ARG;
    uint8_t* destination=out;
    const volatile uint8_t* source=(const volatile uint8_t*)(CART_BASE+offset);
    if(((offset|(uint32_t)(uintptr_t)out|bytes)&3u)==0u) {
        volatile const uint32_t* s32=(volatile const uint32_t*)source;
        uint32_t* d32=(uint32_t*)out;
        for(uint32_t i=0;i<bytes/4u;++i)d32[i]=s32[i];
    } else {
        for(uint32_t i=0;i<bytes;++i)destination[i]=source[i];
    }
    ++g_t3_arcade_cart_reads;
    return SAT_OK;
}
