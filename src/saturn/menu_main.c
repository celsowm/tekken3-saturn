/* The title and character select program (MENU.BIN).
 *
 * It runs 640x448 double-density interlace, apart from the 320x224 fight, and
 * hands the fight its picks through sat_exec. Both screens are one 352x448
 * VDP2 bitmap shown at 2x width (scripts/pack_menu_art.py bakes the frame, logo
 * and face grid into it); only what moves is VDP1: text, cursors, the glow and
 * the two big portraits. Hi-res VDP1 draws palette codes of ONE CRAM bank, so
 * the codes are split: text and cursors 1-7, portrait slot A 8-127, slot B
 * 128-247, glow ramps 248-255.
 *
 * Flow, timings and layout follow Tekken3Remake docs/research/code/modes.md
 * (title sequence, main menu, character select) and tools/research/select_sim.py;
 * Copyright (c) 2026 n0madic, PolyForm Noncommercial 1.0.0; see NOTICE.md. */
#include <stdint.h>


#include "arcade_ladder.h"
#include "unlocks.h"
#include "unlock_save.h"
#include "options_save.h"
#include "game_options.h"
#include "key_config.h"
#include "keys_save.h"
#include "backup_copy.h"
#include "boot_arg.h"
#if defined(T3_BALL_PROGRAM)
#include "ball_flow.h"
#include "ball_save.h"
#endif
#if defined(T3_FORCE_PROGRAM)
#include "psx_force_handoff.h"
#include "force_save.h"
#endif
#include "disc.h"
#include "trace.h"
#include "menu_layout.h"
#include "run_rules.h"
#include "run_save.h"
#include "name_entry.h"
#include "stage_format.h"
#include "select_grid.h"
#include "team_fill.h"
#include "stage_cdda.h"
#include "team_data.h"
#include "team_met_save.h"
#if defined(T3_ARCADE_MUSIC_TEST)
#include "arcade_music.h"
#endif
#if defined(T3_ADX_MUSIC_TEST)
#include "adx_music.h"
#include "ima_meta.h"
#endif
#if defined(T3_VS_SCREEN)
#include "vs_screen.h"
#endif
#include "menu_text.h"
#include "saturn/app.h"
#include "saturn/dma.h"
#include "saturn/time.h"
#include "saturn/audio.h"
#include "saturn/color.h"
#include "saturn/exec.h"
#include "saturn/font.h"
#include "saturn/input.h"
#include "saturn/render3d.h"
#include "saturn/saturn.h"
#include "saturn/vdp1.h"
#include "saturn/vdp2.h"
#include "saturn/vdp2_color_offset.h"
#include "saturn/vdp2_layers.h"
#include "saturn/video.h"

const char* t3_fighter_name(unsigned id);

enum {
    SCREEN_W=704, DISPLAY_W=640, MENU_BG_ZOOM=0x20000*DISPLAY_W/SCREEN_W, SCREEN_H=448, BG_STRIDE=512, BG_BASE=0, BG_BANK=0, SPR_BANK=7,
    BG_HEADER=12+512, PORT_STRIDE=128, PORT_BYTES=PORT_STRIDE*MENU_PORT_H, PORT_PAL_WORDS=92,
    PORT_HEADER=4, PORT_FILE=PORT_HEADER+PORT_PAL_WORDS*2+PORT_BYTES, FIGHTERS=21, SILHOUETTE=21,
    FONT_SETS=3, TILE_BASE=0x40000, TILE_BANK=1,
    CODE_WHITE=1, CODE_GREY=2, CODE_GOLD=3, CODE_P1=4, CODE_P2=5, CODE_P1_HI=6, CODE_P2_HI=7,
    SLOT_A=8, SLOT_B=100, GLOW_P1=192, GLOW_P2=198, GLOW_BANDS=6, CODE_BLACK=204, CODE_BAR=205, CODE_BAR_EDGE=206,
    CODE_ARROW=207,
    ARG_DEBUG=1, ARG_PRACTICE=2, ARG_MUSIC_OFF=16, MODE_DEMO=100,
    FADE_FRAMES=32, SELECT_TIMER_UNIT=93, SELECT_FRAMES=20*SELECT_TIMER_UNIT,
    PORT_REST_FRAMES=4, PORT_FADE_FRAMES=16,
    LAYERS=SAT_VDP2_LAYER_NBG0|SAT_VDP2_LAYER_NBG1|SAT_VDP2_LAYER_SPRITE|SAT_VDP2_LAYER_BACK
};

static sat_cdfs_volume_t* g_volume;
/* The largest file read in one go: a backdrop. */
static uint8_t g_io[BG_HEADER+MENU_BG_W*512+16] __attribute__((aligned(4)));
static uint16_t g_pal[256];
static sat_ascii_font_t g_font[FONT_SETS];   /* white, grey, gold: the SDK font, for the plain pages */
static sat_vdp1_texture_t g_port_tex[2];
static void ball_small_draw(unsigned type,int x,int y);
static uint32_t g_save_workspace[SAT_SAVE_WORKSPACE_BYTES/4u];   /* the Boot ROM backup library's, for the Ball, Force and run records */
static unsigned g_select_ball=3;   /* the select screen of Tekken Ball: the ball type whose small ball turns between the slots, else 3 */
static uint16_t g_port_pal[2][PORT_PAL_WORDS];
/* Every portrait is read up front: the select music plays from the same disc, and a data read stops it. */
static uint8_t g_port_cache[SILHOUETTE+1][PORT_FILE] __attribute__((section(".wram_l"),aligned(4)));
static uint8_t g_arg[BOOT_ARG_BYTES]={PHASE_SELECT,0,1};
static t3_game_options_t g_options;   /* GAME OPTION: loaded from the backup, sent to each fight in g_arg */
static t3_key_config_t g_keys_cfg;    /* KEY CONFIGURATION: the same */
/* The player's costume: g_arg holds bare ids, and start_program adds the costumes (boot_arg.h). */
static uint8_t g_costume;
/* The unlocked characters and the arcade statistics (unlocks.h), read from the internal backup at start-up. */
static t3_unlocks_t g_unlocks;
static void unlocks_store(void);
static uint8_t g_ball_played;   /* the first Tekken Ball game has been played: Gon can be met in arcade fights 5-8 */
static t3_team_handoff_t g_team_handoff;
static t3_survival_t g_survival;
static uint8_t g_survival_costume;
_Static_assert(BOOT_ARG_BYTES+sizeof(t3_survival_t)<=SAT_EXEC_ARG_MAX,"Survival state fits the sat_exec argument");

static void team_handoff_init(const t3_team_data_t* team) {
    g_team_handoff=(t3_team_handoff_t){0};
    g_team_handoff.size[0]=team->team_size[0];
    g_team_handoff.size[1]=team->team_size[1];
    g_team_handoff.human_mask=team->human_mask;
    g_team_handoff.health_side=255;
    for(unsigned s=0;s<2;++s)for(unsigned i=0;i<team->team_size[s];++i)
        g_team_handoff.key[s][i]=(uint8_t)((team->member[s][i]<<2)|team->costume[s][i]);
}

static unsigned w555(unsigned r,unsigned g,unsigned b) {return 0x8000u|r|(g<<5)|(b<<10);}

static sat_result_t read_file(const char* name,uint32_t offset,void* dst,uint32_t bytes) {
    sat_cdfs_file_t file;
    uint32_t read=0;
    SAT_TRY(t3_menu_lookup(name,&file));
    if(offset+bytes>file.size)return SAT_ERR_IO;
    SAT_TRY(sat_cdfs_read_at(g_volume,&file,offset,dst,bytes,&read));
    return read==bytes?SAT_OK:SAT_ERR_IO;
}

/* ---- video ---- */

static void sprite_palette(void) {
    __builtin_memset(g_pal,0,sizeof g_pal);
    g_pal[CODE_WHITE]=(uint16_t)w555(31,31,31);
    g_pal[CODE_GREY]=(uint16_t)w555(18,18,20);
    g_pal[CODE_GOLD]=(uint16_t)w555(31,26,6);
    g_pal[CODE_P1]=(uint16_t)w555(31,5,5);
    g_pal[CODE_P2]=(uint16_t)w555(6,14,31);
    g_pal[CODE_BLACK]=(uint16_t)w555(0,0,0);
    g_pal[CODE_BAR]=(uint16_t)w555(15,15,16);
    g_pal[CODE_BAR_EDGE]=(uint16_t)w555(6,6,7);
    g_pal[CODE_ARROW]=(uint16_t)w555(31,31,0);   /* Tekken Ball's type arrows: the original's 0xFFFF00 */
    g_pal[CODE_P1_HI]=(uint16_t)w555(31,22,18);
    g_pal[CODE_P2_HI]=(uint16_t)w555(20,26,31);
    for(unsigned i=0;i<4;++i) {
        g_pal[GLOW_P1+i]=(uint16_t)w555(1+i,2+2*i,5+4*i);
        g_pal[GLOW_P2+i]=(uint16_t)w555(5+4*i,2+2*i,1+i);
    }
}

static void fade(int level);
static sat_result_t backdrop_layer(void);

static void init_fonts(void) {
    static const uint8_t codes[FONT_SETS]={CODE_WHITE,CODE_GREY,CODE_GOLD};
    for(unsigned set=0;set<FONT_SETS;++set)
        for(unsigned glyph=0;glyph<SAT_ASCII_FONT_GLYPH_COUNT;++glyph) {
            uint8_t tall[16*16]={0};
            SAT_PANIC_IF_ERROR(sat_font_pack_8x8_glyph_indexed8(tall,16,16,0,0,
                sat_font_ascii_8x8_rows((char)(glyph+32u)),2));
            for(unsigned i=0;i<sizeof tall;++i)if(tall[i])tall[i]=codes[set];
            SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&g_font[set].glyphs[glyph],tall,16,16,g_pal,SPR_BANK));
        }
}

static void init_video(int only_vs) {
    sat_video_config_t video={DISPLAY_W,SCREEN_H,SAT_VIDEO_AUTO,0};
    sat_vdp2_layer_config_t layer;
    SAT_PANIC_IF_ERROR(sat_init(&video));
    /* The VDP1 framebuffer holds whatever the last program left until the first frame is drawn, and
     * loading the fonts takes seconds: show black, and send one empty frame to clear it. */
    SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_enable(LAYERS,SAT_VDP2_COLOR_OFFSET_A));
    fade(-255);
    (void)sat_vdp2_layers_commit();
    SAT_PANIC_IF_ERROR(sat_begin_frame());
    SAT_PANIC_IF_ERROR(sat_end_frame());
    /* A returning Survival run needs only the VS screen. */
    if(only_vs)return;
    sprite_palette();
    init_fonts();
    SAT_PANIC_IF_ERROR(sat_vdp2_palette_upload(g_pal,256,SPR_BANK*256));
    SAT_PANIC_IF_ERROR(sat_vdp2_sprite_palette_bank_set(SPR_BANK));
    for(unsigned side=0;side<2;++side) {
        uint32_t offset;
        SAT_PANIC_IF_ERROR(sat_vdp1_vram_reserve(PORT_BYTES,&offset));
        g_port_tex[side]=(sat_vdp1_texture_t){(uint16_t)(offset/8u),PORT_STRIDE,MENU_PORT_H,SPR_BANK,1,
                                              SAT_VDP1_TEXTURE_INDEXED8};
    }
    SAT_PANIC_IF_ERROR(backdrop_layer());
    /* The scrolling steel tiles behind the select's frame. */
    sat_vdp2_layer_config_default(SAT_VDP2_NBG1,&layer);
    layer.bitmap=1;
    layer.bitmap_size=SAT_VDP2_BITMAP_512X512;
    layer.color_mode=SAT_VDP2_COLOR_MODE_256;
    layer.palette=TILE_BANK;
    layer.priority=1;
    layer.transparent=0;
    for(unsigned i=0;i<4;++i)layer.plane_address[i]=TILE_BASE;
    SAT_PANIC_IF_ERROR(sat_vdp2_layer_configure(&layer));
    SAT_PANIC_IF_ERROR(sat_vdp2_layer_set_zoom(SAT_VDP2_NBG1,MENU_BG_ZOOM,0x10000u));
    SAT_PANIC_IF_ERROR(sat_vdp2_layer_set_enabled(SAT_VDP2_NBG1,0));
    SAT_PANIC_IF_ERROR(sat_vdp2_layer_set_scroll(SAT_VDP2_NBG0,0,0));
    SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(SAT_COLOR_BLACK));
    SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_enable(LAYERS,SAT_VDP2_COLOR_OFFSET_A));
}

/* NBG0: the baked 352 x 448 pictures, 352 columns over the 640 dots. */
static sat_result_t backdrop_layer(void) {
    sat_vdp2_layer_config_t layer;
    sat_vdp2_layer_config_default(SAT_VDP2_NBG0,&layer);
    layer.bitmap=1;
    layer.bitmap_size=SAT_VDP2_BITMAP_512X512;
    layer.color_mode=SAT_VDP2_COLOR_MODE_256;
    layer.palette=BG_BANK;
    layer.priority=2;
    layer.transparent=1;
    for(unsigned i=0;i<4;++i)layer.plane_address[i]=BG_BASE;
    SAT_TRY(sat_vdp2_layer_configure(&layer));
    SAT_TRY(sat_vdp2_layer_set_zoom(SAT_VDP2_NBG0,MENU_BG_ZOOM,0x10000u));
    return sat_vdp2_layer_set_scroll(SAT_VDP2_NBG0,0,0);
}

static void fade(int level) {
    const sat_vdp2_color_offset_t offset={(int16_t)level,(int16_t)level,(int16_t)level};
    (void)sat_vdp2_color_offset_set(SAT_VDP2_COLOR_OFFSET_A,&offset);
}

static void backdrop_show(int on) {(void)sat_vdp2_layer_set_enabled(SAT_VDP2_NBG0,(uint8_t)on);}

/* A baked picture ('T3BG0001' + 256 palette words + w*h codes) into a w-wide VDP2 bitmap of
 * `stride` x `rows` dots, padded with code 0 so a wrapped view never shows old VRAM. */
/* Set before the select's picture loads: a locked character has no cell, so its face and frame are cleared from the
 * bitmap (index 0 is transparent) and the steel tiles show there, as in the original. */
static const uint32_t* g_hide_locked;
static void clear_locked_cells(uint8_t* pixels,unsigned w,uint32_t unlocked);
static sat_result_t load_bitmap(const char* name,uint32_t base,unsigned bank,unsigned w,unsigned h,
                                unsigned rows) {
    uint16_t palette[256];
    static uint16_t row[BG_STRIDE/2];
    SAT_TRY(read_file(name,0,g_io,BG_HEADER+w*h));
    for(unsigned i=0;i<8;++i)if(g_io[i]!=(uint8_t)"T3BG0001"[i])return SAT_ERR_VERSION;
    __builtin_memcpy(palette,g_io+12,sizeof palette);
    if(g_hide_locked){clear_locked_cells(g_io+BG_HEADER,w,*g_hide_locked);g_hide_locked=0;}
    SAT_TRY(sat_vdp2_palette_upload(palette,256,(uint16_t)(bank*256u)));
    for(unsigned y=0;y<rows;++y) {
        __builtin_memset(row,0,sizeof row);
        if(y<h)__builtin_memcpy(row,g_io+BG_HEADER+y*w,w);
        SAT_TRY(sat_vdp2_vram_write_words((base+y*BG_STRIDE)/2u,row,BG_STRIDE/2u));
    }
    return SAT_OK;
}

static sat_result_t load_backdrop(const char* name) {
    return load_bitmap(name,BG_BASE,BG_BANK,MENU_BG_W,MENU_BG_H,BG_STRIDE);
}

/* ---- sounds ---- */

enum { SFX_MOVE, SFX_PICK, SFX_UPDOWN, SFX_CONFIRM, SFX_START, SFX_LINE, SFX_COUNT, SFX_HEAD=96 };
static sat_sound_t g_sfx[SFX_COUNT];
static sat_result_t cache_portraits(void);
static int g_sfx_ready;

/* Read back by scripts/measure_menu_sound_ram.py through the probe. Counts only; written by the menu. */
typedef struct {
    uint32_t magic, sfx_ready, sound_ram_used, sound_ram_capacity, sound_ram_high_water;
    uint32_t resident_sounds, resident_capacity, voice_capacity, active_voices_max, voice_steals, failed_plays;
    uint32_t frames, sfx_plays;
} menu_audio_diag_t;
volatile menu_audio_diag_t g_t3_menu_audio={.magic=0x4D415544u};

static void diag_audio(void) {
    sat_audio_stats_t st;
    if(sat_audio_get_stats(&st)!=SAT_OK)return;
    g_t3_menu_audio.sfx_ready=(uint32_t)g_sfx_ready;
    g_t3_menu_audio.sound_ram_used=st.sound_ram_used;g_t3_menu_audio.sound_ram_capacity=st.sound_ram_capacity;
    g_t3_menu_audio.sound_ram_high_water=st.sound_ram_high_water;
    g_t3_menu_audio.resident_sounds=st.resident_sounds;g_t3_menu_audio.resident_capacity=st.resident_sound_capacity;
    g_t3_menu_audio.voice_capacity=st.voice_capacity;
    if(st.active_voices>g_t3_menu_audio.active_voices_max)g_t3_menu_audio.active_voices_max=st.active_voices;
    g_t3_menu_audio.voice_steals=st.voice_steals;g_t3_menu_audio.failed_plays=st.failed_play_requests;
}

/* MENUSFX.BIN: the original menu sounds (scripts/extract_menu_sfx.py). Silent if they are absent. */
static void init_sfx(void) {
    uint8_t* const data=g_io;
    sat_cdfs_file_t file;
    if(t3_menu_lookup("MENUSFX.BIN",&file)!=SAT_OK || file.size>sizeof g_io)return;
    if(read_file("MENUSFX.BIN",0,data,file.size)!=SAT_OK || sat_audio_init()!=SAT_OK)return;
    for(unsigned i=0;i<SFX_COUNT;++i) {
        const uint32_t* row=(const uint32_t*)(data+12*i);       /* offset, samples, rate */
        const sat_sound_desc_t desc={data+SFX_HEAD+row[0],row[1],row[2],0,0,SAT_AUDIO_PCM_S8,0,0,0};
        if(sat_sound_create(&g_sfx[i],&desc)!=SAT_OK)return;
    }
    g_sfx_ready=1;
}

static void sfx(unsigned id) {
    const sat_sound_play_params_t params={SAT_AUDIO_VOLUME_MAX,SAT_AUDIO_PAN_CENTER,1u,0u,SAT_FX16_ONE,0u};
    if(g_sfx_ready){(void)sat_sound_play(g_sfx[id],&params,NULL);++g_t3_menu_audio.sfx_plays;}
}

/* ---- the fight ---- */

#if defined(T3_VS_SCREEN)
static void vs_compose(const uint8_t picks[2],t3_vs_kind_t kind,unsigned number) {
    /* The portrait cache has done its job once the fighters are chosen. */
    SAT_PANIC_IF_ERROR(t3_vs_screen_compose(g_port_cache,sizeof g_port_cache,picks,kind,number));
}
static void team_vs_overlay(void);
#endif

/* Under a faded-out screen: the VS screen goes up and stays up while 0.BIN is read. */
static void start_program(const char* program) {
    t3_game_options_pack(&g_options,g_arg+ARG_OPTIONS);   /* the fight reads GAME OPTION from the argument */
    t3_key_config_pack(&g_keys_cfg,g_arg+ARG_KEYS);       /* and KEY CONFIGURATION */
    uint8_t packet[SAT_EXEC_ARG_MAX];
    unsigned bytes=BOOT_ARG_BYTES;
    const int team=(g_arg[ARG_FLAGS]&(ARG_TEAM|ARG_BALL))==ARG_TEAM;
    const int survival=((g_arg[ARG_FLAGS]>>2)&3u)==T3_RUN_SURVIVAL;
    if(team) {
        __builtin_memcpy(packet+bytes,&g_team_handoff,sizeof g_team_handoff);
        bytes+=sizeof g_team_handoff;
    } else if(survival) {
        __builtin_memcpy(packet+bytes,&g_survival,sizeof g_survival);
        bytes+=sizeof g_survival;
        g_arg[ARG_PICK0]|=(uint8_t)(g_costume<<ARG_COSTUME_SHIFT);
        g_arg[ARG_PICK1]|=(uint8_t)(g_survival_costume<<ARG_COSTUME_SHIFT);
    } else if((g_arg[ARG_LADDER]&(LADDER_ON|LADDER_CHALLENGE))==LADDER_ON && g_costume) {
        g_arg[ARG_PICK1]|=(uint8_t)(t3_arcade_opponent_costume(g_costume,g_arg[ARG_PICK1])<<ARG_COSTUME_SHIFT);
        g_arg[ARG_PICK0]|=(uint8_t)(g_costume<<ARG_COSTUME_SHIFT);
    }
    __builtin_memcpy(packet,g_arg,BOOT_ARG_BYTES);
#if defined(T3_VS_SCREEN)
    if(team)team_vs_overlay();
    if(!survival || !g_arg[ARG_WINS])SAT_PANIC_IF_ERROR(sat_vdp2_layer_set_enabled(SAT_VDP2_NBG1,0));
    SAT_PANIC_IF_ERROR(t3_vs_screen_present());
    fade(0);
    SAT_PANIC_IF_ERROR(sat_wait_vblank());
    SAT_PANIC_IF_ERROR(sat_exec_keep_display(g_volume,program,packet,bytes));
#else
    SAT_PANIC_IF_ERROR(sat_exec(g_volume,program,packet,bytes));
#endif
}
static void start_fight(void) {start_program("0.BIN");}

/* ---- frame helpers ---- */

typedef struct {sat_pad_state_t pad[2];} pads_t;

/* Hi-res draws a picture per two fields, so each frame is 2 ticks of the original's 60 Hz clock. */
static unsigned g_now;

static void frame_begin(pads_t* pads) {
    g_now+=2u;
    SAT_PANIC_IF_ERROR(sat_wait_vblank());
    (void)sat_vdp2_layers_commit();
    SAT_PANIC_IF_ERROR(sat_input_poll());
    SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&pads->pad[0]));
    SAT_PANIC_IF_ERROR(sat_pad_tap_state(1,0,&pads->pad[1]));
#if defined(T3_MENU_SELFTEST)
    {   /* A scripted pad 1 for the emulator check (no key injection): title, two UP to PRACTICE, then A at intervals through the
         * select screen. The counter restarts with each program, so the same script also drives the select. */
        static const struct {unsigned at;uint16_t pressed;} STEPS[]={{150u,SAT_PAD_START},{400u,SAT_PAD_UP},{460u,SAT_PAD_UP},{600u,SAT_PAD_A}};
        for(unsigned k=0;k<sizeof STEPS/sizeof STEPS[0];++k)if(g_now>=STEPS[k].at && g_now<STEPS[k].at+2u)pads->pad[0].pressed|=STEPS[k].pressed;
        if(g_now>=800u && (g_now%200u)<2u)pads->pad[0].pressed|=SAT_PAD_A;
    }
#endif
    SAT_PANIC_IF_ERROR(sat_begin_frame());
}

#if defined(T3_ARCADE_MUSIC_TEST)
static int g_arcade_music_on;
#endif
#if defined(T3_ADX_MUSIC_TEST)
static int g_adx_music_on;
#endif

static void frame_end(void) {
    SAT_PANIC_IF_ERROR(sat_end_frame());
#if defined(T3_ARCADE_MUSIC_TEST)
    if(g_arcade_music_on)t3_music_service();
#endif
#if defined(T3_ADX_MUSIC_TEST)
    if(g_adx_music_on)t3_adx_music_service();
#endif
    if(g_sfx_ready){(void)sat_audio_update();diag_audio();}
    ++g_t3_menu_audio.frames;
#if defined(T3_SELECT_CDDA_SECTORS)
    if(!(g_arg[4]&ARG_MUSIC_OFF))t3_stage_cdda_mix();
#endif
}

/* Text in baked-bitmap coordinates (352 wide): the screen is twice as wide. */
static int dx(int x);
static void text(unsigned set,const char* s,int bg_cx,int y) {
    (void)sat_ascii_font_draw_text_screen_centered_indexed8(&g_font[set],s,dx(bg_cx*2),y,14,0,0);
}

/* GAME OPTION (modes.md "Options"): the labels and the values in the order the page wraps through them. */
static const char* const g_option_labels[T3_OPT_ITEMS]={"DIFFICULTY LEVEL","FIGHT COUNT","ROUND TIME",
    "CHARACTER CHANGE AT CONTINUE","GUARD DAMAGE","SELECT CURSOR HOLD","QUICK SELECT","BGM SELECT","SPEAKER OUT"};
static const char* const g_option_values[T3_OPT_ITEMS][T3_ROUND_TIME_VALUES]={
    {"EASY","MEDIUM","HARD"},{"1","2","3","4","5"},{"20 SEC","30 SEC","40 SEC","50 SEC","60 SEC","INFINITY"},
    {"NO","YES"},{"NO","YES"},{"NO","YES"},{"NO","YES"},{"ARRANGE","ARCADE","SILENT"},{"MONO","STEREO"}};
/* The page's layout in the screen's own units: labels left of centre, values right of it, 30 apart from y 120. */
enum { GAME_LABEL_X=146, GAME_VALUE_X=296, GAME_FIRST_Y=120, GAME_PITCH=30 };

/* The strings in the original fonts (TEXT.BIN, scripts/pack_menu_art.py): glyph codes ready for the
 * sprite bank, one group per screen. A picture is drawn 2 dots per texel across and 1:1 down: a
 * vertical scale would shimmer between the interlaced fields. */
static uint8_t g_text_blob[336*1024] __attribute__((section(".wram_l"),aligned(4)));
static const uint8_t* g_text_data[TX_COUNT];
static sat_vdp1_texture_t g_tx[TX_COUNT];
static unsigned g_text_palettes;

static unsigned be16(const uint8_t* p) {return ((unsigned)p[0]<<8)|p[1];}

static sat_result_t read_text(void) {
    sat_cdfs_file_t file;
    SAT_TRY(t3_menu_lookup("TEXT.BIN",&file));
    if(file.size>sizeof g_text_blob)return SAT_ERR_CAPACITY;
    SAT_TRY(read_file("TEXT.BIN",0,g_text_blob,file.size));
    for(unsigned i=0;i<8;++i)if(g_text_blob[i]!=(uint8_t)"T3TX0001"[i])return SAT_ERR_VERSION;
    g_text_palettes=be16(g_text_blob+8);
    const uint8_t* at=g_text_blob+12+g_text_palettes*34u;
    for(unsigned i=0;i<TX_COUNT;++i) {
        g_text_data[i]=at;                       /* group, pad, w, h, codes */
        at+=6u+be16(at+2)*be16(at+4);
    }
    return SAT_OK;
}

/* Loads one group's palettes into the master palette and colour RAM. */
static void text_palettes(unsigned group) {
    const uint8_t* at=g_text_blob+12;
    for(unsigned i=0;i<g_text_palettes;++i,at+=34)
        if(at[0]==group) {
            for(unsigned c=0;c<16;++c)g_pal[at[1]+c]=(uint16_t)be16(at+2+2*c);
            (void)sat_vdp2_palette_upload(g_pal+at[1],16,(uint16_t)(SPR_BANK*256u+at[1]));
        }
}

/* Uploads one screen's palettes into the master palette and its pictures into VDP1 VRAM. */
static void load_text_group(unsigned group) {
    text_palettes(group);
    for(unsigned i=0;i<TX_COUNT;++i)
        if(g_text_data[i][0]==group)
            SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&g_tx[i],g_text_data[i]+6,
                (uint16_t)be16(g_text_data[i]+2),(uint16_t)be16(g_text_data[i]+4),g_pal,SPR_BANK));
}

/* The screens are laid out 704 dots wide (the baked pictures at 2x), but shown 640 wide: 704 needs the 352 clock
 * (VDP2 manual 2.4, TVMD HRESO: switched only by the Boot ROM's clock change, which resets VDP1, VDP2 and the
 * sound), and a console left at the 320 clock then sends a picture a TV cannot lock to. Every VDP1 x goes through
 * here; the VDP2 layers get the same factor in their zoom. */
static int dx(int x) {
    const int scaled=x*DISPLAY_W;
    return (scaled>=0?scaled+SCREEN_W/2:scaled-SCREEN_W/2)/SCREEN_W;
}

static sat_result_t sprite_screen(const sat_vdp1_texture_t* t,int cx,int cy,int w,int h,uint16_t pal) {
    const int left=dx(cx-w/2),right=dx(cx-w/2+w);
    return sat_draw_sprite_scaled_screen(t,(int16_t)((left+right)/2),(int16_t)cy,(uint16_t)(right-left),
                                         (uint16_t)h,pal);
}

/* Draws picture `id` with its left edge at bg_x (352-wide units) and its middle at screen y. */
static void pic_left(unsigned id,int bg_x,int y) {
    const unsigned w=be16(g_text_data[id]+2),h=be16(g_text_data[id]+4);
    (void)sprite_screen(&g_tx[id],(int16_t)(bg_x*2+(int)w),(int16_t)y,(uint16_t)(w*2),
                                        (uint16_t)h,0);
}

/* The same, centred on bg_cx by the glyphs' own width. */
static void pic(unsigned id,int bg_cx,int y) {
    pic_left(id,bg_cx-(int)g_text_size[id][0]/2*1,y);
}
/* An option page's string in the original font, set letter by letter at the font's advance and centred on bg_cx
 * (menu_text.h's g_option_glyphs). */
static unsigned option_glyph(char c) {
    for(unsigned i=0;i<sizeof g_option_glyphs/sizeof g_option_glyphs[0];++i)
        if(g_option_glyphs[i].c==c)return g_option_glyphs[i].id;
    return 0u;
}
static void option_pic(const char* s,int bg_cx,int y) {
    unsigned n=0;
    while(s[n])++n;
    const int left=bg_cx-(int)(n*TX_OPT_ADVANCE)/2;
    for(unsigned i=0;i<n;++i)
        if(s[i]!=' ')pic_left(option_glyph(s[i]),left+(int)(i*TX_OPT_ADVANCE)-TX_OPT_MARGIN,y);
}

/* The same, from the left edge bg_x. */
static void option_left(const char* s,int bg_x,int y) {
    unsigned n=0;
    while(s[n])++n;
    option_pic(s,bg_x+(int)(n*TX_OPT_ADVANCE)/2,y);
}

/* KEY CONFIGURATION: the Saturn pad's buttons in the layout's order, and the thirteen actions. */
static const char* const g_key_buttons[T3_KEY_BUTTONS]={"A","B","C","X","Y","Z","L","R"};
static const char* const g_key_actions[T3_KEY_ACTIONS]={"LP","RP","LK","RK","LP+RP","LK+RK","LP+LK","RP+RK","LP+RK","LK+RP",
    "STEP UP","STEP DOWN","NO USE"};
enum { OPTION_PAGES=5 };
enum { KEY_FIRST_Y=118, KEY_PITCH=26, KEY_ROWS=T3_KEY_BUTTONS+2, KEY_LABEL_X=34, KEY_P1_X=120, KEY_P2_X=236 };

static void rect(int x,int y,int w,int h,unsigned code) {
    const int left=dx(x),right=dx(x+w);
    (void)sat_draw_rect_screen((int16_t)left,(int16_t)y,(uint16_t)(right-left),(uint16_t)h,(uint16_t)code);
}

/* ---- THEATER (modes.md#theater): the Tekken 3 movies; the other discs' lists and the sound player are not here ---- */

/* One entry per movie: the character whose clear opens it. Kuma's entry turns into Panda's movie after the second clear
 * (the original's rule 1), Yoshimitsu's and Ogre's entries open for Doctor B.'s and True Ogre's clears too. */
enum { THEATER_ENTRIES=21, THEATER_ROWS=11, THEATER_FIRST_Y=92, THEATER_PITCH=26, THEATER_NONE=0xFF };
static uint8_t g_theater_cursor=THEATER_NONE;   /* set when the intro program hands the page back */
static const char* const g_theater_names[19]={"PAUL","LAW","LEI","KING","YOSHIMITSU","NINA","HWOARANG","XIAOYU","EDDY","JIN",
    "JULIA","KUMA","BRYAN","HEIHACHI","OGRE","MOKUJIN","GUN JACK","GON","ANNA"};
/* entry 0 = the opening, 1-19 = characters 0-18, 20 = Tiger. Returns the movie, -1 when locked; *name is the label. */
static int theater_entry(unsigned entry,const char** name) {
    const uint32_t cleared=g_unlocks.cleared,second=g_unlocks.cleared2;
    if(entry==0) {*name="OPENING";return THEATER_OPENING;}
    if(entry==THEATER_ENTRIES-1u) {*name="TIGER";return (second>>8&1u)?T3_ENDING_TIGER:-1;}
    const unsigned c=entry-1u;
    *name=g_theater_names[c];
    if(c==4u) {if(!(cleared&(1u<<4|1u<<19)))return -1;if(!(cleared>>4&1u))*name="DOCTOR B";return 4;}
    if(c==14u) {if(!(cleared&(1u<<14|1u<<20)))return -1;if(!(cleared>>14&1u))*name="TRUE OGRE";return 14;}
    if(c==11u) {
        if(second>>11&1u) {*name="PANDA";return T3_ENDING_PANDA;}
        return (cleared>>11&1u)?11:-1;
    }
    return (cleared>>c&1u)?(int)c:-1;
}
static int theater_open(void) {return (g_unlocks.cleared&0x3FFu)==0x3FFu;}

/* ---- title ---- */

typedef enum {MODE_ARCADE,MODE_VS,MODE_TEAM,MODE_TIME,MODE_SURVIVAL,MODE_BALL,MODE_FORCE,MODE_PRACTICE,MODE_THEATER,MODE_OPTION}
    mode_t3;
enum { MODES=10 };
static uint8_t g_ball_option;   /* TEKKEN BALL's ball type: 0 beach ball (BEGINNER), 1 gum ball (EXPERT), 2 iron ball (GRAND MASTER) */
#define START_BUTTONS (SAT_PAD_START|SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z)

static int theater_open(void);   /* all ten original characters cleared (unlocks.c): THEATER is offered */
static int mode_playable(unsigned mode,const pads_t* pads) {
    return (mode==MODE_THEATER && theater_open()) || mode==MODE_ARCADE || mode==MODE_TEAM || mode==MODE_PRACTICE || mode==MODE_OPTION || mode==MODE_TIME ||
           mode==MODE_SURVIVAL ||
#if defined(T3_FORCE_PROGRAM)
           mode==MODE_FORCE ||
#endif
#if defined(T3_BALL_PROGRAM)
           mode==MODE_BALL ||
#endif
           (mode==MODE_VS && pads->pad[1].connected);
}

static void prompt(const pads_t* pads,unsigned frame) {
    if(!(frame&0x30u))return;
    pic(pads->pad[1].connected?TX_PROMPT_BOTH:TX_PROMPT_ONE,MENU_BG_W/2,TITLE_PROMPT_Y+12);
}

#if defined(T3_COLOR_CHECK)
/* TEMPORARY (T3_COLOR_CHECK): on a console the title's text comes out in wrong colours. Compares what the VDP2
 * colour RAM and the VDP1 VRAM hold with what was uploaded, and shows the answer as the back colour behind the logo:
 * blue all equal, red colour RAM differs, green the pictures differ, yellow both. */
static void color_check(void) {
    const volatile uint16_t* cram=(const volatile uint16_t*)0x25F00000u+SPR_BANK*256u;
    int cram_bad=0,vram_bad=0;
    for(unsigned i=1;i<256u;++i)if((cram[i]&0x7FFFu)!=(g_pal[i]&0x7FFFu))cram_bad=1;
    for(unsigned i=0;i<TX_COUNT;++i) {
        if(g_text_data[i][0]!=0u || !g_tx[i].valid)continue;
        const volatile uint8_t* vram=(const volatile uint8_t*)0x25C00000u+(uint32_t)g_tx[i].srca*8u;
        const uint32_t bytes=(uint32_t)be16(g_text_data[i]+2)*be16(g_text_data[i]+4);
        for(uint32_t k=0;k<bytes;++k)if(vram[k]!=g_text_data[i][6u+k]){vram_bad=1;break;}
    }
    (void)sat_vdp2_layer_set_enabled(SAT_VDP2_NBG0,0);   /* the logo would hide the back colour */
    (void)sat_vdp2_back_color_set(cram_bad&&vram_bad?SAT_BGR555(31,31,0):cram_bad?SAT_BGR555(31,0,0)
                                  :vram_bad?SAT_BGR555(0,31,0):SAT_BGR555(0,0,31));
}
#endif

#if defined(T3_COLOR_CHECK)
/* TEMPORARY: SCU DMA from Work RAM-H into VDP1 VRAM, VDP2 VRAM and colour RAM, read back by the CPU. Per target:
 * the status register right after the start, polls until idle, words wrong, words never written (still the fill),
 * then words wrong again after a further pause. */
typedef struct { uint32_t addr,bytes,dsta,polls,wrong,untouched,later,result; } dma_probe_t;
static dma_probe_t g_dma_probe[3];
static uint32_t g_dma_src[1024] __attribute__((aligned(16)));
static void dma_probe_run(void) {
    uint32_t vdp1=0;
    (void)sat_vdp1_vram_reserve(4096,&vdp1);
    const uint32_t targets[3][2]={{0x25C00000u+vdp1,4096u},{0x25E7E000u,4096u},{0x25F00C00u,512u}};
    for(unsigned i=0;i<1024u;++i)g_dma_src[i]=0x9E3779B1u*(i+1u);
    /* Test 0 reads only from the first 128 KiB boundary inside the buffer on (never crossing it); test 1 is the
     * whole buffer through sat_dma_copy, which now splits at the boundary; test 2 colour RAM. */
    const uint32_t base=(uint32_t)(uintptr_t)g_dma_src&0x07FFFFFFu;
    const uint32_t skip=((base+0x1FFFFu)&~0x1FFFFu)-base<4096u?((base+0x1FFFFu)&~0x1FFFFu)-base:0u;
    for(unsigned t=0;t<3u;++t) {
        dma_probe_t* r=&g_dma_probe[t];
        volatile uint16_t* dst=(volatile uint16_t*)targets[t][0];
        const uint32_t words=targets[t][1]/2u;
        const uint32_t from=t==0u?skip:0u;
        r->addr=(uint32_t)(uintptr_t)g_dma_src+from;r->bytes=targets[t][1]-from;
        for(uint32_t k=0;k<words;++k)dst[k]=0x1111u;
        for(uint32_t k=0;k<from/2u;++k)dst[k]=((const uint16_t*)g_dma_src)[k];
        if(t==1u)r->result=(uint32_t)sat_dma_copy((void*)targets[t][0],g_dma_src,targets[t][1]);
        else r->result=(uint32_t)sat_dma_start(0,(const uint8_t*)g_dma_src+from,(uint8_t*)targets[t][0]+from,
                                                targets[t][1]-from);
        r->dsta=*(volatile uint32_t*)0x25FE007Cu;
        r->polls=0;
        while(sat_dma_busy(0) && r->polls<10000000u)++r->polls;
        (void)sat_dma_wait(0);
        const uint16_t* want=(const uint16_t*)g_dma_src;
        r->wrong=r->untouched=0;
        for(uint32_t k=0;k<words;++k){const uint16_t v=dst[k];if(v!=want[k]){++r->wrong;if(v==0x1111u)++r->untouched;}}
        for(volatile uint32_t d=0;d<2000000u;++d){}
        r->later=0;
        for(uint32_t k=0;k<words;++k)if(dst[k]!=want[k])++r->later;
    }
}
static void hex8(char* out,uint32_t v){for(int i=7;i>=0;--i){out[i]="0123456789ABCDEF"[v&15u];v>>=4;}out[8]=0;}
static void dma_probe_draw(void) {
    static const char* names[3]={"VDP1 FROM BOUNDARY","VDP2 SPLIT COPY","COLOUR RAM"};
    char line[64],h[9];
    hex8(h,g_dma_probe[0].addr);
    __builtin_memcpy(line,"FROM ",5);__builtin_memcpy(line+5,h,9);
    text(0,line,MENU_BG_W/2,20);
    for(unsigned t=0;t<3u;++t) {
        const dma_probe_t* r=&g_dma_probe[t];
        const uint32_t vals[6]={r->result,r->dsta,r->polls,r->wrong,r->untouched,r->later};
        static const char* labels[6]={"RES","DSTA","POLL","WRONG","UNTOUCH","LATER"};
        text(2,names[t],MENU_BG_W/2,44+t*76);
        for(unsigned k=0;k<6u;++k) {
            unsigned n=0;
            for(const char* c=labels[k];*c;)line[n++]=*c++;
            line[n++]=' ';hex8(line+n,vals[k]);
            text(0,line,k<3u?MENU_BG_W/4:MENU_BG_W*3/4,60+t*76+(int)(k%3u)*16);
        }
    }
}
#endif

static void copyright(void) {
    pic_left(TX_COPYRIGHT,43,TITLE_COPY_Y0+8);
    pic_left(TX_RESERVED,43,TITLE_COPY_Y1+8);
#if defined(T3_COLOR_CHECK)
    color_check();
    dma_probe_draw();
#endif
}

#if defined(T3_ARCADE_MUSIC_TEST) || defined(T3_ADX_MUSIC_TEST)
static void number(char* out,uint32_t v) {
    char t[11];unsigned n=0;
    do {t[n++]=(char)('0'+v%10u);v/=10u;} while(v);
    while(n)*out++=t[--n];
    *out=0;
}

static void music_line(int y,const char* label,uint32_t a,int two,uint32_t b) {
    char s[48],*p=s;
    for(const char* q=label;*q;)*p++=*q++;
    number(p,a);while(*p)++p;
    if(two){*p++='/';number(p,b);}
    text(0,s,MENU_BG_W/2,y);
}

#endif

#if defined(T3_ARCADE_MUSIC_TEST)
/* An isolated test of the Arcade music engine (src/saturn/arcade_music.c): the converted Paul theme plays from the
 * disc through the 68000 sequencer while the menu sounds stay available (A, B, C play them). L+R+START on the title
 * opens it; START leaves. The select's CD-DA is not running here: the engine reads the CD Block itself. The track
 * is private data (T3_ARCADE_MUSIC_DIR); no original music is replaced. */
static void music_test_flow(void) {
    pads_t pads;
    /* The engine reads files through the CD Block; CD-DA must not be playing. The title never starts it, but the
     * rule is checked rather than assumed. */
    sat_cd_status_t cd;
    const int cdda_playing=t3_stage_cdda_status(&cd)==SAT_OK && cd.state==SAT_CD_STATE_PLAY;
    const sat_result_t st=cdda_playing?SAT_ERR_BUSY:t3_music_start(g_volume,26u);
    g_arcade_music_on=st==SAT_OK;
    for(;;) {
        frame_begin(&pads);
        rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);
        text(2,"ARCADE MUSIC TEST",MENU_BG_W/2,40);
        if(st!=SAT_OK){music_line(100,"START FAILED STEP ",g_t3_music.step,0,0);music_line(130,"STATUS ",g_t3_music.status,0,0);}
        else {
            music_line(90,"PAGE ",g_t3_music.page_played,1,g_t3_music.meta.pages);
            music_line(120,"EVENTS ",g_t3_music.events_executed,0,0);
            music_line(150,"LATE EVENTS ",g_t3_music.late_events,0,0);
            music_line(180,"LOADS ",g_t3_music.loads_done,1,g_t3_music.loads_total);
            music_line(210,"LATE LOADS ",g_t3_music.loads_late,0,0);
            music_line(240,"SOUND RAM ",g_t3_music.sram_used,1,g_t3_music.sram_capacity);
            music_line(270,"STREAM TICK ",g_t3_music.stream_tick,0,0);
            text(1,g_t3_music.state==T3_MUSIC_DONE?"DONE":"PLAYING",MENU_BG_W/2,310);
        }
        text(1,"START: BACK",MENU_BG_W/2,390);
        frame_end();
        if(pads.pad[0].pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C))sfx(SFX_MOVE);
        if(pads.pad[0].pressed&SAT_PAD_START)break;
    }
    g_arcade_music_on=0;
    t3_music_stop();
}

static int music_test_requested(const pads_t* pads) {
    return (pads->pad[0].held&(SAT_PAD_L|SAT_PAD_R))==(SAT_PAD_L|SAT_PAD_R) && (pads->pad[0].pressed&SAT_PAD_START);
}
#define MUSIC_TEST_HOOK(p) if(music_test_requested(p)) {music_test_flow();goto menu;}
#else
#define MUSIC_TEST_HOOK(p)
#endif

#if defined(T3_ADX_MUSIC_TEST)
/* The same track as a CRI ADX stream (src/saturn/adx_music.c, scripts/encode_adx_stream.py): sat_music reads the file
 * from the drive through the disc scheduler, and the menu sounds (A, B, C) play over it. L+R+A held and START on the
 * title opens it; START leaves. No sample of the track is in Sound RAM. */
static void adx_test_flow(void) {
    pads_t pads;
    sat_cd_block_t* block=NULL;
    sat_cd_status_t cd;
    const int cdda_playing=t3_stage_cdda_status(&cd)==SAT_OK && cd.state==SAT_CD_STATE_PLAY;
    sat_result_t st=cdda_playing?SAT_ERR_BUSY:t3_disc_block(&block);
    if(st==SAT_OK)st=t3_adx_music_start(g_volume,block,g_io,sizeof g_io,IMA_SAMPLE_COUNT,IMA_SAMPLE_RATE,IMA_BYTES);
    g_adx_music_on=st==SAT_OK;
    for(;;) {
        frame_begin(&pads);
        rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);
        text(2,"ADX STREAM TEST",MENU_BG_W/2,40);
        if(st!=SAT_OK){music_line(100,"START FAILED STEP ",g_t3_adx_music.step,0,0);music_line(130,"STATUS ",g_t3_adx_music.status,0,0);}
        else {
            music_line(90,"FRAMES ",g_t3_adx_music.consumed,1,IMA_SAMPLE_COUNT);
            music_line(120,"UNDERRUNS ",g_t3_adx_music.underruns,0,0);
            music_line(150,"REJECTED ",g_t3_adx_music.rejected_writes,0,0);
            music_line(180,"MIN FILL ",g_t3_adx_music.min_fill,0,0);
            music_line(210,"SEGMENTS ",g_t3_adx_music.segments,0,0);
            music_line(240,"DISC WAITS ",g_t3_adx_music.waits,0,0);
            music_line(270,"LOOPS ",g_t3_adx_music.music_loops,0,0);
            text(1,"PLAYING",MENU_BG_W/2,310);
        }
        text(1,"START: BACK",MENU_BG_W/2,390);
        frame_end();
        if(pads.pad[0].pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C))sfx(SFX_MOVE);
        if(pads.pad[0].pressed&SAT_PAD_START)break;
    }
    g_adx_music_on=0;
    t3_adx_music_stop();
}

static int adx_test_requested(const pads_t* pads) {
    return (pads->pad[0].held&(SAT_PAD_L|SAT_PAD_R|SAT_PAD_A))==(SAT_PAD_L|SAT_PAD_R|SAT_PAD_A) &&
           (pads->pad[0].pressed&SAT_PAD_START);
}
#define ADX_TEST_HOOK(p) if(adx_test_requested(p)) {adx_test_flow();goto menu;}
#else
#define ADX_TEST_HOOK(p)
#endif

/* Returns the chosen mode; the profiler flag may change in OPTION. */
static void ranking_flow(void);
static unsigned title_flow(void) {
    pads_t pads;
    T3TRACE("TITLE LOAD BG", 0);
    SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
    T3TRACE("TITLE BG OK", 0);
    if(g_theater_cursor!=THEATER_NONE)goto menu;   /* back from a THEATER movie: no opening sequence */
title:
    for(;;) {
        /* NAMCO PRESENTS: 32 frames in, at least 90 up, 32 out. */
        backdrop_show(0);
        for(unsigned f=0,t0=g_now;f<32+90+32;f=g_now-t0) {
            int level=f<32?-255+(int)(f*255/32):f>=122?-(int)((f-122)*255/32):0;
            fade(level);
            frame_begin(&pads);
            rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);   /* nothing behind: do not trust the framebuffer */
            pic_left(TX_NAMCO,112,MENU_BG_H/2);
            pic_left(TX_PRESENTS,112+(int)g_text_size[TX_NAMCO][0]+9,MENU_BG_H/2);
            frame_end();
            MUSIC_TEST_HOOK(&pads) ADX_TEST_HOOK(&pads)
            if(pads.pad[0].pressed&SAT_PAD_START) {sfx(SFX_START);goto menu;}
        }
        /* White flash: 25 frames up, 11 held; then the picture fades in from white over 86. */
        for(unsigned f=0,t0=g_now;f<36;f=g_now-t0) {
            fade(f<25?(int)(10*f+10):255);
            frame_begin(&pads);
            rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);
            frame_end();
        }
        backdrop_show(1);
        for(unsigned f=0,t0=g_now;f<86;f=g_now-t0) {
            fade(255-(int)(f*255/86));
            frame_begin(&pads);
            frame_end();
            MUSIC_TEST_HOOK(&pads) ADX_TEST_HOOK(&pads)
            if(pads.pad[0].pressed&SAT_PAD_START) {sfx(SFX_START);goto menu;}
        }
        T3TRACE("TITLE UP",0);
        fade(0);
        for(unsigned f=0,t0=g_now;f<300;f=g_now-t0) {
            frame_begin(&pads);
            prompt(&pads,f);
            copyright();
            frame_end();
            MUSIC_TEST_HOOK(&pads) ADX_TEST_HOOK(&pads)
            if(pads.pad[0].pressed&START_BUTTONS || pads.pad[1].pressed&START_BUTTONS) {sfx(SFX_START);goto menu;}
        }
        for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
            fade(-(int)(f*255/FADE_FRAMES));
            frame_begin(&pads);
            frame_end();
        }
        return MODE_DEMO;       /* nobody pressed anything: the demonstration fight */
    }
menu:;
    {
        /* The ring of modes around the selected row, 26 dots apart (the original's 28 of 480). */
        unsigned selected=0,idle=0,option=0,option_row=0,leaving=0,game_row=0,key_row=0,key_player=0,backup_row=0,theater_row=0;
        const char* backup_message=0;
        uint8_t game_before[T3_GAME_OPTIONS_BYTES],keys_before[T3_KEY_BYTES];
        backdrop_show(1);
        fade(0);
        if(g_theater_cursor!=THEATER_NONE) {   /* back from a movie: the page, on the same entry */
            selected=MODE_THEATER;option=7;theater_row=g_theater_cursor%THEATER_ENTRIES;g_theater_cursor=THEATER_NONE;
            backdrop_show(0);
        }
        for(;;) {
            frame_begin(&pads);
            idle+=2u;
            if(leaving) {
                /* The transition screen: a 32-frame fade out, then the screen stays blank while loading. */
                leaving+=2u;
                fade(-(int)(leaving*255u/FADE_FRAMES));
                if(leaving>=FADE_FRAMES+2u) {frame_end();return selected;}
            } else if(idle>480u && !option) {
                frame_end();
                goto title;
            }
            rect(0,296,SCREEN_W,SCREEN_H-296,CODE_BLACK);
            if(option==2) {
                /* GAME OPTION: the nine settings, then the debug and music switches. Up and down move, left and right
                 * (or A, X) change the value; B or Start goes back to OPTION MODE, and the settings are kept when they
                 * changed. */
                const unsigned press=pads.pad[0].pressed;
                option_pic("GAME OPTION",MENU_BG_W/2,66);
                for(unsigned item=0;item<T3_OPT_ITEMS+2u;++item) {
                    const int y=GAME_FIRST_Y+(int)item*GAME_PITCH-(item>=T3_OPT_ITEMS?6:0);
                    const unsigned on=item==game_row;
                    if(on)rect(48,y-12,SCREEN_W-96,24,((g_now/16u)&1u)?CODE_BAR:CODE_BAR_EDGE);
                    if(item<T3_OPT_ITEMS) {
                        option_pic(g_option_labels[item],GAME_LABEL_X,y);
                        option_pic(g_option_values[item][*t3_game_options_field(&g_options,item)],GAME_VALUE_X,y);
                    } else
                        option_pic(item==T3_OPT_ITEMS?(g_arg[4]&ARG_DEBUG?"DEBUG: ON":"DEBUG: OFF"):
                                   (g_arg[4]&ARG_MUSIC_OFF?"MUSIC: OFF":"MUSIC: ON"),MENU_BG_W/2,y);
                }
                option_pic("LEFT AND RIGHT CHANGE   B BACK",MENU_BG_W/2,430);
                if(press&SAT_PAD_UP) {game_row=game_row?game_row-1u:T3_OPT_ITEMS+1u;sfx(SFX_UPDOWN);}
                if(press&SAT_PAD_DOWN) {game_row=(game_row+1u)%(T3_OPT_ITEMS+2u);sfx(SFX_UPDOWN);}
                if(press&(SAT_PAD_LEFT|SAT_PAD_RIGHT|SAT_PAD_A|SAT_PAD_X)) {
                    if(game_row>=T3_OPT_ITEMS)g_arg[4]^=game_row==T3_OPT_ITEMS?ARG_DEBUG:ARG_MUSIC_OFF;
                    else {
                        uint8_t* field=t3_game_options_field(&g_options,game_row);
                        const unsigned count=t3_game_options_values(game_row);
                        *field=(uint8_t)((press&SAT_PAD_LEFT)?(*field+count-1u)%count:(*field+1u)%count);
                    }
                    sfx(SFX_CONFIRM);
                }
                if(press&(SAT_PAD_B|SAT_PAD_START)) {
                    uint8_t after[T3_GAME_OPTIONS_BYTES];
                    t3_game_options_pack(&g_options,after);
                    if(after[0]!=game_before[0] || after[1]!=game_before[1])
                        (void)t3_options_save_store(&g_options,g_save_workspace,sizeof g_save_workspace);
                    backdrop_show(1);
                    option=1;
                    idle=0;
                }
                frame_end();
                continue;
            }
            if(option==5) {
                /* KEY CONFIGURATION (modes.md): each pad button of both players gets one of the thirteen actions. Up and
                 * down choose the button, left and right the action; Z (or L, R) moves to the other player's column;
                 * DEFAULT restores the layout, EXIT (or B) saves it if it changed and goes back. */
                const unsigned press=pads.pad[0].pressed;
                option_pic("KEY CONFIGURATION",MENU_BG_W/2,48);
                option_left("BUTTON",8,92);
                option_pic("PLAYER 1",KEY_P1_X,92);
                option_pic("PLAYER 2",KEY_P2_X,92);
                for(unsigned row=0;row<KEY_ROWS;++row) {
                    const int y=KEY_FIRST_Y+(int)row*KEY_PITCH+(row>=T3_KEY_BUTTONS?10:0);
                    if(row==key_row)rect(40,y-12,SCREEN_W-80,24,((g_now/16u)&1u)?CODE_BAR:CODE_BAR_EDGE);
                    if(row<T3_KEY_BUTTONS) {
                        option_left(g_key_buttons[row],KEY_LABEL_X+20,y);
                        for(unsigned p=0;p<2u;++p)
                            option_pic(g_key_actions[g_keys_cfg.action[p][row]],p?KEY_P2_X:KEY_P1_X,y);
                        if(row==key_row)rect((key_player?KEY_P2_X:KEY_P1_X)*2-80,y+12,160,2,CODE_GOLD);
                    } else
                        option_pic(row==T3_KEY_BUTTONS?"DEFAULT":"EXIT",MENU_BG_W/2,y);
                }
                option_pic("LEFT RIGHT CHANGE   Z PLAYER   B BACK",MENU_BG_W/2,432);
                if(press&SAT_PAD_UP) {key_row=key_row?key_row-1u:KEY_ROWS-1u;sfx(SFX_UPDOWN);}
                if(press&SAT_PAD_DOWN) {key_row=(key_row+1u)%KEY_ROWS;sfx(SFX_UPDOWN);}
                if(press&(SAT_PAD_Z|SAT_PAD_L|SAT_PAD_R)) {key_player^=1u;sfx(SFX_UPDOWN);}
                if(key_row<T3_KEY_BUTTONS && (press&(SAT_PAD_LEFT|SAT_PAD_RIGHT|SAT_PAD_A|SAT_PAD_X))) {
                    uint8_t* action=&g_keys_cfg.action[key_player][key_row];
                    *action=(uint8_t)((press&SAT_PAD_LEFT)?(*action+T3_KEY_ACTIONS-1u)%T3_KEY_ACTIONS:(*action+1u)%T3_KEY_ACTIONS);
                    sfx(SFX_CONFIRM);
                }
                if(key_row==T3_KEY_BUTTONS && (press&(SAT_PAD_A|SAT_PAD_X|SAT_PAD_START))) {
                    t3_key_config_default(&g_keys_cfg);
                    sfx(SFX_CONFIRM);
                }
                if((press&SAT_PAD_B) || (key_row==KEY_ROWS-1u && (press&(SAT_PAD_A|SAT_PAD_X|SAT_PAD_START)))) {
                    uint8_t after[T3_KEY_BYTES];
                    t3_key_config_pack(&g_keys_cfg,after);
                    if(__builtin_memcmp(after,keys_before,T3_KEY_BYTES))
                        (void)t3_keys_save_store(&g_keys_cfg,g_save_workspace,sizeof g_save_workspace);
                    backdrop_show(1);
                    option=1;
                    idle=0;
                }
                frame_end();
                continue;
            }
            if(option==7) {
                /* THEATER: up and down choose a movie (locked ones show LOCKED), A plays it, B goes back. */
                const unsigned press=pads.pad[0].pressed;
                option_pic("TEKKEN3 MOVIE THEATER",MENU_BG_W/2,48);
                const unsigned top=theater_row<THEATER_ROWS/2u?0u:theater_row-THEATER_ROWS/2u>THEATER_ENTRIES-THEATER_ROWS?THEATER_ENTRIES-THEATER_ROWS:theater_row-THEATER_ROWS/2u;
                for(unsigned r=0;r<THEATER_ROWS;++r) {
                    const unsigned entry=top+r;
                    const char* name;
                    const int movie=theater_entry(entry,&name);
                    const int y=THEATER_FIRST_Y+(int)r*THEATER_PITCH;
                    if(entry==theater_row)rect(48,y-12,SCREEN_W-96,24,((g_now/16u)&1u)?CODE_BAR:CODE_BAR_EDGE);
                    option_pic(movie<0?"LOCKED":name,MENU_BG_W/2,y);
                }
                option_pic("A PLAY   B BACK",MENU_BG_W/2,430);
                if(press&SAT_PAD_UP) {theater_row=theater_row?theater_row-1u:THEATER_ENTRIES-1u;sfx(SFX_UPDOWN);}
                if(press&SAT_PAD_DOWN) {theater_row=(theater_row+1u)%THEATER_ENTRIES;sfx(SFX_UPDOWN);}
                if(press&(SAT_PAD_A|SAT_PAD_X|SAT_PAD_START)) {
                    const char* name;
                    const int movie=theater_entry(theater_row,&name);
                    if(movie>=0) {
                        sfx(SFX_CONFIRM);
                        for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
                            fade(-(int)(f*255/FADE_FRAMES));
                            frame_begin(&pads);
                            frame_end();
                        }
                        g_arg[ARG_PHASE]=PHASE_THEATER;g_arg[ARG_PICK0]=(uint8_t)movie;g_arg[ARG_PICK1]=(uint8_t)theater_row;
                        SAT_PANIC_IF_ERROR(sat_exec(g_volume,"INTRO.BIN",g_arg,sizeof g_arg));
                    }
                }
                if(press&SAT_PAD_B) {backdrop_show(1);option=0;idle=0;}
                frame_end();
                continue;
            }
            if(option==6) {
                /* BACKUP MEMORY: the Saturn's equivalent of the memory card page. SAVE copies every Tekken 3 record of the
                 * internal backup to the backup cartridge, LOAD copies them back and takes them up at once. */
                const unsigned press=pads.pad[0].pressed;
                option_pic("BACKUP MEMORY",MENU_BG_W/2,66);
                for(unsigned r=0;r<2u;++r) {
                    const int y=170+(int)r*40;
                    if(r==backup_row)rect(48,y-12,SCREEN_W-96,24,((g_now/16u)&1u)?CODE_BAR:CODE_BAR_EDGE);
                    option_pic(r?"LOAD FROM CARTRIDGE":"SAVE TO CARTRIDGE",MENU_BG_W/2,y);
                }
                if(backup_message)option_pic(backup_message,MENU_BG_W/2,290);
                option_pic("A OK   B BACK",MENU_BG_W/2,430);
                if(press&(SAT_PAD_UP|SAT_PAD_DOWN)) {backup_row^=1u;sfx(SFX_UPDOWN);}
                if(press&(SAT_PAD_A|SAT_PAD_X|SAT_PAD_START)) {
                    unsigned copied=0;
                    const sat_result_t st=backup_row?t3_backup_copy(SAT_SAVE_BACKUP_CARTRIDGE,SAT_SAVE_INTERNAL,g_save_workspace,sizeof g_save_workspace,&copied):
                                                     t3_backup_copy(SAT_SAVE_INTERNAL,SAT_SAVE_BACKUP_CARTRIDGE,g_save_workspace,sizeof g_save_workspace,&copied);
                    backup_message=st==SAT_OK?(backup_row?"LOAD OK":"SAVE OK"):st==SAT_ERR_NOT_CONNECTED?"NO BACKUP CARTRIDGE":
                                   st==SAT_ERR_NOT_FOUND?"NO TEKKEN3 FILE":backup_row?"LOAD ERROR":"SAVE ERROR";
                    if(st==SAT_OK && backup_row) {   /* the loaded records are the ones in use now */
                        (void)t3_options_save_load(&g_options,g_save_workspace,sizeof g_save_workspace);
                        (void)t3_keys_save_load(&g_keys_cfg,g_save_workspace,sizeof g_save_workspace);
                        (void)t3_unlock_save_load(&g_unlocks,g_save_workspace,sizeof g_save_workspace);
                    }
                    sfx(st==SAT_OK?SFX_CONFIRM:SFX_UPDOWN);
                }
                if(press&SAT_PAD_B) {backdrop_show(1);option=1;idle=0;backup_message=0;}
                frame_end();
                continue;
            }
            if(option) {
                /* OPTION MODE: the pages the original's options screen has. */
                static const char* const pages[OPTION_PAGES]={"GAME OPTION","RECORDS","BACKUP MEMORY","KEY CONFIGURATION","DISPLAY ADJUST"};
                option_pic("OPTION MODE",MENU_BG_W/2,322);
                for(unsigned r=0;r<OPTION_PAGES;++r) {
                    const int y=346+(int)r*22;
                    if(option_row==r)rect(48,y-11,SCREEN_W-96,22,CODE_BAR);
                    option_pic(pages[r],MENU_BG_W/2,y);
                }
                const unsigned press=pads.pad[0].pressed;
                if(press&SAT_PAD_UP)option_row=option_row?option_row-1u:OPTION_PAGES-1u;
                if(press&SAT_PAD_DOWN)option_row=(option_row+1u)%OPTION_PAGES;
                if(press&SAT_PAD_B) {
                    option=0;
                    idle=0;
                } else if(press&(SAT_PAD_A|SAT_PAD_X|SAT_PAD_START)) {
                    if(option_row==0) {
                        option=2;
                        game_row=0;
                        t3_game_options_pack(&g_options,game_before);
                        backdrop_show(0);   /* the back colour is the page; a full-screen rectangle took VDP1 time */
                    } else if(option_row==1) {
                        /* RECORDS: the ranking's three pages, then the list again */
                        ranking_flow();
                        text_palettes(0);
                        backdrop_show(1);
                        fade(0);
                    } else if(option_row==2) {
                        option=6;
                        backup_row=0;backup_message=0;
                        backdrop_show(0);
                    } else if(option_row==3) {
                        option=5;
                        key_row=0;key_player=0;
                        t3_key_config_pack(&g_keys_cfg,keys_before);
                        backdrop_show(0);
                    }
                }
                frame_end();
                continue;
            }
            rect(0,350-12,SCREEN_W,24,CODE_BAR_EDGE);
            rect(48,350-12,SCREEN_W-96,24,CODE_BAR);
            for(int k=-2;k<=2;++k) {
                const unsigned mode=(selected+MODES+(unsigned)(k+MODES))%MODES;
                const int distance=k<0?-k:k;
                const unsigned variant=!mode_playable(mode,&pads)||distance==2?2u:distance==0?0u:1u;
                pic(TX_MODE0_SELECTED+mode*3u+variant,MENU_BG_W/2,350+k*26);
            }
            if(leaving) {frame_end();continue;}
            if(pads.pad[0].pressed&SAT_PAD_UP) {selected=selected?selected-1u:MODES-1u;idle=0;sfx(SFX_UPDOWN);}
            if(pads.pad[0].pressed&SAT_PAD_DOWN) {selected=(selected+1u)%MODES;idle=0;sfx(SFX_UPDOWN);}
            if((pads.pad[0].pressed&START_BUTTONS) && mode_playable(selected,&pads)) {
                sfx(SFX_CONFIRM);
                if(selected==MODE_OPTION)option=1;
                else if(selected==MODE_THEATER) {option=7;theater_row=0;backdrop_show(0);}
                else leaving=2u;
            }
            frame_end();
        }
    }
}

/* ---- run results ---- */

static void digits(char* out,unsigned value,unsigned width) {
    for(unsigned i=width;i-->0;value/=10u)out[i]=(char)('0'+value%10u);
}

enum { NAME_W=96, NAME_H=16, NAME_HEAD=48 };
static sat_result_t load_names(void);
static void draw_name(unsigned id,int bg_cx,int plate_y);

/* After the tenth ladder fight: the original plays the winner's ending movie and the staff roll
 * (modes.md#arcade-ending-and-staff-roll); this port shows a closing screen until START. */
static void ending_flow(void) {
    pads_t pads;
    SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
    SAT_PANIC_IF_ERROR(load_names());
    backdrop_show(1);
    fade(0);
    for(unsigned f=0,t0=g_now;f<3600u;f=g_now-t0) {
        frame_begin(&pads);
        rect(0,296,SCREEN_W,SCREEN_H-296,CODE_BLACK);
        text(2,"CONGRATULATIONS!",MENU_BG_W/2,316);
        /* The name masks are black, made for the select screen's light plates. */
        rect((MENU_BG_W/2-NAME_W/2)*2,346,NAME_W*2,NAME_H,CODE_WHITE);
        draw_name(g_arg[ARG_PICK0]==T3_LADDER_TRUE_OGRE?T3_LADDER_OGRE:g_arg[ARG_PICK0],MENU_BG_W/2,346);
        text(0,"THE KING OF IRON FIST TOURNAMENT 3",MENU_BG_W/2,386);
        text(1,"MADE USING celsowm/libsaturn",MENU_BG_W/2,410);
        frame_end();
        if(f>60u && (pads.pad[0].pressed&START_BUTTONS))break;
    }
    for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
        fade(-(int)(f*255/FADE_FRAMES));
        frame_begin(&pads);
        frame_end();
    }
}

/* The ranking row a new record left for the name entry: page 0 (time, row = the character) or 1 (survivors, row =
 * the index); page -1 for none. */
static int8_t g_entry_page=-1,g_entry_row=-1;
static uint8_t g_entry_character;
static t3_run_records_t g_entry_records;   /* the records with the new row, for the ranking */

/* After a survival loss or the tenth time attack win: the wins or the time, until START. */
/* Track 6, once the screen's files are read: a data read stops CD audio. */
static void result_music(void) {
#if defined(T3_RESULT_CDDA_SECTORS)
    if(!(g_arg[4]&ARG_MUSIC_OFF))(void)t3_result_cdda_start();
#endif
}

static void result_flow(void) {
    pads_t pads;
    const int survival=((g_arg[4]>>2)&3u)==1u;
    const unsigned seconds=((unsigned)g_arg[6]<<8)|g_arg[7];
    char line[16]={0};
    SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
    backdrop_show(1);
    fade(0);
    result_music();
    if(survival) {
        __builtin_memcpy(line,"WINS 000",9);
        digits(line+5,g_arg[ARG_WINS],g_arg[ARG_WINS]>=100u?3u:2u);
        if(g_arg[ARG_WINS]<100u)line[7]=0;
    }
    else {__builtin_memcpy(line,"TIME 00:00",11);digits(line+5,(seconds/60u)%100u,2);digits(line+8,seconds%60u,2);}
    /* The best results live in the internal backup (run_records.h); a missing or full backup shows this run alone. A
     * Time Attack result is always a completed run: a loss repeats the stage. */
    t3_run_records_t records={0};
    (void)t3_run_save_load(&records,g_save_workspace,sizeof g_save_workspace);
    const unsigned who=g_arg[ARG_PICK0]<T3_RUN_CHARACTERS?g_arg[ARG_PICK0]:0u;
    int row=-1;
    const int new_record=survival?t3_run_records_survival_row(&records,g_arg[5],who,&row):
                                  t3_run_records_attack_row(&records,seconds,1,who,&row);
    /* A row that takes a name opens the ranking on its page with the name entry. */
    g_entry_page=(int8_t)(row<0?-1:survival?1:0);g_entry_row=(int8_t)row;g_entry_character=(uint8_t)who;
    g_entry_records=records;
    if(new_record||(survival?g_arg[5]:seconds))(void)t3_run_save_store(&records,g_save_workspace,sizeof g_save_workspace);
    char best[16]={0};
    if(survival) {__builtin_memcpy(best,"BEST 000",9);digits(best+5,records.survival_wins,3);}
    else if(records.attack_seconds) {
        __builtin_memcpy(best,"BEST 00:00",11);
        digits(best+5,(records.attack_seconds/60u)%100u,2);digits(best+8,records.attack_seconds%60u,2);
    }
    for(unsigned f=0,t0=g_now;f<1800u;f=g_now-t0) {
        frame_begin(&pads);
        rect(0,296,SCREEN_W,SCREEN_H-296,CODE_BLACK);
        text(2,survival?"SURVIVAL RESULT":"TIME ATTACK RESULT",MENU_BG_W/2,330);
        text(0,line,MENU_BG_W/2,370);
        if(best[0])text(1,best,MENU_BG_W/2,394);
        if(new_record && ((g_now>>3)&1u))text(2,"NEW RECORD",MENU_BG_W/2,418);
        frame_end();
        if(pads.pad[0].pressed&START_BUTTONS)break;
    }
}


/* ---- ranking (ranking.ovl, modes.md#ranking-screen) ----
 * Three pages: each character's fastest Time Attack, the ten longest Survival runs, and character usage. The
 * original scrolls a long list and holds each group of five rows 150 frames, rank 1-5 last; this keeps the
 * grouping and the order; the list slides one group down in 24 frames instead of scrolling 12 pixels a frame.
 * START leaves. */
enum { RANK_ROWS=5,RANK_HOLD=150,RANK_MAX=32,RANK_SLIDE=24 };
typedef struct {uint8_t id,slot;uint32_t value;} rank_row_t;   /* slot: the survivor index */

static unsigned rank_page(unsigned page,const t3_run_records_t* rec,rank_row_t* rows) {
    unsigned n=0;
    if(page==1) {
        for(unsigned i=0;i<T3_RUN_SURVIVORS;++i)if(rec->survivor_wins[i])rows[n++]=(rank_row_t){rec->survivor_character[i],(uint8_t)i,rec->survivor_wins[i]};
        return n;
    }
    for(unsigned c=0;c<T3_RUN_CHARACTERS;++c) {
        const uint32_t v=page==0?rec->character_seconds[c]:g_unlocks.usage[c];
        if(c<10u||v)rows[n++]=(rank_row_t){(uint8_t)c,0,page==0&&!v?0xFFFFFFFFu:v};
    }
    for(unsigned i=1;i<n;++i) {   /* stable insertion sort: seconds ascending, usage descending */
        const rank_row_t r=rows[i];unsigned j=i;
        while(j&&(page==0?rows[j-1].value>r.value:rows[j-1].value<r.value)) {rows[j]=rows[j-1];--j;}
        rows[j]=r;
    }
    return n;
}

/* The pages' header pictures (ranking.ovl's archive, scripts/pack_ranking_art.py): three 352 x 45 banners, read once
 * in the dark into the two portrait slots (the portraits are not shown here; the select reloads them), 60 sprite
 * colours each, drawn 2x across above the rows. Without them, the page title in text. */
enum { RANK_HEAD_W=352,RANK_HEAD_H=45,RANK_HEAD_COLOURS=60,RANK_HEAD_Y=283,
       RANK_HEAD_TEXELS=RANK_HEAD_W*RANK_HEAD_H,RANK_HEAD_BLOCK=RANK_HEAD_COLOURS*2+RANK_HEAD_TEXELS };
/* The ranking's backdrop (ranking.ovl FUN_800C390C, FUN_800C3AAC): the original draws one stage of the cycle 0-12
 * (skipping 5, 6, 7 and 12) with the camera circling it at radius 5,000, 3 angle units a frame. Here the stage's
 * panorama (STGnn.BIN, the fight's VDP2 cells) turns on NBG0 at the same rate, 2,048 columns a turn; the floor and
 * the stage's models are not drawn. Its cells take VDP2 VRAM from 0 (the baked backdrop) and its names bank B1 (the
 * select's tiles, which the select reloads); its 16 palettes move from colour RAM bank 7 (the sprites') to bank 3.
 * The cycle position is the total of the usage counts, which grows by one every run. */
enum { RANK_STAGE_NAMES=0x68000,RANK_STAGE_PAGE=0x4000,RANK_STAGE_BANK=3,
       RANK_STAGE_ZOOM=0x28000,               /* 2.5: about 50 degrees across 704 dots, rows and columns alike */
       RANK_STAGE_HORIZON=234,                /* the panorama row at tangent 0 (T3_STAGE_TAN_TOP x 293 rows) */
       RANK_STAGE_CHUNK=sizeof g_io/SAT_CD_SECTOR_BYTES*SAT_CD_SECTOR_BYTES };
static sat_result_t rank_stage_load(unsigned usage_total) {
    static const uint8_t cycle[9]={0,1,2,3,4,8,9,10,11};
    const unsigned stage=cycle[usage_total%9u];
    char name[]="STG00.BIN";
    name[3]=(char)('0'+stage/10u);name[4]=(char)('0'+stage%10u);
    SAT_TRY(read_file(name,0,g_io,T3_STAGE_HEAD_BYTES));
    const uint8_t* head=g_io;
    #define HEAD_WORD(i) (((uint32_t)head[4*(i)]<<24)|((uint32_t)head[4*(i)+1]<<16)|((uint32_t)head[4*(i)+2]<<8)|head[4*(i)+3])
    const uint32_t chars=HEAD_WORD(T3_STAGE_WORD_CHARS);
    if(HEAD_WORD(T3_STAGE_WORD_MAGIC)!=T3_STAGE_MAGIC || HEAD_WORD(T3_STAGE_WORD_VERSION)!=T3_STAGE_CELL_VERSION ||
       !chars || chars>T3_STAGE_MAX_CHARS)return SAT_ERR_VERSION;
    const uint16_t back=(uint16_t)HEAD_WORD(T3_STAGE_WORD_BACK);
    #undef HEAD_WORD
    SAT_TRY(sat_vdp2_palette_upload((const uint16_t*)(g_io+T3_STAGE_PICTURE_PALETTE_AT),256,RANK_STAGE_BANK*256u));
    SAT_TRY(sat_vdp2_back_color_set(back));
    for(uint32_t done=0;done<chars*32u;) {
        uint32_t part=chars*32u-done;
        if(part>RANK_STAGE_CHUNK)part=RANK_STAGE_CHUNK;
        SAT_TRY(read_file(name,T3_STAGE_CHARS_AT+done,g_io,part));
        SAT_TRY(sat_vdp2_vram_write_words(done/2u,(const uint16_t*)g_io,part/2u));
        done+=part;
    }
    /* The four name pages: cleared (character 0 is transparent), then each row of 256 two-word names cut into its
     * four 64-name page rows, the palette number moved to bank 3. */
    __builtin_memset(g_io,0,RANK_STAGE_PAGE);
    for(unsigned page=0;page<4u;++page)
        SAT_TRY(sat_vdp2_vram_write_words((RANK_STAGE_NAMES+page*RANK_STAGE_PAGE)/2u,(const uint16_t*)g_io,RANK_STAGE_PAGE/2u));
    enum { ROW_BYTES=T3_STAGE_PANO_COLUMNS/8u*4u,CELL_ROWS=T3_STAGE_PANO_ROWS/8u };
    SAT_TRY(read_file(name,T3_STAGE_NAMES_AT,g_io,T3_STAGE_NAMES_BYTES));
    uint16_t* names=(uint16_t*)g_io;
    for(unsigned i=0;i<T3_STAGE_NAMES_BYTES/4u;++i) {
        const unsigned palette=names[2*i]&0x7Fu;
        if(palette>=T3_STAGE_PALETTE_NUMBER)
            names[2*i]=(uint16_t)((names[2*i]&~0x7Fu)|(palette-T3_STAGE_PALETTE_NUMBER+RANK_STAGE_BANK*16u));
    }
    for(unsigned row=0;row<CELL_ROWS;++row)
        for(unsigned page=0;page<4u;++page)
            SAT_TRY(sat_vdp2_vram_write_words((RANK_STAGE_NAMES+page*RANK_STAGE_PAGE+row*(RANK_STAGE_PAGE/64u))/2u,
                                              names+(row*ROW_BYTES+page*(RANK_STAGE_PAGE/64u))/2u,RANK_STAGE_PAGE/64u/2u));
    sat_vdp2_layer_config_t layer;
    sat_vdp2_layer_config_default(SAT_VDP2_NBG0,&layer);
    layer.pattern_name_words=2;layer.plane_pages_x=2;
    layer.color_mode=SAT_VDP2_COLOR_MODE_16;
    layer.char_bank_mask=SAT_VDP2_BANK_A0|SAT_VDP2_BANK_A1;
    for(unsigned plane=0;plane<4u;++plane)layer.plane_address[plane]=RANK_STAGE_NAMES+(plane&1u)*2u*RANK_STAGE_PAGE;
    layer.priority=2;layer.transparent=1;
    SAT_TRY(sat_vdp2_layer_configure(&layer));
    return sat_vdp2_layer_set_zoom(SAT_VDP2_NBG0,
                                   (uint32_t)((uint64_t)RANK_STAGE_ZOOM*DISPLAY_W/SCREEN_W),RANK_STAGE_ZOOM);
}

/* The view `frames` after the ranking began: 3 of 4,096 angle units a frame is 1.5 columns (16.16; the 32-bit wrap
 * is a whole number of turns), the horizon just under the header. */
static unsigned g_rank_t0;
static int g_rank_stage;
static void rank_stage_turn(void) {
    if(!g_rank_stage)return;
    const uint32_t frames=g_now-g_rank_t0;
    const int32_t x=(int32_t)((frames*(3u*T3_STAGE_PANO_COLUMNS*0x10000u/4096u))&(T3_STAGE_PANO_COLUMNS*0x10000u-1u));
    const int32_t y=(int32_t)((RANK_STAGE_HORIZON<<16)-(int32_t)(((uint64_t)RANK_HEAD_Y<<32)/RANK_STAGE_ZOOM));
    (void)sat_vdp2_layer_set_scroll(SAT_VDP2_NBG0,x,y);
}

static int g_rank_heads;
static uint8_t g_team_faces_ready;   /* defined with the team faces */
static int g_spin_loaded,g_small_loaded;   /* defined with Tekken Ball's pictures */
static void rank_heads_load(void) {
#if defined(T3_RANKING_ART)
    _Static_assert(3u*RANK_HEAD_COLOURS<=GLOW_P1-SLOT_A,"the headers' colours fit the portrait slots' codes");
    _Static_assert(3u*RANK_HEAD_TEXELS<=2u*PORT_BYTES && RANK_HEAD_TEXELS%8u==0u,"the headers fit both portrait slots");
    g_rank_heads=0;
    if(g_port_tex[1].srca!=g_port_tex[0].srca+PORT_BYTES/8u)return;   /* the slots must follow each other */
    if(read_file("RANKHEAD.BIN",0,g_io,3u*RANK_HEAD_BLOCK)!=SAT_OK)return;
    g_team_faces_ready=0;g_spin_loaded=-1;g_small_loaded=-1;   /* the slots held these */
    for(unsigned page=0;page<3u;++page) {
        uint8_t* block=g_io+page*RANK_HEAD_BLOCK;
        uint8_t* pixels=block+RANK_HEAD_COLOURS*2;
        const unsigned code=SLOT_A+page*RANK_HEAD_COLOURS;
        for(unsigned i=0;i<RANK_HEAD_TEXELS;++i)if(pixels[i])pixels[i]=(uint8_t)(pixels[i]+code-1u);
        uint16_t palette[RANK_HEAD_COLOURS];
        __builtin_memcpy(palette,block,sizeof palette);
        if(sat_vdp2_palette_upload(palette,RANK_HEAD_COLOURS,(uint16_t)(SPR_BANK*256u+code))!=SAT_OK ||
           sat_vdp1_vram_write((uint32_t)g_port_tex[0].srca*8u+page*RANK_HEAD_TEXELS,pixels,RANK_HEAD_TEXELS)!=SAT_OK)return;
    }
    g_rank_heads=1;
#endif
}
static void rank_header(unsigned page,const char* title) {
    rank_stage_turn();
    if(g_rank_heads) {
        const sat_vdp1_texture_t head={(uint16_t)(g_port_tex[0].srca+page*RANK_HEAD_TEXELS/8u),RANK_HEAD_W,RANK_HEAD_H,
                                       SPR_BANK,1,SAT_VDP1_TEXTURE_INDEXED8};
        (void)sprite_screen(&head,SCREEN_W/2,RANK_HEAD_Y+RANK_HEAD_H/2,RANK_HEAD_W*2,RANK_HEAD_H,0);   /* centre */
        return;
    }
    text(2,title,MENU_BG_W/2,302);
}

/* One group of five rows (and, while `slide` > 0, the group below it sliding out). `mark` is the row index drawn in
 * the highlight colour, -1 for none; `entry` is that row's name while it is being entered. */
static void rank_group(unsigned page,const t3_run_records_t* rec,const rank_row_t* rows,unsigned n,unsigned g,int slide,
                       unsigned usage_total,int mark,const char* entry) {
    for(unsigned pass=0;pass<2u;++pass) {
        const unsigned grp=g+pass;
        if(pass&&!slide)break;
        for(unsigned k=0;k<RANK_ROWS;++k) {
            const unsigned i=grp*RANK_ROWS+k;
            if(i>=n)break;
            const int y=330+(int)k*22-slide+(pass?(int)(RANK_ROWS*22u):0);
            if(y<326||y>SCREEN_H-NAME_H)continue;
            const unsigned colour=(int)i==mark?2u:1u;
            char line[12]={0};
            digits(line,i+1u,2);line[2]=0;
            text(colour,line,36,y);
            rect((130-NAME_W/2)*2,y,NAME_W*2,NAME_H,CODE_WHITE);
            draw_name(rows[i].id==T3_LADDER_TRUE_OGRE?T3_LADDER_OGRE:rows[i].id,130,y);
            /* The entered name: the survivor's, or the character's time record's. */
            const char* name=(int)i==mark&&entry?entry:page==1?rec->survivor_name[rows[i].slot]:
                             page==0?rec->character_name[rows[i].id<T3_RUN_CHARACTERS?rows[i].id:0]:0;
            if(name&&name[0]) {
                char three[4]={name[0],name[1],name[2],0};
                text(colour,three,205,y);
            }
            if(page==0) {
                if(rows[i].value==0xFFFFFFFFu)__builtin_memcpy(line,"--:--",6);
                else {digits(line,(rows[i].value/60u)%100u,2);line[2]=':';digits(line+3,rows[i].value%60u,2);}
            } else if(page==1) {
                digits(line,rows[i].value,3);
            } else {
                const unsigned tenths=usage_total?(rows[i].value*1000u+usage_total/2u)/usage_total:0u;
                if(tenths>=1000u){__builtin_memcpy(line,"100%",5);}
                else {digits(line,tenths/10u,2);line[2]='.';line[3]=(char)('0'+tenths%10u);line[4]='%';line[5]=0;}
            }
            text(colour,line,270,y);
        }
    }
}

/* The name entry on the record's page (ranking.ovl FUN_800C3480): left and right move through the 40 symbols (held:
 * every 4 frames after 20; the original uses the pad's repeat), a face button enters one, `<` steps back, `=` ends.
 * 3,000 frames, shown in seconds. START takes the character's name. GON unlocks Gon. The name is saved, and 120
 * frames later the ranking ends. */
static void rank_entry(unsigned page,t3_run_records_t* rec,const rank_row_t* rows,unsigned n,unsigned usage_total) {
    pads_t pads;
    int mark=-1;
    for(unsigned i=0;i<n;++i)
        if(page==1?(int)rows[i].slot==g_entry_row:(int)rows[i].id==g_entry_row){mark=(int)i;break;}
    if(mark<0)return;
    t3_name_entry_t e;
    t3_name_entry_init(&e,t3_fighter_name(g_entry_character));
    int gon=0,done=0;
    unsigned held=0,after=0;
    static const char* const titles[2]={"CHARACTER TIME RECORDS","GREATEST SURVIVORS"};
    for(unsigned f=0,t0=g_now;;f=g_now-t0) {
        frame_begin(&pads);
        if(!done) {
            const uint16_t dir=pads.pad[0].held&(SAT_PAD_LEFT|SAT_PAD_RIGHT);
            held=dir?held+1u:0u;
            const int step=!dir||(held!=1u&&(held<20u||(held-20u)%4u))?0:(dir&SAT_PAD_RIGHT)?1:-1;
            if(pads.pad[0].pressed&SAT_PAD_START){t3_name_entry_default(&e);done=1;}
            else if(f>=T3_NAME_ENTRY_FRAMES){t3_name_entry_timeout(&e);done=1;}
            else done=t3_name_entry_step(&e,step,(pads.pad[0].pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z))!=0,&gon);
            if(e.moved)sfx(SFX_UPDOWN);
            if(e.pressed)sfx(SFX_CONFIRM);
            if(done) {
                char* name=page==1?rec->survivor_name[g_entry_row]:rec->character_name[g_entry_row];
                for(unsigned k=0;k<T3_RUN_NAME;++k)name[k]=e.name[k];
                (void)t3_run_save_store(rec,g_save_workspace,sizeof g_save_workspace);
                if(gon && !(g_unlocks.unlocked&(1u<<T3_UNLOCK_GON))) {
                    g_unlocks.unlocked|=1u<<T3_UNLOCK_GON;
                    (void)t3_unlock_save_store(&g_unlocks,g_save_workspace,sizeof g_save_workspace);
                }
                after=g_now;
            }
        }
        rect(0,296,SCREEN_W,SCREEN_H-296,CODE_BLACK);
        rank_header(page,titles[page]);
        if(!done) {
            char seconds[4]={0};
            const unsigned left=(T3_NAME_ENTRY_FRAMES-(f<T3_NAME_ENTRY_FRAMES?f:T3_NAME_ENTRY_FRAMES)+59u)/60u;
            digits(seconds,left,2);
            text(0,seconds,330,302);
        }
        rank_group(page,rec,rows,n,(unsigned)mark/RANK_ROWS,0,usage_total,mark,e.name);
        frame_end();
        if(done && g_now-after>=120u)break;
    }
}

static void ranking_flow(void) {
    pads_t pads;
    t3_run_records_t rec={0};
    /* A new record's ranking shows the records the result just made, saved or not (a missing or full backup). */
    if(g_entry_page>=0)rec=g_entry_records;
    else (void)t3_run_save_load(&rec,g_save_workspace,sizeof g_save_workspace);
    unsigned usage_total=0;
    for(unsigned c=0;c<T3_RUN_CHARACTERS;++c)usage_total+=g_unlocks.usage[c];
    /* The result's picture is on screen: the stage's cells go over it in the dark. */
    fade(-255);
    {pads_t dark;frame_begin(&dark);frame_end();}
    backdrop_show(0);
    g_rank_stage=rank_stage_load(usage_total)==SAT_OK;
    if(!g_rank_stage) {   /* no stage pack: the title picture */
        SAT_PANIC_IF_ERROR(backdrop_layer());
        SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
    }
    g_rank_t0=g_now;
    SAT_PANIC_IF_ERROR(load_names());
    rank_heads_load();   /* after the names: their upload writes the whole master palette */
    backdrop_show(1);
    fade(0);
    static const char* const titles[3]={"CHARACTER TIME RECORDS","GREATEST SURVIVORS","CHARACTER USAGE"};
    if(g_entry_page>=0) {
        /* A new record: its page, scrolled to its row, takes the name; then the screen ends. */
        rank_row_t rows[RANK_MAX];
        const unsigned page=(unsigned)g_entry_page,n=rank_page(page,&rec,rows);
        rank_entry(page,&rec,rows,n,usage_total);
        g_entry_page=-1;
    } else for(unsigned page=0;page<3u;++page) {
        rank_row_t rows[RANK_MAX];
        const unsigned n=rank_page(page,&rec,rows);
        const unsigned groups=(n+RANK_ROWS-1u)/RANK_ROWS;
        for(unsigned g=groups;g-->0;) {   /* the last group first, ranks 1-5 last */
            for(unsigned f=0,t0=g_now;f<RANK_HOLD;f=g_now-t0) {
                frame_begin(&pads);
                rect(0,296,SCREEN_W,SCREEN_H-296,CODE_BLACK);
                rank_header(page,titles[page]);
                /* Between groups the list slides down by five rows: the group above comes in, the one below leaves. */
                const int slide=(g+1u<groups&&f<RANK_SLIDE)?(int)(RANK_ROWS*22u)-(int)(f*RANK_ROWS*22u/RANK_SLIDE):0;
                rank_group(page,&rec,rows,n,g,slide,usage_total,-1,0);
                frame_end();
                if(f>20u&&(pads.pad[0].pressed&START_BUTTONS)) {page=3;g=0;break;}
            }
        }
    }
    for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
        fade(-(int)(f*255/FADE_FRAMES));
        frame_begin(&pads);
        rank_stage_turn();
        frame_end();
    }
    if(g_rank_stage) {   /* the baked pictures again, in the dark */
        g_rank_stage=0;
        backdrop_show(0);
        SAT_PANIC_IF_ERROR(backdrop_layer());
        SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(SAT_COLOR_BLACK));
        SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
    }
}

/* Team Battle result screen (state 12, FUN_800EF4AC) */
#define TEAM_RESULT_MAX_FIGHTS 15
enum { TEAM_FACE_COUNT=20,TEAM_FACE_W=32,TEAM_FACE_H=54,
       TEAM_FACE_TEXELS=TEAM_FACE_W*TEAM_FACE_H,TEAM_FACE_COLOURS=63,
       TEAM_FACE_HEADER=8+TEAM_FACE_COLOURS*2,TEAM_FACES_PER_SLOT=TEAM_FACE_COUNT/2 };
static sat_vdp1_texture_t g_team_faces[TEAM_FACE_COUNT];
static uint16_t g_team_face_palette[TEAM_FACE_COLOURS];
static uint8_t g_team_faces_ready;

static sat_result_t team_faces_load(void) {
    SAT_TRY(read_file("TEAMFACE.BIN",0,g_io,TEAM_FACE_HEADER+TEAM_FACE_COUNT*TEAM_FACE_TEXELS));
    static const uint8_t magic[8]={'T','3','T','F','0','0','0','2'};
    for(unsigned i=0;i<8;++i)if(g_io[i]!=magic[i])return SAT_ERR_VERSION;
    for(unsigned i=0;i<TEAM_FACE_COLOURS;++i)g_team_face_palette[i]=(uint16_t)be16(g_io+8+2u*i);
    /* g_pal too: a later sat_tex_upload_indexed8 writes the whole master palette back to colour RAM. */
    __builtin_memcpy(g_pal+8,g_team_face_palette,sizeof g_team_face_palette);
    SAT_TRY(sat_vdp2_palette_upload(g_team_face_palette,TEAM_FACE_COLOURS,SPR_BANK*256u+8u));
    /* The 704-wide VDP1 framebuffer is indexed, so the portraits share a
     * palette and reuse the two unused large-portrait slots. */
    _Static_assert(TEAM_FACES_PER_SLOT*TEAM_FACE_TEXELS<=PORT_BYTES,"team faces fit portrait slots");
    for(unsigned side=0;side<2;++side)
        SAT_TRY(sat_vdp1_vram_write((uint32_t)g_port_tex[side].srca*8u,
                g_io+TEAM_FACE_HEADER+side*TEAM_FACES_PER_SLOT*TEAM_FACE_TEXELS,
                TEAM_FACES_PER_SLOT*TEAM_FACE_TEXELS));
    for(unsigned i=0;i<TEAM_FACE_COUNT;++i) {
        const unsigned side=i/TEAM_FACES_PER_SLOT,slot=i%TEAM_FACES_PER_SLOT;
        g_team_faces[i]=(sat_vdp1_texture_t){(uint16_t)(g_port_tex[side].srca+slot*TEAM_FACE_TEXELS/8u),
                                             TEAM_FACE_W,TEAM_FACE_H,SPR_BANK,1,SAT_VDP1_TEXTURE_INDEXED8};
    }
    g_team_faces_ready=1;
    return SAT_OK;
}

static void team_face(unsigned id,int x,int y) {
    id=t3_select_face(id);
    if(id>=TEAM_FACE_COUNT || !g_team_faces_ready)return;
    (void)sprite_screen(&g_team_faces[id],(int16_t)(x*2),(int16_t)y,
                                        TEAM_FACE_W*2,TEAM_FACE_H,0);
}

static void team_face_small(unsigned id,int x,int y) {
    id=t3_select_face(id);
    if(id>=TEAM_FACE_COUNT || !g_team_faces_ready)return;
    (void)sprite_screen(&g_team_faces[id],(int16_t)(x*2),(int16_t)y,26,28,0);
}

static void team_face_defeated(unsigned id,int x,int y) {
    id=t3_select_face(id);
    if(id>=TEAM_FACE_COUNT || !g_team_faces_ready)return;
    const int cx=x*2;
    const sat_scaled_sprite_cmd_t cmd={(int16_t)dx(cx-TEAM_FACE_W-SCREEN_W/2),
        (int16_t)(y-TEAM_FACE_H/2-SCREEN_H/2),(int16_t)(dx(cx+TEAM_FACE_W-SCREEN_W/2)-1),
        (int16_t)(y+TEAM_FACE_H/2-1-SCREEN_H/2),&g_team_faces[id],0,SAT_SPRITE_FLAG_MESH};
    (void)sat_draw_sprite_scaled(&cmd);
}

#if defined(T3_VS_SCREEN)
/* The team overlay belongs to the VS screen, before the next program loads.
 * Fighters still waiting precede those already defeated. */
static void team_vs_overlay(void) {
    SAT_PANIC_IF_ERROR(team_faces_load());
    SAT_PANIC_IF_ERROR(t3_vs_screen_team(&g_team_handoff,g_io+TEAM_FACE_HEADER,g_team_face_palette));
}
#endif
typedef struct {
    unsigned p1_member;
    unsigned p2_member;
    unsigned p1_index;
    unsigned p2_index;
    int winner;  /* 0 = p1, 1 = p2, -1 = draw */
} team_fight_record_t;

/* A line between two points in the 352-wide units. */
static void result_segment(int xa,int ya,int xb,int yb,unsigned code) {
    const sat_line_cmd_t line={(int16_t)dx(xa*2-SCREEN_W/2),(int16_t)(ya-SCREEN_H/2),
        (int16_t)dx(xb*2-SCREEN_W/2),(int16_t)(yb-SCREEN_H/2),(uint16_t)code,0};
    (void)sat_vdp1_draw_line(&line);
}

/* The original's frames and banner are translucent over the title picture: a one-colour sprite through the
 * VDP1 mesh (the colour calculation does not apply to this hi-res screen: no blend was seen). */
enum { RESULT_CODE_TINT=CODE_ARROW, RESULT_SLOT_FRAME=3, RESULT_SLOT_BANNER=4 };
static sat_vdp1_texture_t g_result_solid[2];
static void result_glass(int x,int y,int w,int h,unsigned tint,unsigned slot) {
    const int xa=dx(x-SCREEN_W/2),xb=dx(x+w-SCREEN_W/2)-1;
    const sat_scaled_sprite_cmd_t cmd={(int16_t)xa,(int16_t)(y-SCREEN_H/2),(int16_t)xb,
        (int16_t)(y+h-1-SCREEN_H/2),&g_result_solid[tint],0,SAT_SPRITE_FLAG_MESH};
    (void)slot;
    (void)sat_draw_sprite_scaled(&cmd);
}
/* A picture of group 4, centred on bg_cx. */
static void result_text(unsigned id,int bg_cx,int y) {pic(id,bg_cx,y);}

static void result_leave(void) {
    g_pal[CODE_ARROW]=(uint16_t)w555(31,31,0);
    (void)sat_vdp2_palette_upload(g_pal+CODE_ARROW,1,(uint16_t)(SPR_BANK*256u+CODE_ARROW));
}

static int team_result_flow(void) {
    pads_t pads;
#if defined(T3_TEAM_RESULT_ART)
    SAT_PANIC_IF_ERROR(load_backdrop("TEAMBG.BIN"));   /* the original's banner over its gradient */
#else
    SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
#endif
    /* Reconstruct each actual pairing from the recorded bout outcomes. */
    t3_team_data_t team_data={0};
    unsigned p1_members=0, p2_members=0;
    team_fight_record_t fights[TEAM_RESULT_MAX_FIGHTS]={0};
    unsigned num_fights=0;

    p1_members=g_team_handoff.size[0];p2_members=g_team_handoff.size[1];
    team_data.human_mask=g_team_handoff.human_mask;
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<g_team_handoff.size[side] && i<8;++i)
        team_data.member[side][i]=g_team_handoff.key[side][i]>>2;
    unsigned indexes[2]={0,0};
    for(unsigned f=0;f<g_team_handoff.round && f<TEAM_RESULT_MAX_FIGHTS && indexes[0]<p1_members && indexes[1]<p2_members;++f) {
        unsigned outcome=(g_team_handoff.outcomes[f>>2]>>((f&3u)*2u))&3u;
        fights[f].p1_member=team_data.member[0][indexes[0]];
        fights[f].p2_member=team_data.member[1][indexes[1]];
        fights[f].p1_index=indexes[0];fights[f].p2_index=indexes[1];
        fights[f].winner=outcome==1?0:outcome==2?1:-1;
        if(outcome==1 || outcome==3)++indexes[1];
        if(outcome==2 || outcome==3)++indexes[0];
        ++num_fights;
    }

    /* Calculate result message */
    char msg[32]={0};
    int human_mask = team_data.human_mask;
    unsigned p1_wins = 0, p2_wins = 0;
    for(unsigned f=0; f<num_fights; ++f) {
        if(fights[f].winner == 0) p1_wins++;
        else if(fights[f].winner == 1) p2_wins++;
    }

    p1_wins=g_team_handoff.size[0]-g_team_handoff.index[0];
    p2_wins=g_team_handoff.size[1]-g_team_handoff.index[1];
    if(human_mask==1) {
        /* Side 0 is human */
        if(p1_wins > p2_wins) __builtin_memcpy(msg, "YOU WIN!", 9);
        else if(p1_wins < p2_wins) __builtin_memcpy(msg, "YOU LOSE!", 10);
        else __builtin_memcpy(msg, "DRAW GAME", 10);
    } else if(human_mask==2) {
        /* Side 1 is human */
        if(p2_wins > p1_wins) __builtin_memcpy(msg, "YOU WIN!", 9);
        else if(p2_wins < p1_wins) __builtin_memcpy(msg, "YOU LOSE!", 10);
        else __builtin_memcpy(msg, "DRAW GAME", 10);
    } else {
        /* Two humans or demo */
        if(p1_wins > p2_wins) __builtin_memcpy(msg, "PLAYER-1 WINS!", 15);
        else if(p1_wins < p2_wins) __builtin_memcpy(msg, "PLAYER-2 WINS!", 15);
        else __builtin_memcpy(msg, "DRAW GAME", 10);
    }

    /* Only the pictures this result shows go to VDP1 VRAM (the whole group would not fit beside the faces). */
    text_palettes(4);
    {
        const unsigned verdict=msg[4]=='W'?TX_TR_WIN:msg[4]=='L'?TX_TR_LOSE:msg[0]=='D'?TX_TR_DRAW:
                               msg[7]=='1'?TX_TR_P1WINS:TX_TR_P2WINS;
        unsigned need[8+TEAM_RESULT_MAX_FIGHTS],count=0;
        need[count++]=TX_TR_TITLE;need[count++]=TX_TR_VS;need[count++]=verdict;
        need[count++]=(team_data.human_mask&1)?TX_TR_P1:TX_TR_CPU;
        need[count++]=(team_data.human_mask&2)?TX_TR_P2:TX_TR_CPU;
        for(unsigned i=0;i<p1_members+p2_members-1u && i<TEAM_RESULT_MAX_FIGHTS;++i)need[count++]=TX_TR_NUM1+i;
        for(unsigned k=0;k<count;++k) {
            const unsigned id=need[k];
            if(k==4u && id==need[3])continue;   /* CPU against CPU: one picture */
            SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&g_tx[id],g_text_data[id]+6,
                (uint16_t)be16(g_text_data[id]+2),(uint16_t)be16(g_text_data[id]+4),g_pal,SPR_BANK));
        }
    }

    SAT_PANIC_IF_ERROR(cache_portraits());
    SAT_PANIC_IF_ERROR(team_faces_load());
    {
        uint8_t texels[64];
        g_pal[RESULT_CODE_TINT]=(uint16_t)w555(12,8,1);   /* Tekken Ball's arrow colour, put back on leaving */
        (void)sat_vdp2_palette_upload(g_pal+RESULT_CODE_TINT,1,(uint16_t)(SPR_BANK*256u+RESULT_CODE_TINT));
        {
            __builtin_memset(texels,CODE_BLACK,sizeof texels);
            SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&g_result_solid[0],texels,8,8,g_pal,SPR_BANK));
            __builtin_memset(texels,RESULT_CODE_TINT,sizeof texels);
            SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&g_result_solid[1],texels,8,8,g_pal,SPR_BANK));
        }
    }
    backdrop_show(1);
    fade(0);
    result_music();

    /* Result presentation state */
    int msg_visible = 1;
    int msg_slide = -30;  /* Starts off-screen, slides in over 30 frames */
    int msg_timer = 0;
    int fight_replay_idx = 0;
    int fight_replay_timer = 0;
    int fight_replay_state = 0;  /* 0 = drawing line, 1 = showing portraits */

    /* Sound for message slide-in (0x50F4) */
    int msg_sound_played = 0;

    for(unsigned f=0,t0=g_now;f<1800u;f=g_now-t0) {
        frame_begin(&pads);
        /* The original's layout (docs/reference/ps1-team-result.png, 368 x 480) in this screen's 352 x 448. */
        result_text(TX_TR_TITLE,MENU_BG_W/2,37);
        const int row_h=59,row1=93;
        const int row2=(192+30*(5-(int)((p1_members+p2_members+1u)/3u)))*448/480;
        for(unsigned side=0;side<2;++side) {
            const unsigned count=side?p2_members:p1_members;
            const int y=side?row2:row1;
            const char* name=side?((team_data.human_mask&2)?"PLAYER 2":"CPU"):((team_data.human_mask&1)?"PLAYER 1":"CPU");
            /* the label's stripe, brightest at the label and fading away from it (the original's gradient) */
            for(int k=0;k<5;++k) {
                const unsigned code=side?(k<3?CODE_GOLD:k<4?CODE_P1_HI:CODE_GREY):(k<2?CODE_P1:k<4?CODE_P1_HI:CODE_GREY);
                rect(side?MENU_BG_W*2-300+k*60:(int)k*60,side?y+row_h+10:y-17,60,6,
                     side?code:(unsigned)(code));
            }
            const unsigned label=side?((team_data.human_mask&2)?TX_TR_P2:TX_TR_CPU):((team_data.human_mask&1)?TX_TR_P1:TX_TR_CPU);
            (void)name;
            if(side)pic_left(label,MENU_BG_W-(int)g_text_size[label][0]-6,y+row_h+22);
            else pic_left(label,10,y-28);
            for(unsigned i=0;i<8;++i) {
                const int x=38+(int)i*34;
                result_glass(x*2,y,66,row_h,0,RESULT_SLOT_FRAME);
                rect(x*2,y,66,1,CODE_BAR_EDGE);rect(x*2,y+row_h-1,66,1,CODE_BAR_EDGE);
                rect(x*2,y,2,row_h,CODE_BAR_EDGE);rect(x*2+64,y,2,row_h,CODE_BAR_EDGE);
                if(i>=count)continue;
                const unsigned id=team_data.member[side][i];
                if(id<T3_SELECT_FIGHTERS)team_face(id,x+17,y+row_h/2);
                if(i<g_team_handoff.index[side]) {   /* beaten: the red check mark */
                    const int cx=x+17,cy=y+row_h/2;
                    for(int k=-1;k<=1;++k) {
                        result_segment(cx-9+k,cy,cx-3+k,cy+10,CODE_P1);
                        result_segment(cx-3+k,cy+10,cx+10+k,cy-14,CODE_P1);
                    }
                }
            }
        }
        /* Replay the lines between the actual opponents over eight frames. */
        for(unsigned i=0;i<num_fights && i<=(unsigned)fight_replay_idx;++i) {
            unsigned step=i<(unsigned)fight_replay_idx?8u:(unsigned)fight_replay_timer;
            if(step>8u)step=8u;
            if(!step)continue;
            const int x0=38+17+(int)fights[i].p1_index*34,x1=38+17+(int)fights[i].p2_index*34;
            int xa=x0,ya=row1+row_h,xb=x0+(x1-x0)*(int)step/8,yb=ya+(row2-ya)*(int)step/8;
            if(fights[i].winner==1) {xa=x1;ya=row2;xb=x1+(x0-x1)*(int)step/8;yb=ya-(ya-(row1+row_h))*(int)step/8;}
            result_segment(xa,ya,xb,yb,fights[i].winner==0?CODE_P1:fights[i].winner==1?CODE_GOLD:CODE_GREY);
        }
        /* FUN_800EE870: the numbered bouts, bottom left, three to a row. */
        const unsigned boxes=p1_members+p2_members-1u;
        const unsigned grid_rows=(boxes+2u)/3u;
        for(unsigned i=0;i<boxes && i<TEAM_RESULT_MAX_FIGHTS;++i) {
            const int x=20+(int)(i%3)*104,y=440-(int)grid_rows*32+(int)(i/3)*32;
            const int revealed=i<num_fights && (i<(unsigned)fight_replay_idx ||
                (i==(unsigned)fight_replay_idx && fight_replay_state>0));
            char number[4]={(char)('0'+(i+1u)/10u),(char)('0'+(i+1u)%10u),'.',0};
            result_glass(x*2,y,192,30,0,RESULT_SLOT_FRAME);
            (void)number;
            pic_left(TX_TR_NUM1+i,x+4,y+15);
            if(revealed) {
                team_face_small(fights[i].p1_member,x+40,y+15);
                pic_left(TX_TR_VS,x+52,y+15);
                team_face_small(fights[i].p2_member,x+82,y+15);
                rect(x*2,y+28,192,2,fights[i].winner==0?CODE_P1:fights[i].winner==1?CODE_GOLD:CODE_GREY);
            }
        }

        /* Message slide-in over 30 frames after all replays */
        if(fight_replay_idx >= (int)num_fights && fight_replay_state == 0) {
            if(msg_slide < 0) {
                msg_slide += 1;  /* Slide in */
                if(!msg_sound_played) {
                    sfx(SFX_PICK);  /* 0x50F4 sound */
                    msg_sound_played = 1;
                }
            }
        }

        /* Draw message */
        if(fight_replay_idx >= (int)num_fights) {
            if(msg_timer < 1800) msg_timer++;
            if(msg_visible) {
                const int off=msg_slide*12;
                const unsigned verdict=msg[4]=='W'?TX_TR_WIN:msg[4]=='L'?TX_TR_LOSE:msg[0]=='D'?TX_TR_DRAW:
                                       msg[7]=='1'?TX_TR_P1WINS:TX_TR_P2WINS;
                result_glass(off*2+150,205,404,40,1,RESULT_SLOT_BANNER);
                result_text(verdict,MENU_BG_W/2+off,225);
            }

        }

        /* Fight replay progression */
        if(fight_replay_idx < (int)num_fights) {
            fight_replay_timer++;
            if(fight_replay_timer >= 11) {  /* 11 frames per fight */
                fight_replay_timer = 0;
                fight_replay_state = 0;
                fight_replay_idx++;
            } else if(fight_replay_timer >= 8) {
                fight_replay_state = 1;  /* Show portraits after line drawn */
            }
        } else {
            fight_replay_state = 0;
        }

        /* Toggle message visibility with face button */
        if((pads.pad[0].pressed|pads.pad[1].pressed) & (SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z)) {
            msg_visible = !msg_visible;
        }
        /* Saturn has no Select button: L restarts the presentation. */
        if((pads.pad[0].pressed|pads.pad[1].pressed)&SAT_PAD_L) {
            fight_replay_idx=0;fight_replay_timer=0;fight_replay_state=0;
            msg_slide=-30;msg_sound_played=0;msg_visible=1;
        }

        frame_end();
        if((pads.pad[0].pressed|pads.pad[1].pressed)&SAT_PAD_START){result_leave();return 1;}
    }
    result_leave();
    return 0;
}

/* ---- character select ---- */

static t3_select_cursor_t steer(t3_select_cursor_t cursor,const sat_pad_state_t* pad) {
    const int across=(pad->pressed&SAT_PAD_RIGHT)?1:(pad->pressed&SAT_PAD_LEFT)?-1:0;
    if(pad->pressed&(SAT_PAD_RIGHT|SAT_PAD_LEFT|SAT_PAD_UP|SAT_PAD_DOWN))sfx(SFX_MOVE);
    return t3_select_move_unlocked(cursor,across,(pad->pressed&(SAT_PAD_UP|SAT_PAD_DOWN))!=0,g_unlocks.unlocked);
}

static void portrait_palette(unsigned side,unsigned level) {
    uint16_t out[PORT_PAL_WORDS];
    for(unsigned i=0;i<PORT_PAL_WORDS;++i) {
        const unsigned w=g_port_pal[side][i];
        out[i]=(uint16_t)w555(((w&31u)*level)>>5,(((w>>5)&31u)*level)>>5,(((w>>10)&31u)*level)>>5);
    }
    (void)sat_vdp2_palette_upload(out,PORT_PAL_WORDS,(uint16_t)(SPR_BANK*256u+(side?SLOT_B:SLOT_A)));
}

/* The panel behind a portrait is its dominant colour, brightest at the top. */
static void glow_palette(unsigned side,unsigned colour) {
    static const unsigned level[GLOW_BANDS]={31,26,21,16,11,7};
    uint16_t out[GLOW_BANDS];
    for(unsigned i=0;i<GLOW_BANDS;++i)
        out[i]=(uint16_t)w555(((colour&31u)*level[i])/31u,(((colour>>5)&31u)*level[i])/31u,
                              (((colour>>10)&31u)*level[i])/31u);
    (void)sat_vdp2_palette_upload(out,GLOW_BANDS,(uint16_t)(SPR_BANK*256u+(side?GLOW_P2:GLOW_P1)));
}

/* The original name pictures (NAMES.BIN): a black glyph mask per fighter, 96 x 16, and its extent. */

static sat_vdp1_texture_t g_name[SILHOUETTE];
static uint8_t g_name_extent[SILHOUETTE][2];

/* Once per program: each upload takes new VDP1 VRAM (Tekken Ball reads the portraits again for its VS screen). */
static sat_result_t load_names(void) {
    static uint8_t pixels[NAME_W*NAME_H];
    static uint8_t loaded;
    if(loaded)return SAT_OK;
    SAT_TRY(read_file("NAMES.BIN",0,g_io,NAME_HEAD+SILHOUETTE*NAME_W*NAME_H));
    for(unsigned id=0;id<SILHOUETTE;++id) {
        g_name_extent[id][0]=g_io[2*id];g_name_extent[id][1]=g_io[2*id+1];
        const uint8_t* mask=g_io+NAME_HEAD+id*NAME_W*NAME_H;
        for(unsigned i=0;i<NAME_W*NAME_H;++i)pixels[i]=mask[i]?CODE_BLACK:0;
        SAT_TRY(sat_tex_upload_indexed8(&g_name[id],pixels,NAME_W,NAME_H,g_pal,SPR_BANK));
    }
    loaded=1;
    return SAT_OK;
}

static void draw_name(unsigned id,int bg_cx,int plate_y) {
    const int centre=NAME_W/2-(g_name_extent[id][0]+g_name_extent[id][1])/2;
    (void)sprite_screen(&g_name[id],(int16_t)((bg_cx+centre)*2),
        (int16_t)(plate_y+NAME_H/2),NAME_W*2,NAME_H,0);
}

static sat_result_t cache_portraits(void) {
    SAT_TRY(load_names());
    return read_file("PORTS.BIN",0,g_port_cache,sizeof g_port_cache);
}

/* The spinning ball of Tekken Ball's type choice (the original turns its 3D ball there): BALLSPIN.BIN holds, per type, a palette and
 * SPIN_FRAMES frames (scripts/pack_ball_spin.py). They go into the second portrait's VRAM and the first SPIN_PALETTE codes of its
 * palette slot (the CPU's silhouette is not drawn while the choice shows; the rest of the slot holds the choice's text palettes);
 * each frame is its own texture, drawn three times as wide as the texel and 100 / 70 as tall. A disc without the file shows no ball. */
enum { SPIN_FRAMES=8, SPIN_W=40, SPIN_H=70, SPIN_PALETTE=60, SPIN_BYTES=SPIN_FRAMES*SPIN_W*SPIN_H,
       SPIN_BLOCK=SPIN_PALETTE*2+SPIN_BYTES };
static int g_spin_loaded=-1;   /* the type in slot B's VRAM, -1 once a portrait is there again */
static void ball_spin_draw(unsigned type,int x,int y) {
    if(type>2u)return;
    if(g_spin_loaded!=(int)type) {
        if(read_file("BALLSPIN.BIN",type*SPIN_BLOCK,g_io,SPIN_BLOCK)!=SAT_OK)return;
        uint8_t* pixels=g_io+SPIN_PALETTE*2;
        for(unsigned i=0;i<SPIN_BYTES;++i)if(pixels[i])pixels[i]=(uint8_t)(pixels[i]+SLOT_B-1u);
        if(sat_vdp2_palette_upload((const uint16_t*)g_io,SPIN_PALETTE,(uint16_t)(SPR_BANK*256u+SLOT_B))!=SAT_OK)return;
        if(sat_vdp1_vram_write((uint32_t)g_port_tex[1].srca*8u,pixels,SPIN_BYTES)!=SAT_OK)return;
        g_spin_loaded=(int)type;
    }
    const sat_vdp1_texture_t frame={(uint16_t)(g_port_tex[1].srca+((g_now/6u)%SPIN_FRAMES)*(SPIN_W*SPIN_H/8u)),SPIN_W,SPIN_H,SPR_BANK,1,
                                    SAT_VDP1_TEXTURE_INDEXED8};
    (void)sprite_screen(&frame,(int16_t)x,(int16_t)y,SPIN_W*3,100,0);
}

/* Tekken Ball's type choice after the player's fighter (select_sim.py BallHooks side_select / draw, volley.ovl FUN_800B569C and
 * FUN_800B593C; modes.md "Tekken Ball's select"). The ball's x translation eases an eighth of the way to its target each field;
 * LEFT sends it to -0x1000 and RIGHT to +0x1000, and once it passes +-0x800 in that direction the next (LEFT) or previous (RIGHT)
 * type comes in from the other side, aimed at 0. At rest (within 0x3F of the target) a face button confirms, B (the original's
 * SELECT) backs out, the yellow arrows blink (field & 0x20) and the type's texts show. */
typedef struct {int32_t x,target;int8_t dir;uint8_t type;} ball_roll_t;
static void ball_roll_field(ball_roll_t* r) {
    r->x+=(r->target-r->x)>>3;
    if(r->x<-0x7FF && r->dir==-1) {r->type=r->type+1u>2u?0u:(uint8_t)(r->type+1u);r->x=0x800;r->target=0;}
    if(r->x>0x7FF && r->dir==1) {r->type=r->type?(uint8_t)(r->type-1u):2u;r->x=-0x800;r->target=0;}
}
static int ball_roll_rests(const ball_roll_t* r) {
    const int32_t d=r->x-r->target;
    return d>=-0x3F && d<=0x3F;
}

/* The original's 368 x 480 places on this screen: x in background units, y in lines, the panel moved down BALL_DY lines to clear the
 * name plates. FUN_800B5B6C's view puts the resting ball's centre at (185, 348); a translation of x moves it x * 500 / 4992 dots
 * (H 500 over the depth 0x1380). */
enum { BALL_PS1_W=368, BALL_PS1_H=480, BALL_DY=18, BALL_PANEL_Y=SEL_PLATE_Y+18 };
static int ball_x(int x) {return x*MENU_BG_W/BALL_PS1_W;}
static int ball_y(int y) {return y*MENU_BG_H/BALL_PS1_H+BALL_DY;}
/* Picture `id` with its top at original y; left at original x, or centred there. */
static void ball_text(unsigned id,int x,int y,int centred) {
    const int middle=ball_y(y)+(int)be16(g_text_data[id]+4)/2;
    if(centred)pic(id,ball_x(x),middle);
    else pic_left(id,ball_x(x),middle);
}
/* One of FUN_800B569C's flat yellow triangles, in original coordinates. */
static void ball_arrow(const int16_t* xy) {
    sat_quad2_t quad;
    for(unsigned k=0;k<4u;++k) {
        const unsigned v=k<3u?k:2u;
        quad.x[k]=(int16_t)dx(ball_x(xy[2*v])*2-SCREEN_W/2);
        quad.y[k]=(int16_t)(ball_y(xy[2*v+1])-SCREEN_H/2);
    }
    (void)sat_draw_quad2_polygon(&quad,CODE_ARROW);
}
static void ball_choice_draw(const ball_roll_t* r) {
    static const int16_t RIGHT[6]={0xFC,0x14E,0xFC,0x15E,0x104,0x156},LEFT[6]={0x74,0x14E,0x74,0x15E,0x6C,0x156};
    rect(0,BALL_PANEL_Y,SCREEN_W,SCREEN_H-BALL_PANEL_Y,CODE_BLACK);
    ball_spin_draw(r->type,ball_x(185+(int)(r->x*500/0x1380))*2,ball_y(348));
    if(!ball_roll_rests(r))return;
    if(g_now&0x20u) {ball_arrow(RIGHT);ball_arrow(LEFT);}
    /* the name (font 0, colour 11) and the description (font 1, colour 4) centred on x 0xB8, BALL DAMAGE (colour 5) at
     * (0x87, 0x19E), then "%3d%f%H%V%%": 20 * type + 60 right-aligned in three font-1 places from x 0xA0, the % in font 0 */
    ball_text(TX_BALL_NAME0+r->type,0xB8,0x144,1);
    ball_text(TX_BALL_DESC0+r->type,0xB8,0x156,1);
    ball_text(TX_BALL_DAMAGE,0x87,0x19E,0);
    ball_text(TX_BALL_PERCENT0+r->type,0xA0+TX_FONT1_ADVANCE*(r->type==2u?0:1),0x1B0,0);
    ball_text(TX_BALL_PERCENT_SIGN,0xC9,0x1B6,0);
}

/* The small ball of the select screen (BALLSML.BIN: per type 16 palette words, then SML_FRAMES frames): between the two slots, in the
 * palette codes the select screen leaves free (240 to 255, 15 colours), in a VRAM region of its own. */
enum { SML_FRAMES=8, SML_W=24, SML_H=42, SML_BYTES=SML_FRAMES*SML_W*SML_H, SML_PALETTE=16, SML_BLOCK=SML_PALETTE*2+SML_BYTES, SML_CODE=240 };
static int g_small_loaded=-1;   /* the type whose palette is at SML_CODE, -1 once a text palette is there again */
static void ball_small_draw(unsigned type,int x,int y) {
    static uint16_t base;
    static int ready;
    if(type>2u)return;
    if(!ready) {
        uint32_t offset;
        if(sat_vdp1_vram_reserve(SML_BYTES,&offset)!=SAT_OK)return;
        base=(uint16_t)(offset/8u);ready=1;
    }
    if(g_small_loaded!=(int)type) {
        if(read_file("BALLSML.BIN",type*SML_BLOCK,g_io,SML_BLOCK)!=SAT_OK)return;
        uint8_t* pixels=g_io+SML_PALETTE*2;
        for(unsigned i=0;i<SML_BYTES;++i)if(pixels[i])pixels[i]=(uint8_t)(pixels[i]+SML_CODE-1u);
        if(sat_vdp2_palette_upload((const uint16_t*)g_io,SML_PALETTE,(uint16_t)(SPR_BANK*256u+SML_CODE))!=SAT_OK)return;
        if(sat_vdp1_vram_write((uint32_t)base*8u,pixels,SML_BYTES)!=SAT_OK)return;
        g_small_loaded=(int)type;
    }
    const sat_vdp1_texture_t frame={(uint16_t)(base+((g_now/6u)%SML_FRAMES)*(SML_W*SML_H/8u)),SML_W,SML_H,SPR_BANK,1,SAT_VDP1_TEXTURE_INDEXED8};
    (void)sprite_screen(&frame,(int16_t)x,(int16_t)y,SML_W*3,61,0);
}

static void clear_locked_cells(uint8_t* pixels,unsigned w,uint32_t unlocked) {
    for(unsigned r=0;r<T3_SELECT_ROWS;++r)
        for(unsigned c=0;c<T3_SELECT_DRAWN_COLUMNS;++c) {
            if(t3_select_cell_unlocked((t3_select_cursor_t){(uint8_t)r,(uint8_t)c},unlocked))continue;
            const unsigned x0=SEL_GRID_X+c*SEL_PITCH-1u;                  /* the face and its one-dot frame */
            const unsigned y0=SEL_GRID_Y+r*SEL_ROW_PITCH-(r?0u:1u);        /* the row above owns the shared line */
            for(unsigned y=y0;y<=SEL_GRID_Y+r*SEL_ROW_PITCH+SEL_CELL_H;++y)
                __builtin_memset(pixels+y*w+x0,0,SEL_CELL_W+2u);
        }
}
static sat_result_t load_portrait(unsigned side,unsigned id) {
    const unsigned offset=side?SLOT_B-1u:SLOT_A-1u;
    __builtin_memcpy(g_io,g_port_cache[id],PORT_FILE);
    glow_palette(side,((unsigned)g_io[0]<<8)|g_io[1]);
    __builtin_memcpy(g_port_pal[side],g_io+PORT_HEADER,sizeof g_port_pal[side]);
    uint8_t* pixels=g_io+PORT_HEADER+PORT_PAL_WORDS*2;
    for(unsigned i=0;i<PORT_BYTES;++i)if(pixels[i])pixels[i]=(uint8_t)(pixels[i]+offset);
    return sat_vdp1_vram_write((uint32_t)g_port_tex[side].srca*8u,pixels,PORT_BYTES);
}

static void cell_frame(unsigned side,t3_select_cursor_t cursor,unsigned frame,int chosen) {
    const unsigned code=(chosen||(frame&8u))?(side?CODE_P2_HI:CODE_P1_HI):(side?CODE_P2:CODE_P1);
    const int x=(SEL_GRID_X+(int)cursor.column*SEL_PITCH-2)*2,y=SEL_GRID_Y+(int)cursor.row*SEL_ROW_PITCH-2;
    const int w=(SEL_CELL_W+4)*2,h=SEL_CELL_H+4;
    rect(x,y,w,3,code);rect(x,y+h-3,w,3,code);rect(x,y,4,h,code);rect(x+w-4,y,4,h,code);
}

typedef struct {int16_t x,y;int16_t life;} spark_t;
enum { SPARKS=8 };
static spark_t g_spark[SPARKS];


/* The opponent of the current ladder fight: True Ogre once Ogre has lost a round. */
static void ladder_pick(void) {
    uint8_t ladder[T3_LADDER_FIGHTS];
    const uint32_t seed=((uint32_t)g_arg[ARG_SEED]<<24)|((uint32_t)g_arg[ARG_SEED+1]<<16)|
        ((uint32_t)g_arg[ARG_SEED+2]<<8)|g_arg[ARG_SEED+3];
    t3_arcade_ladder(seed,g_arg[ARG_PICK0],(g_unlocks.unlocked|(g_ball_played?1u<<T3_UNLOCK_GON:0u))&T3_LADDER_ROSTER,ladder);
    g_arg[ARG_PICK1]=(g_arg[ARG_LADDER]&LADDER_CARRY)?T3_LADDER_TRUE_OGRE:ladder[t3_arcade_level(g_arg[ARG_STAGE])];
}

/* A one-player arcade run (modes.md#arcade-ladder): the player picks only their fighter. */
static void ladder_start(void) {
    if(g_arg[ARG_LADDER]&LADDER_RETRY) {
        /* After CONTINUE?: a new pick, the same fight index and seed. */
        g_arg[ARG_LADDER]=LADDER_ON;
        ladder_pick();
        return;
    }
    const uint32_t seed=g_now*2654435761u^((uint32_t)sat_time_frc()<<16);
    for(unsigned i=0;i<4u;++i)g_arg[ARG_SEED+i]=(uint8_t)(seed>>(24u-8u*i));
#if defined(T3_LADDER_SELFTEST_STAGE)
    g_arg[ARG_STAGE]=T3_LADDER_SELFTEST_STAGE;   /* test builds reach the last fights quickly */
#else
    g_arg[ARG_STAGE]=0;
#endif
    g_arg[ARG_LADDER]=LADDER_ON;
    ladder_pick();
}

static int g_select_two;   /* the last selection was two human players */
static void survival_pick(void) {
    const uint8_t parity=(uint8_t)(g_survival.frame_parity^((unsigned)sat_field_count()&1u));
    const t3_survival_pick_t pick=t3_survival_pick(&g_survival,g_arg[ARG_WINS],parity);
    g_survival.frame_parity=parity;
    g_arg[ARG_PICK1]=pick.character;
    g_survival_costume=t3_survival_costume(pick,g_arg[ARG_PICK0],g_costume);
}

static void select_flow(uint8_t picks[2],int ladder,int force) {
    pads_t pads;
    /* SELECT CURSOR HOLD keeps each cursor on its last pick; otherwise it starts on the first character. */
    t3_select_cursor_t cursor[2]={t3_select_find_unlocked(g_options.cursor_hold?picks[0]:0u,g_unlocks.unlocked),
                                  t3_select_find_unlocked(g_options.cursor_hold?picks[1]:0u,g_unlocks.unlocked)};
    /* A ladder is one player's even with a second pad: port 2 joins only as a challenger. */
    const unsigned run=force?T3_RUN_ARCADE:(g_arg[ARG_FLAGS]>>2)&3u;
    const int solo=ladder||force||run==T3_RUN_SURVIVAL;
    int two=0;
    unsigned chosen[2]={0,0},shown[2]={FIGHTERS+1,FIGHTERS+1},rest[2]={0,0},fade_in[2]={0,0};
    /* Tekken Ball: the type choice runs between the player's pick and the end (ball.type is the type shown) */
    unsigned ball_phase=0,ball_phase_start=0,ball_side=0,first_side=2;   /* ball_side: the pad that picks the type (the first to finish when two play) */
    ball_roll_t ball={0,0,1,(uint8_t)(g_select_ball<3u?g_select_ball:0u)};
    backdrop_show(0);
    g_hide_locked=&g_unlocks.unlocked;
    SAT_PANIC_IF_ERROR(load_backdrop("SELBG.BIN"));
    SAT_PANIC_IF_ERROR(load_bitmap("TILEBG.BIN",TILE_BASE,TILE_BANK,MENU_BG_W,512,512));
    load_text_group(1);
    SAT_PANIC_IF_ERROR(cache_portraits());
    (void)sat_vdp2_layer_set_enabled(SAT_VDP2_NBG1,1);
    backdrop_show(1);
#if defined(T3_SELECT_CDDA_SECTORS)
    if(!(g_arg[4]&ARG_MUSIC_OFF) && t3_select_cdda_start()==SAT_OK)t3_stage_cdda_mix();
#endif
    for(unsigned elapsed=0,t0=g_now;(elapsed<SELECT_FRAMES||ball_phase)&&!(chosen[0]&&chosen[1]);elapsed=g_now-t0) {
        frame_begin(&pads);
        fade(elapsed<FADE_FRAMES?-255+(int)(elapsed*255/FADE_FRAMES):0);
        two=pads.pad[1].connected&&!ladder&&(!force||g_select_ball<3u)&&run==T3_RUN_ARCADE;   /* Tekken Ball (force with a ball type) takes a second player too */
        if(ball_phase) {
            /* the original steps every field; this loop runs every other one */
            ball_roll_field(&ball);ball_roll_field(&ball);
            const sat_pad_state_t* bp=&pads.pad[ball_side];
            if(bp->pressed&SAT_PAD_LEFT) {ball.target=-0x1000;ball.dir=-1;}
            if(bp->pressed&SAT_PAD_RIGHT) {ball.target=0x1000;ball.dir=1;}
            if(ball_roll_rests(&ball)) {
                if(bp->pressed&SAT_PAD_B) {
                    /* back to the fighter: the silhouette and the select's text palettes return */
                    t0+=elapsed-ball_phase_start;
                    elapsed=ball_phase_start;
                    ball_phase=0;chosen[0]=0;first_side=2;shown[1]=FIGHTERS+1;rest[1]=PORT_REST_FRAMES;g_spin_loaded=-1;g_small_loaded=-1;
                    text_palettes(1);
                } else if(bp->pressed&START_BUTTONS) {chosen[1]=1;sfx(SFX_PICK);}
            }
        } else if(two) {
            for(unsigned side=0;side<2;++side) {
                if(chosen[side])continue;
                cursor[side]=steer(cursor[side],&pads.pad[side]);
                if(pads.pad[side].pressed&START_BUTTONS) {chosen[side]=1;if(first_side>1u)first_side=side;sfx(SFX_PICK);}
            }
            if(g_select_ball<3u && chosen[0] && chosen[1]) {
                /* Tekken Ball for two: both fighters are in, then the side that finished first picks the ball's type
                 * (modes.md, "Tekken Ball's select"). */
                chosen[1]=0;ball_phase=1;ball=(ball_roll_t){0,0,1,ball.type};
                ball_phase_start=elapsed;ball_side=first_side<2u?first_side:0u;
                shown[1]=SILHOUETTE;rest[1]=0;fade_in[1]=PORT_FADE_FRAMES+1u;
                text_palettes(3);
            }
        } else if(!chosen[0]) {
            cursor[0]=steer(cursor[0],&pads.pad[0]);
            if(pads.pad[0].pressed&START_BUTTONS) {
                chosen[0]=1;chosen[1]=solo;sfx(SFX_PICK);
                if(ladder||run==T3_RUN_SURVIVAL) {
                    /* The pick's button is the costume (modes.md, character select): C or Z the second,
                     * Y or START the Start costume once unlocked. */
                    const uint16_t pressed=pads.pad[0].pressed;
                    const unsigned kind=(pressed&(SAT_PAD_C|SAT_PAD_Z))?T3_PICK_SECOND:
                        (pressed&(SAT_PAD_Y|SAT_PAD_START))?T3_PICK_START:T3_PICK_PLAIN;
                    g_costume=t3_arcade_pick_costume(kind,t3_select_id(cursor[0]),g_unlocks.start_costumes);
                }
                if(g_select_ball<3u && !ladder) {
                    /* Tekken Ball: the ball's type next, its palettes over the codes the choice leaves idle */
                    chosen[1]=0;ball_phase=1;ball=(ball_roll_t){0,0,1,ball.type};
                    ball_phase_start=elapsed;
                    shown[1]=SILHOUETTE;rest[1]=0;fade_in[1]=PORT_FADE_FRAMES+1u;
                    text_palettes(3);
                }
            }
        } else if(pads.pad[0].pressed&SAT_PAD_B) {
            chosen[0]=0;
        } else {
            cursor[1]=steer(cursor[1],&pads.pad[0]);
            if(pads.pad[0].pressed&START_BUTTONS) {chosen[1]=1;sfx(SFX_PICK);}
        }
        /* Until the first pick is made the CPU's side is the empty silhouette; a ladder never shows it. */
        const int empty1=!two&&(!chosen[0]||solo);
        for(unsigned side=0;side<2;++side) {
            const unsigned id=(side&&empty1)?SILHOUETTE:t3_select_id(cursor[side]);
            const int bg_x=side?SEL_PORT_RIGHT_X:SEL_PORT_LEFT_X;
            if(id!=shown[side]) {
                if(++rest[side]>=PORT_REST_FRAMES) {
                    portrait_palette(side,0);
                    SAT_PANIC_IF_ERROR(load_portrait(side,id));
                    shown[side]=id;rest[side]=0;fade_in[side]=0;
                }
            } else rest[side]=0;
            if(shown[side]<=SILHOUETTE && fade_in[side]<=PORT_FADE_FRAMES)
                portrait_palette(side,2u*fade_in[side]++);
            if(shown[side]<=SILHOUETTE && !(side && ball_phase)) {
                const int band=(SEL_GLOW_H+GLOW_BANDS-1)/GLOW_BANDS;
                for(unsigned i=0;i<GLOW_BANDS;++i)
                    rect((bg_x-2)*2,SEL_PORT_Y+(int)i*band,(MENU_PORT_W+4)*2,
                         i+1==GLOW_BANDS?SEL_GLOW_H-(int)i*band:band,(side?GLOW_P2:GLOW_P1)+i);
                (void)sprite_screen(&g_port_tex[side],(int16_t)((bg_x+MENU_PORT_W/2)*2),
                    (int16_t)(SEL_SPRITE_Y+MENU_PORT_H/2),PORT_STRIDE*2,MENU_PORT_H,0);
            }
            if(id!=SILHOUETTE)draw_name(id==20u?14u:id,bg_x+MENU_PORT_W/2,SEL_PLATE_Y);
        }
        if(ball_phase)ball_choice_draw(&ball);
        else if(g_select_ball<3u && !two)ball_small_draw(g_select_ball,MENU_BG_W,SEL_SPRITE_Y+MENU_PORT_H/2-45);   /* Tekken Ball: its ball turns between the two slots */
        /* Rising sparks: every 4th tick a 40-dot streak leaves a portrait, clipped above the plates. */
        if(!(elapsed&3u)) {
            static unsigned seed=12345u;
            seed=seed*1103515245u+12345u;
            for(unsigned i=0;i<SPARKS;++i)if(!g_spark[i].life) {
                const int bg_x=(elapsed&4u)?SEL_PORT_RIGHT_X:SEL_PORT_LEFT_X;
                g_spark[i]=(spark_t){(int16_t)((bg_x+(int)((seed>>16)%MENU_PORT_W))*2),(int16_t)SEL_PLATE_Y,24};
                break;
            }
        }
        for(unsigned i=0;i<SPARKS;++i)if(g_spark[i].life) {
            spark_t* spark=&g_spark[i];
            spark->y=(int16_t)(spark->y-5);
            --spark->life;
            if(spark->y<SEL_PORT_Y+40)spark->life=0;
            else {
                rect(spark->x,spark->y,2,40,spark->life>12?CODE_WHITE:CODE_GREY);
            }
        }
        /* The big gold timer between the portraits (hidden, and not running out, while Tekken Ball's type is chosen: its palette
         * is the description's then). */
        if(!ball_phase) {
            const unsigned left=(SELECT_FRAMES-elapsed+SELECT_TIMER_UNIT-1u)/SELECT_TIMER_UNIT;
            for(unsigned digit=0;digit<2;++digit) {
                const unsigned value=digit?left%10u:(left/10u)%10u;
                (void)sprite_screen(&g_tx[TX_DIGIT0+value],
                    (int16_t)(MENU_BG_W+(int)digit*50-25),(int16_t)252,48,38,0);
            }
        }
        for(unsigned side=0;side<2 && !ball_phase;++side) {
            if(cursor[side].column>=T3_SELECT_DRAWN_COLUMNS)continue;
            if(side&&empty1)continue;
            if(!chosen[side]&&(elapsed&16u)&&!(side==0u&&!two&&chosen[0]))continue;
            cell_frame(side,cursor[side],elapsed,(int)chosen[side]);
            pic_left(side?(two?TX_TAG_2P:TX_TAG_CPU):TX_TAG_1P,
                     SEL_GRID_X+(int)cursor[side].column*SEL_PITCH+2,
                     SEL_GRID_Y+(int)cursor[side].row*SEL_ROW_PITCH+9);
        }
        if(empty1 && run==T3_RUN_ARCADE && (elapsed&32u))
            pic_left(TX_INSERT_COIN,MENU_BG_W-128,SEL_PORT_Y-26);
        /* The steel tiles drift diagonally. */
        (void)sat_vdp2_layer_set_scroll(SAT_VDP2_NBG1,0,(int32_t)((elapsed*3u/2u)&511u)<<16);
        frame_end();
    }
    picks[0]=(uint8_t)t3_select_id(cursor[0]);
    picks[1]=(uint8_t)t3_select_id(cursor[1]);
    if(solo && !chosen[0])g_costume=0;   /* time ran out: the cursor's character, costume 0 */
#if defined(T3_LADDER_SELFTEST_KEY)
    if(ladder) {picks[0]=(uint8_t)(T3_LADDER_SELFTEST_KEY>>2);g_costume=(uint8_t)(T3_LADDER_SELFTEST_KEY&3);}
#endif
    g_select_two=two;
    if(g_select_ball<3u)g_select_ball=ball.type;   /* Tekken Ball: the type chosen (or shown when time ran out) */
    if(ladder)ladder_start();
    else if(run==T3_RUN_SURVIVAL) {
        g_arg[ARG_LADDER]=0;
        g_arg[ARG_STAGE]=0;
        g_arg[ARG_CARRY_WINS]=g_arg[ARG_CARRY_WINS+1]=g_arg[ARG_CARRY_PLAYED]=0;
        t3_survival_start(&g_survival,g_now*2654435761u^((uint32_t)sat_time_frc()<<16));
        survival_pick();
    }
    else if(!(g_arg[ARG_LADDER]&LADDER_CHALLENGE))g_arg[ARG_LADDER]=0;   /* a challenger keeps the run */
#if defined(T3_VS_SCREEN)
    {
        /* The caption follows the mode (modes.md). Port 2 decides arcade or VS, as choose_cpu does.
         * The chosen fighters stay on screen for this read. */
        t3_vs_kind_t kind=T3_VS_ARCADE;
        if(g_arg[4]&ARG_PRACTICE)kind=T3_VS_PRACTICE;
        else if(run==T3_RUN_SURVIVAL)kind=T3_VS_SURVIVAL;
        else if(run==T3_RUN_ARCADE && two)kind=T3_VS_VERSUS;
        if(!force)vs_compose(picks,kind,(g_arg[ARG_LADDER]&LADDER_ON)?g_arg[ARG_STAGE]+1u:g_arg[5]+1u);
    }
#endif
    for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
        fade(-(int)(f*255/FADE_FRAMES));
        frame_begin(&pads);
        frame_end();
    }
}

#if defined(T3_FORCE_PROGRAM)
/* The Tekken Force result (result.ovl FUN_800F1F08; modes.md "Result screens", draw_sim.force_screen_draw):
 * the original picture, the player's portrait in its colour frame and the lines at their places on the
 * 368 x 480 screen, mapped onto the 352 x 448 one. BOSS: shows the bosses' HUD faces (FACES.BIN) in their frames;
 * a boss without one (Doctor B.'s key) shows its name plate. */
enum { PS1_W=368, PS1_H=480, FR_FRAMES=4680, FR_FADE_IN=32, FR_FADE_OUT=64, FR_BOSS_ROW=18,
       FR_RAMP=208, FR_RAMP_STEPS=16, FR_EDGE_ROWS=5,
       /* The faces go on NBG1 (unused here), above the picture and below the sprites, 64 codes of bank 1 each;
        * the frame's two colours take sprite codes 100 and 101 (slot B's, unused here). */
       FR_FACE_HEADER=14, FR_FACE_BYTES=MENU_FACE_COLOURS*2+MENU_FACE_W*MENU_FACE_H, FR_FACE_ROW=MENU_FACE_W+1,
       FR_FRAME_CODE=100 };

static int fr_x(int x) {return x*MENU_BG_W/PS1_W;}
static int fr_y(int y) {return y*MENU_BG_H/PS1_H;}

/* Picture `id` with its top left at PS1 (x, y), as the original's %H%V. */
static void fr_text(unsigned id,int x,int y) {pic_left(id,fr_x(x),fr_y(y)+(int)be16(g_text_data[id]+4)/2);}

/* %nD: right-aligned in n places of font 1, the leading zeros blank. */
static void fr_number(uint32_t value,unsigned width,int x,int y) {
    char d[8];
    digits(d,(unsigned)value,width);
    for(unsigned i=0,lead=1;i<width;++i) {
        lead=lead&&d[i]=='0'&&i+1u<width;
        if(!lead)fr_text(TX_FR_DIGIT0+(unsigned)(d[i]-'0'),x+(int)i*TX_FONT1_ADVANCE,y);
    }
}

/* FUN_800F1C00's backing: black at the top to the character's colour halfway, then to 0xC0C0C0, in
 * 2 x 16 steps at the sprite codes the select's text group 1 uses (not loaded on this screen). */
static void force_ramp(unsigned colour) {
    uint16_t out[2*FR_RAMP_STEPS];
    const unsigned r=colour&31u,g=(colour>>5)&31u,b=(colour>>10)&31u;
    for(unsigned i=0;i<FR_RAMP_STEPS;++i) {
        out[i]=(uint16_t)w555(r*i/FR_RAMP_STEPS,g*i/FR_RAMP_STEPS,b*i/FR_RAMP_STEPS);
        out[FR_RAMP_STEPS+i]=(uint16_t)w555(r+(24u-r)*i/FR_RAMP_STEPS,g+(24u-g)*i/FR_RAMP_STEPS,
                                            b+(24u-b)*i/FR_RAMP_STEPS);
    }
    (void)sat_vdp2_palette_upload(out,2*FR_RAMP_STEPS,SPR_BANK*256u+FR_RAMP);
}

/* The bosses' faces: codes already offset to their 64-code block, and which ones are on NBG1. */
static uint8_t g_face[4][MENU_FACE_W*MENU_FACE_H];
static uint8_t g_face_ok,g_face_shown;

/* Reads the bosses' faces and palettes and readies NBG1 to show them: every read happens before the music. */
static void force_faces_load(const t3_force_handoff_t* run) {
    static const uint16_t frame[2]={0x8000u|(0xC0u>>3)|(0x88u>>3)<<5|(0xF8u>>3)<<10,0x8000u|(0xE0u>>3)*0x421u};
    sat_vdp2_layer_config_t layer;
    g_face_ok=g_face_shown=0;
    for(unsigned i=0;i<4u;++i) {
        uint16_t palette[MENU_FACE_COLOURS];
        const unsigned id=run->bosses[i]/4u;
        if(run->bosses[i]==255u || id>=MENU_FACES)continue;
        if(read_file("FACES.BIN",FR_FACE_HEADER+id*FR_FACE_BYTES,g_io,FR_FACE_BYTES)!=SAT_OK) {g_face_ok=0;return;}
        __builtin_memcpy(palette,g_io,sizeof palette);
        if(sat_vdp2_palette_upload(palette,MENU_FACE_COLOURS,(uint16_t)(TILE_BANK*256u+64u*i+1u))!=SAT_OK) {
            g_face_ok=0;
            return;
        }
        for(unsigned k=0;k<sizeof g_face[i];++k)g_face[i][k]=(uint8_t)(g_io[sizeof palette+k]+64u*i);
        g_face_ok|=(uint8_t)(1u<<i);
    }
    (void)sat_vdp2_palette_upload(frame,2,SPR_BANK*256u+FR_FRAME_CODE);
    {
        static const uint16_t zero[BG_STRIDE/2];
        for(unsigned y=0;y<MENU_BG_H;++y)(void)sat_vdp2_vram_write_words((TILE_BASE+y*BG_STRIDE)/2u,zero,BG_STRIDE/2u);
    }
    sat_vdp2_layer_config_default(SAT_VDP2_NBG1,&layer);
    layer.bitmap=1;
    layer.bitmap_size=SAT_VDP2_BITMAP_512X512;
    layer.color_mode=SAT_VDP2_COLOR_MODE_256;
    layer.palette=TILE_BANK;
    layer.priority=3;
    layer.transparent=1;
    for(unsigned i=0;i<4;++i)layer.plane_address[i]=TILE_BASE;
    (void)sat_vdp2_layer_configure(&layer);
    (void)sat_vdp2_layer_set_zoom(SAT_VDP2_NBG1,MENU_BG_ZOOM,0x10000u);
    (void)sat_vdp2_layer_set_scroll(SAT_VDP2_NBG1,0,0);
    (void)sat_vdp2_layer_set_enabled(SAT_VDP2_NBG1,1);
}

/* FUN_8004BBC0 with flags 0: the 36 x 64 frame at PS1 (x, y) (FUN_8004BA68's ten lines at 0x800215EC, colours
 * black, 0xC088F8 and 0xE0E0E0 from 0x80021664), the face at (x + 2, y + 3). The face goes into NBG1 once. */
static void force_face(unsigned i,int x,int y) {
    static const int8_t line[10][5]={{0,1,0,34,0},{1,1,1,34,1},{2,1,2,34,2},{2,1,61,34,61},{1,1,62,34,62},
                                     {0,1,63,34,63},{0,0,0,0,63},{0,35,0,35,63},{2,1,3,1,60},{2,34,3,34,60}};
    static const uint8_t code[3]={CODE_BLACK,FR_FRAME_CODE,FR_FRAME_CODE+1};
    for(unsigned k=0;k<10u;++k) {
        const int x0=fr_x(x+line[k][1]),y0=fr_y(y+line[k][2]);
        const int w=fr_x(x+line[k][3]+1)-x0,h=fr_y(y+line[k][4]+1)-y0;
        rect(x0*2,y0,(w>0?w:1)*2,h>0?h:1,code[line[k][0]]);
    }
    if(g_face_shown&(1u<<i))return;
    g_face_shown|=(uint8_t)(1u<<i);
    const int fx=fr_x(x+2),fy=fr_y(y+3);
    for(unsigned r=0;r<MENU_FACE_H;++r) {
        uint16_t row[(FR_FACE_ROW+1)/2]={0};
        uint8_t* const bytes=(uint8_t*)row;
        __builtin_memcpy(bytes+(fx&1),g_face[i]+r*MENU_FACE_W,MENU_FACE_W);
        (void)sat_vdp2_vram_write_words((TILE_BASE+(uint32_t)(fy+(int)r)*BG_STRIDE+(uint32_t)(fx&~1))/2u,row,
                                        (FR_FACE_ROW+1)/2);
    }
}

/* One picture at `shown` frames after the fade-in; returns the FORCE: count it shows. */
static unsigned force_result_draw(const t3_force_handoff_t* run,unsigned shown,unsigned skip_count) {
    const int blink=(g_now>>1)&1u;   /* the original's F_FRAME & 2: one picture each */
    /* The portrait at PS1 (16+2, 100+6) in the overlay's four frame tiles (0x800B9864: 130 x 6
     * above and below, 2 x 212 at the sides). */
    const int bg_x=fr_x(18),bg_y=fr_y(106),band=MENU_PORT_H/(2*FR_RAMP_STEPS);
    unsigned count=0;
    int y=120;
    for(unsigned i=0;i<2u*FR_RAMP_STEPS;++i)
        rect(bg_x*2,bg_y+(int)i*band,MENU_PORT_W*2,i+1u==2u*FR_RAMP_STEPS?MENU_PORT_H-(int)i*band:band,FR_RAMP+i);
    (void)sprite_screen(&g_port_tex[0],(int16_t)((bg_x+MENU_PORT_W/2)*2),
        (int16_t)(bg_y+MENU_PORT_H/2),PORT_STRIDE*2,MENU_PORT_H,0);
    rect((bg_x-2)*2,bg_y-FR_EDGE_ROWS,(MENU_PORT_W+4)*2,FR_EDGE_ROWS,CODE_WHITE);
    rect((bg_x-2)*2,bg_y+MENU_PORT_H,(MENU_PORT_W+4)*2,FR_EDGE_ROWS,CODE_WHITE);
    rect((bg_x-2)*2,bg_y,4,MENU_PORT_H,CODE_WHITE);
    rect((bg_x+MENU_PORT_W)*2,bg_y,4,MENU_PORT_H,CODE_WHITE);
    fr_text(TX_FR_TITLE,52,28);
    if(shown>29u) {fr_text(TX_FR_SCORE,158,120);fr_number(run->score,8,249,146);y=198;}
    if(shown>59u) {
        fr_text(TX_FR_HIGH,158,y);fr_number(run->hiscore,8,249,y+26);
        y+=52;
        if(run->new_record)fr_text(blink?TX_FR_RECORD6:TX_FR_RECORD2,197,y);
    }
    if(run->flags&T3_FORCE_FLAG_DOCTOR_UNLOCKED) {
        static const unsigned after[4]={0,0x13,0x27,0x3B};
        const unsigned boss=shown>89u?shown-89u:0u;
        if(boss)fr_text(TX_FR_BOSS,39,y+104);
        for(unsigned i=0;i<4;++i) {
            const unsigned id=run->bosses[i]/4u;
            if(!boss || boss<=after[i] || run->bosses[i]==255u || id>=SILHOUETTE)continue;
            if(g_face_ok&(1u<<i)) {force_face(i,52+36*(int)i,y+130);continue;}
            const int plate=fr_y(y+130)+(int)i*FR_BOSS_ROW;
            rect(fr_x(52)*2,plate,NAME_W*2,NAME_H,CODE_WHITE);
            draw_name(id,fr_x(52)+NAME_W/2,plate);
        }
        /* FORCE: from boss frame 0x50, one more defeated enemy every 2 frames, then the total. */
        if(boss>0x50u) {
            count=skip_count?run->kills:(boss-0x51u)/2u;
            if(count>run->kills)count=run->kills;
            fr_text(TX_FR_FORCE,223,y+104);
            fr_number(count,4,301,y+130);
        }
    } else if(run->flags&T3_FORCE_FLAG_SAVED_DOCTOR) {
        if(shown>89u) {
            fr_text(TX_FR_SAVED,15,y+182);
            /* One string in the original, the colour switched after "YOU SAVED ": 10 advances on. */
            fr_text(blink?TX_FR_DOCTOR6:TX_FR_DOCTOR2,15+10*TX_FONT1_ADVANCE,y+182);
        }
    } else {
        if(shown>89u)fr_text(TX_FR_KEYS,158,y+78);
        if((run->flags&1u) && shown>89u)fr_text(TX_FR_COPPER,223,y+78);
        if((run->flags&2u) && shown>119u)fr_text(TX_FR_SILVER,223,y+104);
        if((run->flags&4u) && shown>149u)fr_text(TX_FR_GOLD,223,y+130);
        if(shown>=180u && (shown&0x30u))fr_text(TX_FR_CONTINUED,67,y+182);
    }
    return count;
}

static void force_result_flow(const t3_force_handoff_t* run) {
    pads_t pads;
    const unsigned id=run->character<SILHOUETTE?run->character:0u;
    unsigned before=0,shown=0,counted=0,skip_count=0;
    backdrop_show(0);
#if defined(T3_FORCE_RESULT_ART)
    SAT_PANIC_IF_ERROR(load_backdrop("FORCEBG.BIN"));
#else
    SAT_PANIC_IF_ERROR(load_backdrop("TITLEBG.BIN"));
#endif
    load_text_group(2);
    SAT_PANIC_IF_ERROR(load_names());
    SAT_PANIC_IF_ERROR(read_file("PORTS.BIN",id*PORT_FILE,g_port_cache[id],PORT_FILE));
    force_ramp(((unsigned)g_port_cache[id][0]<<8)|g_port_cache[id][1]);
    SAT_PANIC_IF_ERROR(load_portrait(0,id));
    portrait_palette(0,32);
    if(run->flags&T3_FORCE_FLAG_DOCTOR_UNLOCKED)force_faces_load(run);
    backdrop_show(1);
    result_music();
    for(unsigned f=0,t0=g_now;f<FR_FRAMES;f=g_now-t0,before=shown) {
        frame_begin(&pads);
        fade(f<FR_FADE_IN?-255+(int)(f*8u):0);
        shown=f<FR_FADE_IN?0u:f-FR_FADE_IN;
        /* The lines' sounds: 0x4C6C for each, 0x50F4 for the saved doctor, the cursor tick for the count. */
        for(unsigned t=29;t<=149;t+=30)if(before<=t && shown>t) {
            const int keys=!(run->flags&(T3_FORCE_FLAG_DOCTOR_UNLOCKED|T3_FORCE_FLAG_SAVED_DOCTOR));
            if(t<89u || (t==89u && !(run->flags&T3_FORCE_FLAG_SAVED_DOCTOR)))sfx(SFX_LINE);
            else if(t==89u)sfx(SFX_PICK);
            else if(keys && (run->flags&(t==119u?2u:4u)))sfx(SFX_LINE);
        }
        if(pads.pad[0].pressed&(START_BUTTONS&~SAT_PAD_START))skip_count=1;
        const unsigned count=force_result_draw(run,shown,skip_count);
        if(count!=counted){counted=count;sfx(SFX_MOVE);}
        frame_end();
        if(f>FR_FADE_IN && (pads.pad[0].pressed&SAT_PAD_START))break;
    }
    for(unsigned f=0,t0=g_now;f<FR_FADE_OUT;f=g_now-t0) {
        fade(-(int)(f*255/FR_FADE_OUT));
        frame_begin(&pads);
        (void)force_result_draw(run,shown,1);
        frame_end();
    }
    backdrop_show(0);
}
#endif

/* ---- Team Battle selection ---- */

/* Team size screen: choose 1-8 per side and human/CPU.
 * Returns when both sides have a size and type chosen (START confirms). */
static void team_size_select(uint8_t size[2],uint8_t human_mask[2],const pads_t* pads_initial)
{
    pads_t pads=*pads_initial;
    unsigned side=0;
    size[0]=size[1]=2;   /* default 2 per side */
    human_mask[0]=human_mask[1]=1;  /* default human */
    unsigned cursor[2]={0,0};   /* 0-7 mapping to 1-8, 8=CPU */

    SAT_PANIC_IF_ERROR(load_backdrop("SELBG.BIN"));
    load_text_group(1);
    SAT_PANIC_IF_ERROR(cache_portraits());

    backdrop_show(1);
    fade(0);

    for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
        frame_begin(&pads);
        fade(-255+(int)(f*255/FADE_FRAMES));
        frame_end();
    }

    for(;;) {
        frame_begin(&pads);

        rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);
        text(2,"TEAM BATTLE",MENU_BG_W/2,40);
        text(0,"TEAM SIZE",MENU_BG_W/2,100);
        /* The side being edited has the gold heading; the gold number is each side's choice. */
        text(side==0?2:1,"PLAYER 1",MENU_BG_W/4,140);
        text(side==1?2:1,"PLAYER 2",3*MENU_BG_W/4,140);

        for(unsigned s=0;s<2;++s) {
            int x=(s==0?MENU_BG_W/4:3*MENU_BG_W/4);
            for(unsigned i=0;i<9;++i) {
                if(i<8) {
                    char num[2]={(char)('1'+i),0};
                    text(i==cursor[s]?2:1,num,x,(int)(180+i*24));
                } else {
                    text(i==cursor[s]?2:1,"CPU",x,(int)(180+i*24));
                }
            }
        }

        frame_end();

        if(pads.pad[0].pressed&SAT_PAD_UP) {
            cursor[side]=cursor[side]?cursor[side]-1:8;
            sfx(SFX_UPDOWN);
        }
        if(pads.pad[0].pressed&SAT_PAD_DOWN) {
            cursor[side]=(cursor[side]+1)%9;
            sfx(SFX_UPDOWN);
        }
        /* The second controller may set its own side; player 1 can still
         * configure either side when choosing a CPU opponent. */
        if(pads.pad[1].pressed&SAT_PAD_UP) {
            cursor[1]=cursor[1]?cursor[1]-1:8;
            sfx(SFX_UPDOWN);
        }
        if(pads.pad[1].pressed&SAT_PAD_DOWN) {
            cursor[1]=(cursor[1]+1)%9;
            sfx(SFX_UPDOWN);
        }
        if(pads.pad[0].pressed&SAT_PAD_LEFT) {
            side=0;
        }
        if(pads.pad[0].pressed&SAT_PAD_RIGHT) {
            side=1;
        }
        if(((pads.pad[0].pressed|pads.pad[1].pressed)&SAT_PAD_START) && (cursor[0]<8 || cursor[1]<8)) {
            size[0]=cursor[0]<8?cursor[0]+1:2;
            size[1]=cursor[1]<8?cursor[1]+1:2;
            human_mask[0]=(cursor[0]<8)?1:0;
            human_mask[1]=(cursor[1]<8)?1:0;
            /* The original fills a CPU team to the opposing team's size. */
            if(!human_mask[0] && human_mask[1])size[0]=size[1];
            if(!human_mask[1] && human_mask[0])size[1]=size[0];
            sfx(SFX_CONFIRM);
            break;
        }
    }
}

/* Member pick screen: pick members for each side from 21 portraits.
 * Per-side availability mask, costume clash rule. CPU sides are filled automatically. */
static void team_member_select(uint8_t size[2],uint8_t human_mask[2],uint8_t member[2][8],uint8_t costume[2][8],const pads_t* pads_initial)
{
    pads_t pads=*pads_initial;
    unsigned side=0;
    unsigned pick_index[2]={0,0};

    /* Availability: unlocked chars only (for now all 21) */
    uint32_t available[2]={g_unlocks.unlocked&0x1FFFFFu,g_unlocks.unlocked&0x1FFFFFu};  /* 21 bits */

    t3_select_cursor_t cursor[2]={t3_select_find(0),t3_select_find(0)};

    SAT_PANIC_IF_ERROR(load_backdrop("SELBG.BIN"));
    SAT_PANIC_IF_ERROR(load_bitmap("TILEBG.BIN",TILE_BASE,TILE_BANK,MENU_BG_W,512,512));
    /* The size page already uploaded text group 1; a second upload runs out of VDP1 texture space (SAT_ERR_CAPACITY panic). */
    SAT_PANIC_IF_ERROR(cache_portraits());
    SAT_PANIC_IF_ERROR(team_faces_load());

    /* Initialize member arrays */
    for(unsigned s=0;s<2;++s)for(unsigned i=0;i<size[s];++i) {
        member[s][i]=255;
        costume[s][i]=0;
    }

    /* For CPU sides, mark as already filled (will be filled by team_fill later) */
    for(unsigned s=0;s<2;++s) {
        if(!human_mask[s]) {
            /* CPU side - will be filled by team_fill in main.c */
            for(unsigned i=0;i<size[s];++i) {
                member[s][i] = 255;  /* free slot for team_fill */
            }
        }
    }

    backdrop_show(1);
    fade(0);

    for(unsigned f=0,t0=g_now;f<FADE_FRAMES;f=g_now-t0) {
        frame_begin(&pads);
        fade(-255+(int)(f*255/FADE_FRAMES));
        frame_end();
    }

    /* Skip member picking for CPU sides */
    unsigned human_sides = human_mask[0] + human_mask[1];
    if(human_sides == 0) {
        /* Both sides CPU - skip picking entirely, team_fill will handle it */
        return;
    }

    for(;;) {
        frame_begin(&pads);

        rect(0,0,SCREEN_W,SEL_PLATE_Y,CODE_BLACK);
        text(2,"TEAM BATTLE",MENU_BG_W/2,40);
        text(0,"SELECT MEMBERS",MENU_BG_W/2,62);
        text(1,"A/C: PICK  B: BACK  START: FINISH",MENU_BG_W/2,285);

        for(unsigned s=0;s<2;++s) {
            int base_x=16;
            int base_y=s==0?116:205;
            text(1,s==0?"PLAYER 1":"PLAYER 2",MENU_BG_W/2,base_y-30);

            if(!human_mask[s]) {
                text(1,"CPU TEAM",MENU_BG_W/2,base_y+10);
            } else {
                /* Draw picked members as small portraits */
                for(unsigned i=0;i<size[s];++i) {
                    int mx=base_x+(int)i*40;
                    int my=base_y+27;
                    if(member[s][i]!=255) {
                        team_face(member[s][i],mx,my);
                    } else {
                        rect((mx-16)*2,my-27,TEAM_FACE_W*2,TEAM_FACE_H,CODE_GREY);
                    }
                }
            }
        }

        /* Skip CPU sides */
        if(!human_mask[side]) {
            side = (side == 0) ? 1 : 0;
            if(!human_mask[side]) break;  /* Both CPU - done */
        }

        /* Draw character grid for current side */
        const int grid_x=SEL_GRID_X;
        const int grid_y=SEL_GRID_Y;
        for(unsigned r=0;r<T3_SELECT_ROWS;++r) {
            for(unsigned c=0;c<T3_SELECT_COLUMNS;++c) {
                unsigned id=t3_select_id((t3_select_cursor_t){(uint8_t)r,(uint8_t)c});
                int cx=(grid_x+(int)c*SEL_PITCH)*2;
                int cy=grid_y+(int)r*SEL_ROW_PITCH;
                if(!(available[side]&(1u<<id)))rect(cx,cy,SEL_CELL_W*2,SEL_CELL_H,CODE_GREY);
            }
        }

        /* Highlight cursor */
        cell_frame(side,cursor[side],g_now,0);

        frame_end();

        if(pads.pad[side].pressed&SAT_PAD_UP) {
            cursor[side]=t3_select_move(cursor[side],0,1);
            sfx(SFX_MOVE);
        }
        if(pads.pad[side].pressed&SAT_PAD_DOWN) {
            cursor[side]=t3_select_move(cursor[side],0,1);  /* wraps row */
            sfx(SFX_MOVE);
        }
        if(pads.pad[side].pressed&SAT_PAD_LEFT) {
            cursor[side]=t3_select_move(cursor[side],-1,0);
            sfx(SFX_MOVE);
        }
        if(pads.pad[side].pressed&SAT_PAD_RIGHT) {
            cursor[side]=t3_select_move(cursor[side],1,0);
            sfx(SFX_MOVE);
        }
        /* Start finishes a nonempty team early, as on the original quick
         * select; face buttons select a member and B undoes the last one. */
        if((pads.pad[side].pressed&SAT_PAD_START) && pick_index[side]>0) {
            size[side]=(uint8_t)pick_index[side];
            unsigned other=side^1u;
            sfx(SFX_CONFIRM);
            if(!human_mask[other] || pick_index[other]>=size[other])break;
            side=other;
        } else if(pads.pad[side].pressed&(START_BUTTONS&~(SAT_PAD_B|SAT_PAD_START))) {
            unsigned id=t3_select_id(cursor[side]);
            if(available[side]&(1u<<id)) {
                member[side][pick_index[side]]=id;
                costume[side][pick_index[side]]=(pads.pad[side].pressed&(SAT_PAD_C|SAT_PAD_Z))?1u:
                                                (pads.pad[side].pressed&SAT_PAD_Y)?2u:0u;
                available[side]&=~(1u<<id);
                for(unsigned i=0;i<pick_index[side^1u];++i)
                    if(member[side^1u][i]==id && costume[side^1u][i]==costume[side][pick_index[side]]) {
                        costume[side][pick_index[side]]^=1u;
                        break;
                    }
                pick_index[side]++;
                sfx(SFX_CONFIRM);
                if(pick_index[side]>=size[side]) {
                    unsigned other=side^1u;
                    if(!human_mask[other] || pick_index[other]>=size[other])break;
                    side=other;
                }
            }
        }
        if(pads.pad[side].pressed&SAT_PAD_B) {
            if(pick_index[side]>0) {
                pick_index[side]--;
                unsigned id=member[side][pick_index[side]];
                available[side]|=(1u<<id);
                member[side][pick_index[side]]=255;
                sfx(SFX_MOVE);
            } else if(human_mask[side^1u] && pick_index[side^1u]>0) {
                side^=1u;
                --pick_index[side];
                unsigned id=member[side][pick_index[side]];
                available[side]|=1u<<id;
                member[side][pick_index[side]]=255;
                sfx(SFX_MOVE);
            }
        }
    }
}

/* Select sizes and members, then build the executable handoff. */
static void team_select_flow(uint8_t* boot_arg)
{
    pads_t pads;

    uint8_t size[2];
    uint8_t human_mask[2];
    uint8_t member[2][8];
    uint8_t costume[2][8];

    /* Load met counts for CPU team fill */
    t3_team_met_t met_counts;
    (void)t3_team_met_load(met_counts, g_save_workspace, sizeof g_save_workspace);

    frame_begin(&pads);
    team_size_select(size,human_mask,&pads);
    frame_begin(&pads);
    team_member_select(size,human_mask,member,costume,&pads);
    /* A human may have ended selection early; the CPU mirrors the final
     * team size, not the number originally highlighted on the size page. */
    if(!human_mask[0])size[0]=size[1];
    if(!human_mask[1])size[1]=size[0];

    /* CPU team fill for non-human sides */
    uint32_t rng_state = g_now * 2654435761u + 1u;
    for(unsigned s=0;s<2;++s) {
        if(human_mask[s]) {
            for(unsigned i=0;i<size[s];++i)if(member[s][i]<21)++met_counts[member[s][i]];
            continue;
        }
        if(!human_mask[s]) {
            /* Fill CPU team */
            t3_psx_match_config_t dummy_config = {
                .team_size = {size[0], size[1]},
                .team_member = {{255,255,255,255,255,255,255,255},
                               {255,255,255,255,255,255,255,255}},
                .team_costume = {{0}}
            };
            /* Copy already-picked human members to dummy config */
            unsigned opp = s ^ 1;
            for(unsigned i=0;i<size[opp];++i) {
                dummy_config.team_member[opp][i] = member[opp][i];
                dummy_config.team_costume[opp][i] = costume[opp][i];
            }
            for(unsigned i=0;i<size[s];++i)
                dummy_config.team_costume[s][i]=(uint8_t)(costume[opp][0]==0);

            t3_team_fill_cpu(&dummy_config,
                            g_unlocks.unlocked&0x1FFFFFu,
                            met_counts,
                            NULL,  /* usage_stats not available in menu */
                            s,
                            1,  /* is_cpu */
                            0,  /* fix_bug_60=0 to replicate original bug */
                            &rng_state);

            /* Copy filled CPU members back */
            for(unsigned i=0;i<size[s];++i) {
                member[s][i] = dummy_config.team_member[s][i];
                costume[s][i] = dummy_config.team_costume[s][i];
            }
        }
    }

    (void)t3_team_met_store(met_counts, g_save_workspace, sizeof g_save_workspace);

    /* Build the handoff carried by sat_exec. */
    t3_team_data_t data={0};
    data.team_size[0]=size[0];
    data.team_size[1]=size[1];
    for(unsigned s=0;s<2;++s) {
        for(unsigned i=0;i<size[s];++i) {
            data.member[s][i]=member[s][i];
            data.costume[s][i]=costume[s][i];
        }
    }
    data.human_mask = (human_mask[0]?1:0) | (human_mask[1]?2:0);
    team_handoff_init(&data);

    /* Set boot arg for fight program */
    boot_arg[ARG_PHASE]=PHASE_FIGHT;
    boot_arg[ARG_PICK0]=member[0][0];  /* first member of side 0 */
    boot_arg[ARG_PICK1]=member[1][0];  /* first member of side 1 */
    boot_arg[ARG_FLAGS]|=ARG_TEAM;
    boot_arg[ARG_LADDER]=0;
    boot_arg[ARG_CARRY_WINS]=0;
    boot_arg[ARG_CARRY_WINS+1]=0;
    boot_arg[ARG_CARRY_PLAYED]=0;
}

static void unlocks_store(void) {
    /* A missing or full backup memory keeps the unlocks for the session only. */
    (void)t3_unlock_save_store(&g_unlocks,g_save_workspace,sizeof g_save_workspace);
}

int main(void) {
    uint32_t arg_bytes=0;
    uint8_t arg[SAT_EXEC_ARG_MAX];
    T3TRACE("MENU STARTED", 0);
    int got_arg=sat_exec_arg(arg,sizeof arg,&arg_bytes)==SAT_OK;
    const int next_survival=got_arg && arg_bytes==BOOT_ARG_BYTES+sizeof g_survival &&
        arg[ARG_PHASE]==PHASE_SELECT && ((arg[ARG_FLAGS]>>2)&3u)==T3_RUN_SURVIVAL;
    init_video(next_survival);
#if defined(T3_COLOR_CHECK)
    dma_probe_run();
#endif
#if defined(T3_NO_SCU_DMA)
    sat_dma_set_enabled(0);
#endif
    T3TRACE("MENU VIDEO OK", 0);
    SAT_PANIC_IF_ERROR(t3_disc_volume(&g_volume));
    SAT_PANIC_IF_ERROR(t3_menu_cache_directory());
    T3TRACE("MENU DISC OK", 0);
    if(next_survival) {
        __builtin_memcpy(g_arg,arg,BOOT_ARG_BYTES);
        __builtin_memcpy(&g_survival,arg+BOOT_ARG_BYTES,sizeof g_survival);
        g_costume=g_arg[ARG_PICK0]>>ARG_COSTUME_SHIFT;
        g_arg[ARG_PICK0]&=ARG_PICK_ID;
        g_arg[ARG_PICK1]&=ARG_PICK_ID;
        t3_game_options_unpack(g_arg+ARG_OPTIONS,&g_options);
        t3_key_config_unpack(g_arg+ARG_KEYS,&g_keys_cfg);
        survival_pick();
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[ARG_PICK0],T3_VS_SURVIVAL,g_arg[ARG_WINS]+1u);
#endif
        g_arg[ARG_PHASE]=PHASE_FIGHT;
        start_fight();
    }
    init_sfx();
    T3TRACE("MENU SFX OK", 0);
    SAT_PANIC_IF_ERROR(read_text());
    load_text_group(0);
    T3TRACE("MENU TEXT OK", 0);
    T3TRACE("MENU ARG BYTES",arg_bytes);
    if(got_arg && (arg_bytes==BOOT_ARG_BYTES || arg_bytes==BOOT_ARG_BYTES+sizeof g_team_handoff)) {
        __builtin_memcpy(g_arg,arg,sizeof g_arg);
        if(arg_bytes>BOOT_ARG_BYTES)__builtin_memcpy(&g_team_handoff,arg+BOOT_ARG_BYTES,sizeof g_team_handoff);
        g_costume=(uint8_t)(g_arg[ARG_PICK0]>>ARG_COSTUME_SHIFT);
        g_arg[ARG_PICK0]&=ARG_PICK_ID;g_arg[ARG_PICK1]&=ARG_PICK_ID;
    }
    else g_arg[0]=0;                                  /* cold boot: the title first */
    if(g_arg[0]==PHASE_THEATER) {g_theater_cursor=g_arg[ARG_PICK1];g_arg[0]=PHASE_MENU;}   /* back from a THEATER movie */
#if defined(T3_VS_SCREEN)
    if(g_arg[0]==PHASE_TEAM_VS && (g_arg[ARG_FLAGS]&(ARG_TEAM|ARG_BALL))==ARG_TEAM) {
        if(arg_bytes!=BOOT_ARG_BYTES+sizeof g_team_handoff || !t3_team_battle_valid(&g_team_handoff,0))
            SAT_PANIC_IF_ERROR(SAT_ERR_INVALID_ARG);
        vs_compose(&g_arg[ARG_PICK0],T3_VS_VERSUS,g_team_handoff.round+1u);
        g_arg[ARG_PHASE]=PHASE_FIGHT;
        start_fight();
    }
#endif
#if defined(T3_FORCE_PROGRAM)
    {
        /* A cleared Tekken Force run ends here, at its result, then the title. */
        t3_force_handoff_t run;
#if defined(T3_FORCE_RESULT_PROBE)
        if(!got_arg || (arg_bytes!=T3_FORCE_HANDOFF_BYTES && arg[0]!=PHASE_MENU)) {   /* once, not after it */
            const t3_force_handoff_t sample={.level=3,.section=T3_FORCE_SECTION_RESULT,.character=5,
                .flags=T3_FORCE_RESULT_PROBE,.score=123456,.hiscore=234567,.kills=137,
                .bosses={4*4,10*4,13*4+1,19*4},.new_record=1};
            uint8_t block[T3_FORCE_HANDOFF_BYTES];
            t3_force_handoff_pack(&sample,block);
            __builtin_memcpy(arg,block,sizeof block);
            arg_bytes=sizeof block;got_arg=1;
        }
#endif
        if(got_arg && t3_force_handoff_unpack(arg,arg_bytes,&run) && run.section==T3_FORCE_SECTION_RESULT) {
            /* Then the title, from a fresh start: the result's pictures took VDP1 VRAM the select needs,
             * and texture memory is never given back. */
            const uint8_t title[BOOT_ARG_BYTES]={PHASE_MENU};
            force_result_flow(&run);
            SAT_PANIC_IF_ERROR(sat_exec(g_volume,"MENU.BIN",title,sizeof title));
        }
    }
#endif
#ifdef T3_TRACE
    saturn_debug_probe_start();
#endif
    T3TRACE("SAVE UNLOCK READ",g_arg[0]);
    { const sat_result_t unlocked=t3_unlock_save_load(&g_unlocks,g_save_workspace,sizeof g_save_workspace);
      T3TRACE("SAVE UNLOCK RC",unlocked); (void)unlocked; }
    { const sat_result_t options=t3_options_save_load(&g_options,g_save_workspace,sizeof g_save_workspace);
      (void)options; }
    { const sat_result_t keys=t3_keys_save_load(&g_keys_cfg,g_save_workspace,sizeof g_save_workspace);
      (void)keys; }
#if defined(T3_UNLOCK_PROBE_CLEARED)
    g_unlocks.cleared|=T3_UNLOCK_PROBE_CLEARED;   /* test builds: earlier clears, so the next one reaches a late step */
#endif
#if defined(T3_BALL_PROGRAM)
    {
        t3_ball_choice_t played={0};
        T3TRACE("SAVE BALL READ",0);
        if(t3_ball_save_load(&played,g_save_workspace,sizeof g_save_workspace)==SAT_OK)g_ball_played=played.first_done!=0;
        T3TRACE("SAVE BALL BACK",0);
    }
#endif
#if defined(T3_FORCE_PROGRAM)
    {
        /* Doctor B. beaten in Tekken Force opens his select cell. */
        t3_force_progress_t progress={0};
        T3TRACE("SAVE FORCE READ",0);
        if(t3_force_save_load(&progress,g_save_workspace,sizeof g_save_workspace)==SAT_OK && progress.doctor &&
           !(g_unlocks.unlocked&(1u<<T3_UNLOCK_DOCTOR))) {
            t3_unlocks_doctor(&g_unlocks);unlocks_store();
        }
    }
#endif
    if(g_arg[ARG_LADDER]&LADDER_GON) {
        /* The player beat Gon in arcade (FUN_8005696C). */
        t3_unlocks_beat(&g_unlocks,T3_UNLOCK_GON);unlocks_store();
        g_arg[ARG_LADDER]&=(uint8_t)~LADDER_GON;
    }
    if(g_arg[ARG_LADDER]&LADDER_LOST) {
        /* A run that ended in GAME OVER is one statistics update (FUN_80051740, FUN_8004C678). */
        t3_unlocks_played(&g_unlocks,g_arg[ARG_PICK0]);unlocks_store();
        g_arg[ARG_LADDER]&=(uint8_t)~LADDER_LOST;
    }
    if(g_arg[0]==PHASE_ENDING) {
        /* A cleared run (FUN_800B2350): the clear marks and its steps, then the run's statistics update. */
        const unsigned winner=g_arg[ARG_PICK0]==T3_LADDER_TRUE_OGRE?T3_LADDER_OGRE:g_arg[ARG_PICK0];
        t3_unlocks_arcade_clear(&g_unlocks,winner,g_costume);
        t3_unlocks_played(&g_unlocks,winner);unlocks_store();
    }
    T3TRACE("SAVES DONE",g_arg[0]);
#ifdef T3_TRACE
    saturn_debug_probe_stop();
#endif
    unsigned mode=MODE_ARCADE;
    int team_again=0;
#if defined(T3_RANKING_PROBE)
    /* Test builds: reaching the title opens a Survival result of T3_RANKING_PROBE wins for the first character, so
     * the ranking's name entry is seen without playing a run. */
    if(g_arg[0]!=PHASE_SELECT && g_arg[0]!=PHASE_RESULT && g_arg[0]!=PHASE_ENDING) {
        g_arg[0]=PHASE_RESULT;g_arg[4]=(uint8_t)((g_arg[4]&~0x0Cu&~(ARG_TEAM|ARG_BALL))|(1u<<2));
        g_arg[5]=T3_RANKING_PROBE;g_arg[ARG_PICK0]=0;
    }
#endif
    if(g_arg[0]==PHASE_RESULT) {
        if((g_arg[4]&(ARG_TEAM|ARG_BALL))==ARG_TEAM) {
            team_again=team_result_flow();
            if(!team_again)text_palettes(0); /* restore title colors overwritten by team faces */
        }
        else {result_flow();ranking_flow();}
        g_arg[0]=0;
    }
    if(g_arg[0]==PHASE_ENDING) {ending_flow();ranking_flow();g_arg[0]=0;}
    if(g_arg[0]!=PHASE_SELECT)g_arg[ARG_LADDER]=0;   /* back at the title: the run is over */
    if(team_again)mode=MODE_TEAM;
    else if(g_arg[0]!=PHASE_SELECT)mode=title_flow();
#if defined(T3_BALL_PROGRAM)
    const int ball_again=g_arg[0]==PHASE_SELECT && (g_arg[4]&ARG_BALL);
    if(ball_again) {mode=MODE_BALL;g_ball_option=g_arg[ARG_STAGE]&3u;}   /* back from a Tekken Ball match */
    if(mode==MODE_BALL) {
        /* Tekken Ball: the single-player selection with the ball's type after the fighter (the last game's type first), then
         * BALL.BIN (the fight program with the court). The first game is against Gon (modes.md, Tekken Ball: FUN_800B528C). */
        g_select_ball=g_ball_option;
        select_flow(&g_arg[ARG_PICK0],0,1);
        g_ball_option=(uint8_t)g_select_ball;
        {
            /* FUN_800B528C: the first game ever is Gon; later games pick among the unlocked characters of the pool. Both
             * survive the programs' restarts in the internal backup record (ball_save.c): the first-game flag for good (the
             * original saves 0x800982FE with its progress), the met counts for the session (they live in the mode's
             * context, so they restart when Tekken Ball is chosen from the title). ARG_BALL_PLAYED covers a missing
             * or full backup memory within a session. */
            t3_ball_choice_t choice={0};
            (void)t3_ball_save_load(&choice,g_save_workspace,sizeof g_save_workspace);
            if(!ball_again)for(unsigned c=0;c<BALL_CHARACTERS;++c)choice.met[c]=0;
            if(g_arg[4]&ARG_BALL_PLAYED)choice.first_done=1;
            choice.unlocked=BALL_OPPONENT_POOL;choice.lcg=g_now*2654435761u+1u;choice.frame=g_now;
            if(!g_select_two)g_arg[ARG_PICK1]=(uint8_t)(t3_ball_opponent(&choice)>>2);   /* two players: the second picked his own */
            (void)t3_ball_save_store(&choice,g_save_workspace,sizeof g_save_workspace);
        }
        g_arg[0]=PHASE_FIGHT;
        g_arg[ARG_STAGE]=g_ball_option;
        /* the match starts at round 1: the carried rounds are the arcade's (the first-game mark is a flag bit) */
        g_arg[ARG_CARRY_WINS]=g_arg[ARG_CARRY_WINS+1]=g_arg[ARG_CARRY_PLAYED]=0;
        g_arg[4]=(uint8_t)((g_arg[4]&(ARG_DEBUG|ARG_MUSIC_OFF))|ARG_BALL|ARG_BALL_PLAYED|(g_select_two?ARG_VERSUS:0u));
        g_arg[5]=g_arg[6]=g_arg[7]=0;g_arg[ARG_LADDER]=0;
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[1],T3_VS_BALL,1u);   /* TEKKEN BALL: the pre-fight screen the fight program ends */
#endif
        backdrop_show(0);
        fade(0);
        start_program("BALL.BIN");
    }
#endif
#if defined(T3_FORCE_PROGRAM)
    if(g_arg[0]!=PHASE_SELECT && mode==MODE_FORCE) {
        /* Force uses the single-player selection flow, then its own executable. */
        select_flow(&g_arg[ARG_PICK0],0,1);
        t3_force_handoff_t start={0};
        uint8_t block[T3_FORCE_HANDOFF_BYTES];
        t3_force_progress_t progress={0};
        (void)t3_force_save_load(&progress,g_save_workspace,sizeof g_save_workspace);
        start.keys=progress.keys;start.hiscore=progress.hiscore;
        if(progress.doctor)start.flags=T3_FORCE_FLAG_DOCTOR_UNLOCKED;
        for(unsigned i=0;i<4;++i)start.bosses[i]=255u;
        start.character=g_arg[ARG_PICK0];
        start.seed=g_now;
        t3_force_handoff_pack(&start,block);
        backdrop_show(0);
        fade(0);
        SAT_PANIC_IF_ERROR(sat_exec(g_volume,"FORCE.BIN",block,sizeof block));
    }
#endif
    if(g_arg[0]!=PHASE_SELECT && mode==MODE_TEAM) {
        /* Select both teams and pass their state to the fight program. */
        team_select_flow(g_arg);
        g_arg[0]=PHASE_FIGHT;
        g_arg[4]=(uint8_t)((g_arg[4]&(ARG_DEBUG|ARG_MUSIC_OFF))|ARG_TEAM);
        g_arg[5]=g_arg[6]=g_arg[7]=0;g_arg[ARG_LADDER]=0;
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[1],T3_VS_VERSUS,1u);
#endif
        start_fight();
    }
    if(g_arg[0]!=PHASE_SELECT && mode!=MODE_DEMO)
    {
        /* bit 1 practice, bits 2-3 run mode (1 survival, 2 time attack); a fresh run starts at no wins. */
        const unsigned run=mode==MODE_SURVIVAL?1u:mode==MODE_TIME?2u:0u;
        g_arg[4]=(uint8_t)((g_arg[4]&(ARG_DEBUG|ARG_MUSIC_OFF))|(mode==MODE_PRACTICE?2u:0u)|(run<<2)|
            (mode==MODE_VS?ARG_VERSUS:0u));
        g_arg[5]=g_arg[6]=g_arg[7]=0;
    }
    if(mode!=MODE_DEMO && (g_arg[ARG_LADDER]&(LADDER_ON|LADDER_CHALLENGE|LADDER_RETRY))==LADDER_ON) {
        /* The next ladder fight: straight to the VS screen, as FightMain's sub-state 2. */
        ladder_pick();
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[1],T3_VS_ARCADE,g_arg[ARG_STAGE]+1u);
#endif
        g_arg[0]=PHASE_FIGHT;
        start_fight();
    }
    if(mode!=MODE_DEMO) {
        /* Blank, as the original's transition screen, with the loading note its level changes use
         * (font 0, colour 6, at 242, 422): the select's art and portraits take a few seconds to read. */
        pads_t pads;
        backdrop_show(0);
        fade(0);
        for(unsigned i=0;i<3u;++i) {
            frame_begin(&pads);
            rect(0,0,SCREEN_W,SCREEN_H,CODE_BLACK);
            pic_left(TX_NOW_LOADING,MENU_BG_W-(int)g_text_size[TX_NOW_LOADING][0]-18,422*448/480);
            frame_end();
        }
    }
    if(mode==MODE_DEMO) {
        /* The demonstration: two CPU fighters from a rotation, ended by any button. */
#if defined(T3_DEMO_PAIR)
        static const uint8_t pairs[][2]={{T3_DEMO_PAIR}};
        const unsigned pair=0;
#else
        static const uint8_t pairs[][2]={{1,8},{0,3},{7,4},{14,15},{5,2},{9,6}};
        const unsigned pair=(g_now/2u)%(sizeof pairs/sizeof pairs[0]);
#endif
        g_arg[0]=PHASE_DEMO;g_arg[1]=pairs[pair][0];g_arg[2]=pairs[pair][1];
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[1],T3_VS_DEMO,1u);
#endif
        start_fight();
    }
    if((g_arg[ARG_LADDER]&(LADDER_ON|LADDER_RETRY))==(LADDER_ON|LADDER_RETRY) && !g_options.character_change) {
        /* CONTINUE with CHARACTER CHANGE AT CONTINUE off: the same fight starts again with the same fighters. */
        g_arg[ARG_LADDER]=LADDER_ON;
#if defined(T3_VS_SCREEN)
        vs_compose(&g_arg[ARG_PICK0],T3_VS_ARCADE,g_arg[ARG_STAGE]+1u);
#endif
        g_arg[0]=PHASE_FIGHT;
        start_fight();
    } else select_flow(&g_arg[1],((g_arg[4]>>2)&3u)==T3_RUN_ARCADE && !(g_arg[4]&(ARG_PRACTICE|ARG_VERSUS)) &&
        !(g_arg[ARG_LADDER]&LADDER_CHALLENGE),0);
    g_arg[0]=PHASE_FIGHT;
    start_fight();
    for(;;) {}
}
