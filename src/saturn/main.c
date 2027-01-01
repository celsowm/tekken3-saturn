/*
 * Tekken 3 Saturn - experimental fighting prototype.
 * Uses only installed LibSaturn public APIs. By default the characters are
 * original procedural assets; T3_LOCAL_KMD explicitly opts into a private
 * user-supplied static KMD preview, never used for public CI.
 */
#include <stdint.h>
/* The CONTINUE?/GAME OVER sounds cost High WRAM the self-test build (extra code) has no room for. */
#if defined(T3_LADDER_SELFTEST)
#define ARCADE_SFX(code) ((void)0)
#else
#define ARCADE_SFX(code) t3_sfx_play_code(code)
#endif

#include "practice_data.h"
#include "practice_menu.h"
#include "pause_menu.h"
#include "game_options.h"
#include "key_config.h"
#include "practice_keys.h"
#include "practice_signal.h"
#include "practice_commands.h"
#if defined(T3_PRACTICE_ICONS)
#include "practice_icons.h"
#endif
#if defined(T3_PRACTICE_FONT)
#include "practice_font.h"
#include "practice_hud.h"
#endif
#include "fighter_light.h"
#if defined(T3_ARCADE_CART)
#include "arcade_cart.h"
#endif
#include "fight.h"
#include "sim_profile.h"
#include "frame_timeline.h"
#if defined(T3_BENCH_PROBE)
#include "bench_probe.h"
#else
enum { T3_BENCH_PROBE_PAGES=0 };
#define t3_bench_probe_start() SAT_OK
#define t3_bench_probe_zoom() ((void)0)
#define t3_bench_probe_finish() SAT_OK
#define t3_bench_probe_draw(hud,page) SAT_OK
#endif
#include "bench_kernels.h"
#if defined(T3_BENCH_KERNELS)
enum { T3_BENCH_KERNEL_PAGES=1 };
#else
enum { T3_BENCH_KERNEL_PAGES=0 };
#define t3_bench_kernels_gate(on) ((void)0)
#endif
#include "bench_insn.h"
#if defined(T3_BENCH_INSN)
enum { T3_BENCH_INSN_PAGES=1 };
#else
enum { T3_BENCH_INSN_PAGES=0 };
#define t3_bench_insn_run() SAT_OK
#define t3_bench_insn_draw(hud) SAT_OK
#endif
#include "tick_clock.h"
#if defined(T3_CAPTURE_INPUT_TAPE) || defined(T3_REPLAY_INPUT_TAPE)
#include "input_tape.h"
#endif
#include "characters.h"
#if defined(T3_BALL_PROGRAM)
#include "ball_render.h"
#include "ball_backdrop.h"
#include "ball_hud_art.h"
#include "psx_viewport.h"
static uint8_t g_ball_pad2;   /* a controller in port 2: the mode line's coin prompt says PUSH P2 START */
#endif
#if defined(T3_VDP1_COVERAGE_PROBE)
#include "coverage_probe.h"
#endif
#include "saturn/dma.h"
#include "saturn/app.h"
#include "saturn/color.h"
#include "saturn/font.h"
#include "saturn/hud.h"
#include "saturn/input.h"
#include "saturn/loader.h"
#include "saturn/render3d.h"
#include "saturn/scene.h"
#include "saturn/scene3d.h"
#include "saturn/video.h"
#include "version.h"
#include "saturn/asset_memory.h"
#include "saturn/texture_memory.h"
#include "saturn/vdp1.h"
#if defined(T3_ORIGINAL_TITLE) || defined(T3_FIGHTER_PACKS)
#include "disc.h"
#endif
#include "arcade_ladder.h"
#include "boot_arg.h"
#include "team_data.h"
#if defined(T3_TEAM_RECOVERY)
#include "t3_team_recovery.h"
#endif
#include "run_rules.h"
#include "saturn/time.h"
#if defined(T3_OVERLAP_VDP1) || defined(T3_FIGHTER_PACKS)
#include "saturn/irq.h"
#endif
#if defined(T3_NATIVE_COMMANDS)
#include "saturn/vdp1_command_batch.h"
static sat_vdp1_command_batch_t g_native_commands;
volatile uint32_t g_t3_native_command_frames;
volatile uint32_t g_t3_cached_stage_faces;
#endif
#include "cold_data.h"
#include "diagnostics.h"
#include "placement.h"
#include "move_probe.h"
#if defined(T3_POSE_HELPER)
#include "pose_helper.h"
#endif
#if defined(T3_FIGHTER_LIGHTING)
#include "fighter_light.h"
#endif
#if defined(T3_FIGHTER_MESH_SHADOWS)
#include "fighter_shadow.h"
#endif
#include "perf.h"
#include "sfx.h"
#include "flipbook_burst.h"
#if defined(T3_FIGHTER_PACKS)
#include "fighter_pack.h"
#include "saturn/exec.h"
#endif

/* A name's art width in texels (character record byte +5) and its sheet width
 * padded to the VDP1's 8-texel multiple. */
#if defined(T3_FIGHTER_PACKS)
#define NAME_WIDTH(player) ((int)t3_fighter_pack(player)->name_width)
#else
#ifndef T3_ACTOR1_NAME_WIDTH
#define T3_ACTOR1_NAME_WIDTH 26
#endif
#define NAME_WIDTH(player) ((player)?T3_ACTOR1_NAME_WIDTH:32)
#endif
#define NAME_PADDED(player) ((NAME_WIDTH(player)+7)&~7)
#define NAME_PLATE(player) ((NAME_WIDTH(player)+8)*7/8+(((NAME_WIDTH(player)+8)*7)%8!=0))
#include "stage_cdda.h"
#if defined(T3_ADX_MUSIC)
#include "adx_music.h"
#include "ima_meta.h"
#endif
#if defined(T3_ORIGINAL_HUD)
#include "original_hud.h"
#include "psx_hud_messages.h"
#include "sh2_divide.h"
#endif
#include "combat_events.h"
#if defined(T3_PARTICLE_PREPARE)
#include "particle_prepare.h"
#if defined(T3_PARTICLE_TICK_AUDIT)
/* First visible prepared images: game tick, source frame, visible count. */
volatile uint32_t g_t3_particle_tick_audit[32][3];
volatile uint32_t g_t3_particle_tick_audit_count;
#endif
#endif
#if defined(T3_SLAVE_SIMULATION)
#include <saturn/parallel.h>
_Static_assert(T3_CLIP_COUNT==1,"Slave simulation currently requires the original single-clip bridge");
#endif
#include "stage_rules.h"
#if defined(T3_FIGHTER_PACKS)
#include "t3_roster.h"
#endif
#if defined(T3_VDP2_FLOOR)
#include "stage_vdp2.h"
#if defined(T3_VS_SCREEN)
#include "vs_screen.h"
#if defined(T3_KERNEL_VERIFY_FUZZ)
#include "kernel_verify.h"
#endif
#endif
#endif
#if defined(T3_CPU_DIAGNOSTICS) || defined(T3_FIGHTER_PACKS)
#include <saturn/sh2.h>
#include <saturn/parallel.h>
volatile uint32_t g_t3_boot_master_entry;
uint32_t g_t3_boot_cache[2] __attribute__((section(".wram_l")));
volatile uint32_t g_t3_boot_slave_verified;
static void capture_cpu_cache(void* context,uint32_t first,uint32_t last) {
    uint32_t* out=context;
    for(uint32_t i=first;i<last;++i)out[i]=sat_sh2_cache_control();
}
#if T3_TEST_CACHE_OFF
static void test_cache_off(void) {
    volatile uint8_t* const ccr=(volatile uint8_t*)0xFFFFFE92u;
    *ccr=0x10u;*ccr=0u;
}
static void test_cache_off_uncached(void) {
    /* The manual wants CCR written from the cache-through area. */
    ((void(*)(void))((uintptr_t)test_cache_off|0x20000000u))();
}
static void test_cache_off_slave(void* context,uint32_t first,uint32_t last) {
    (void)context;
    for(uint32_t i=first;i<last;++i)if(i==1u)test_cache_off_uncached();
}
#endif
static void capture_boot_cache(void) {
    g_t3_boot_cache[0]=sat_sh2_cache_control();g_t3_boot_cache[1]=UINT32_MAX;
    g_t3_boot_slave_verified=0;
    sat_parallel_stats_t before={0},after={0};
    if(!sat_parallel_initialized() || !sat_parallel_slave_available() ||
       sat_parallel_stats(&before)!=SAT_OK || before.queued ||
       before.submitted!=before.completed || before.failed || before.cancelled)return;
    if(sat_parallel_for(0,2,1,capture_cpu_cache,g_t3_boot_cache,
            g_t3_boot_cache,sizeof(g_t3_boot_cache))==SAT_OK &&
       sat_parallel_stats(&after)==SAT_OK &&
       after.submitted==before.submitted+1 && after.completed==before.completed+1 &&
       after.slave_tasks==before.slave_tasks+1 && !after.failed && !after.cancelled)
        g_t3_boot_slave_verified=1;
    else g_t3_boot_cache[1]=UINT32_MAX;
}
#endif

#if defined(T3_BALL_PROGRAM)
#define T3_BALL_FACES BALL_RENDER_FACES   /* the ball, its shadow and the court's lines */
#else
#define T3_BALL_FACES 0u
#endif
#if defined(T3_VDP2_FLOOR) && defined(T3_FIGHTER_MESH_SHADOWS)
#define T3_STAGE_SCENE_CAPACITY (T3_FACE_COUNT*2u+16u+2u*T3_SHADOW_MAX_FACES+T3_BALL_FACES)
#elif defined(T3_VDP2_FLOOR)
#define T3_STAGE_SCENE_CAPACITY (T3_FACE_COUNT*2u+16u+T3_BALL_FACES)
#else
#define T3_STAGE_SCENE_CAPACITY T3_SCENE_CAPACITY
#endif
enum { W = 320, H = 224, FACE_CAP = T3_STAGE_SCENE_CAPACITY, HUD_COMMANDS = 192, REPORT_COMMANDS = 256,
       HUD_FRAME_Y=47,HUD_CPU_Y=3,HUD_MASTER_CACHE_X=88,HUD_SLAVE_CACHE_X=168 };
#define FX(x) ((sat_fx16_t)((x) * SAT_FX16_ONE))
#define Q(x)  ((sat_fx16_t)((x) * (SAT_FX16_ONE / 100)))

/* Fully initialized by t3_match_reset before any read. */
/* Reference traces occupy High WRAM. Keep the two auxiliary frontend
 * snapshots in the diagnostic's spare Low WRAM; the owned PS1 match stays
 * in its normal placement and the 16 KiB Master stack reserve is preserved. */
#if defined(T3_REFERENCE_REPLAY)
#define T3_FRONTEND_WRAM __attribute__((section(".wram_l")))
#else
#define T3_FRONTEND_WRAM T3_HOT_WRAM
#endif
static t3_match_t g_game T3_FRONTEND_WRAM;
static t3_tick_clock_t g_tick_clock;
#if defined(T3_SLAVE_SIMULATION)
/* Up to three ticks run after an image is captured, so an image is at most
 * three ticks behind the simulation. With two, a late image ran its third
 * tick before the capture while the Master waited, which made the next image
 * late too (THIRTY_IMAGE_GATE.md). */
#if !defined(T3_DEFERRED_TICKS)
#define T3_DEFERRED_TICKS 4u
#endif
enum { SIMULATION_TASK=0x101u,SIMULATION_TIMEOUT=60000u,DEFERRED_TICKS=T3_DEFERRED_TICKS };
typedef struct {
    sat_pad_state_t pads[2];
    uint32_t first,count,epoch;
    t3_practice_settings_t practice;   /* practice's menu settings (the Slave applies them) */
    uint16_t practice_pad,practice_pressed;   /* the player's physical pad word and its new presses (key ring, guide) */
} simulation_job_t;
static simulation_job_t g_simulation_job T3_HOT_WRAM;
/* Simulation and fused actor preparation run sequentially on this stack.
 * Keep its size in step with simulation_stack.S. */
uint8_t g_t3_simulation_stack[6656] __attribute__((aligned(16)));
static t3_match_t g_image_match T3_FRONTEND_WRAM;
#if defined(T3_ORIGINAL_HUD) && defined(T3_ENABLE_PSX_OWNED_MATCH)
static t3_psx_hud_bar_t g_image_hud_bars[2]
#if defined(T3_PARTICLE_ORDERED_MASK_PROBE)
    __attribute__((section(".wram_l")))
#endif
    ;
#endif
#if defined(T3_ORIGINAL_HUD)
static int32_t g_image_round[13]
#if defined(T3_PARTICLE_ORDERED_MASK_PROBE)
    __attribute__((section(".wram_l")))
#endif
    ;
#else
static int32_t g_image_round[6];
#endif
static uint32_t g_simulation_epoch=1u,g_slave_simulation_epoch;
volatile uint32_t g_t3_slave_sim_frames,g_t3_slave_sim_jobs,g_t3_slave_sim_ticks;
volatile uint32_t g_t3_slave_sim_pose_tick,g_t3_slave_sim_pose_lag;
volatile uint32_t g_t3_slave_sim_wait_ms,g_t3_slave_sim_max_wait_ms;
#endif
/* T3_SLAVE_FRT_PROBE: Slave FRT (/128) totals, read from a Mednafen save
 * state (scripts/mednafen_state.py): [0] ticks, [1] actor preparation,
 * [2] stage tables, [3] stage builds by the Slave, [4] by the Master,
 * [5] the cache purge at simulation entry, [6] its call count, [7] its worst
 * call. Off by default: the probe is a measurement build, never a release. */
#if defined(T3_SLAVE_FRT_PROBE) || (defined(T3_FIGHTER_PACKS) && defined(T3_VDP2_FLOOR) && !defined(T3_BALL_PROGRAM))
/* The frame-rate meter reads [0] to [2] and [7] (the Slave's CCR) through the cache-through alias. */
#if defined(T3_SLAVE_FRT_PROBE)
volatile uint32_t g_t3_slave_frt[8] __attribute__((section(".wram_l")));
#else
volatile uint32_t g_t3_slave_frt[8];
#endif
#define T3_SLAVE_FRT_ON 1
#define SLAVE_FRT_START(name) const uint16_t name=sat_time_frc()
#define SLAVE_FRT_ADD(slot,name) (g_t3_slave_frt[slot]+=(uint16_t)(sat_time_frc()-(name)))
#define SLAVE_FRT_COUNT(slot) (++g_t3_slave_frt[slot])
#define SLAVE_FRT_RESET() do{for(unsigned i_=0;i_<8u;++i_)g_t3_slave_frt[i_]=0;}while(0)
#else
#define SLAVE_FRT_START(name) do{}while(0)
#define SLAVE_FRT_ADD(slot,name) do{}while(0)
#define SLAVE_FRT_COUNT(slot) do{}while(0)
#define SLAVE_FRT_RESET() do{}while(0)
#endif
#if defined(T3_EFFECT_RING)
/* W3.2 of docs/POST_VRAM_FRAME_RATE_PLAN.md: the cost of every effect image
 * (an image with visible hit particles), keeping the worst 32 by total FRT.
 * One record is EFFECT_RING_FIELDS words:
 *  0 tick, 1 image serial, 2 particles total, 3 particles visible,
 *  4 live fighter faces, 5 sorted OT entries, 6 mixed-OT FRT,
 *  7 coverage FRT, 8 OT sort FRT, 9 compose FRT, 10 particle prepare FRT,
 *  11 flush FRT, 12 VDP1 commands, 13 faces submitted, 14 sim ticks,
 *  15 original projection calls, 16 faces examined, 17 faces in front of
 * the farthest particle. */
enum { EFFECT_RING_FIELDS=20u, EFFECT_RING_SLOTS=32u };
volatile uint32_t g_t3_effect_ring[EFFECT_RING_FIELDS*EFFECT_RING_SLOTS];
volatile uint32_t g_t3_effect_ring_count,g_t3_effect_ring_worst,g_t3_effect_ring_images;
static uint32_t g_effect_prev_projection;
static uint32_t effect_ring_cost(const uint32_t* rec) {
    return rec[6]+rec[10]+rec[11];
}
static void effect_ring_add(const uint32_t* rec) {
    ++g_t3_effect_ring_images;
    const uint32_t cost=effect_ring_cost(rec);
    if(g_t3_effect_ring_count<EFFECT_RING_SLOTS) {
        uint32_t* slot=&g_t3_effect_ring[g_t3_effect_ring_count*EFFECT_RING_FIELDS];
        for(unsigned i=0;i<EFFECT_RING_FIELDS;++i)slot[i]=rec[i];
        ++g_t3_effect_ring_count;
        if(g_t3_effect_ring_count==EFFECT_RING_SLOTS) {
            uint32_t min=0xffffffffu;
            for(unsigned s=0;s<EFFECT_RING_SLOTS;++s) {
                const uint32_t c=effect_ring_cost(&g_t3_effect_ring[s*EFFECT_RING_FIELDS]);
                if(c<min)min=c;
            }
            g_t3_effect_ring_worst=min;
        }
        return;
    }
    if(cost<=g_t3_effect_ring_worst)return;
    unsigned slot=0;uint32_t min=cost;
    for(unsigned s=0;s<EFFECT_RING_SLOTS;++s) {
        const uint32_t c=effect_ring_cost(&g_t3_effect_ring[s*EFFECT_RING_FIELDS]);
        if(c<min){min=c;slot=s;}
    }
    uint32_t* dst=&g_t3_effect_ring[slot*EFFECT_RING_FIELDS];
    for(unsigned i=0;i<EFFECT_RING_FIELDS;++i)dst[i]=rec[i];
    g_t3_effect_ring_worst=min;
}
#endif
static sat_scene_t g_scene;
/* Scene scratch uses the Saturn's existing second MiB. Keep authored banks
 * and hot actor data in High WRAM; the linker checks both memory budgets. */
#if defined(T3_PROJECTED_FACE_QUEUE)
static sat_scene3d_face_t g_faces[T3_COLD_FACES] __attribute__((section(".wram_l")));
#else
static sat_scene3d_face_t g_faces[FACE_CAP] __attribute__((section(".wram_l")));
#endif
#if defined(T3_PROJECTED_FACE_QUEUE)
#if defined(T3_NATIVE_COMMANDS)
static sat_scene3d_projected_face_t g_projected_faces[FACE_CAP] __attribute__((section(".wram_l")));
#else
static sat_scene3d_projected_face_t g_projected_faces[FACE_CAP];
#endif
#if defined(T3_DIRECT_FACE_SPANS)
static uint16_t g_projected_indices[FACE_CAP];
#endif
#endif
#if defined(T3_HIGH_SORT_KEYS)
static uint32_t g_keys[FACE_CAP];
#else
static uint32_t g_keys[FACE_CAP] T3_HOT_WRAM;
#endif
#if defined(T3_HIGH_SORT_KEYS) || (defined(T3_HIGH_WORK_BUFFERS) && defined(T3_ORIGINAL_FIGHTER_OT))
static uint16_t g_order[FACE_CAP];
#elif defined(T3_MIXED_OT_DIAGNOSTIC) || !defined(T3_ORIGINAL_FIGHTER_OT)
/* Without the original OT (the plain-compose candidate) High WRAM is short: the order goes to Low. */
static uint16_t g_order[FACE_CAP] __attribute__((section(".wram_l")));
#else
static uint16_t g_order[FACE_CAP] T3_HOT_WRAM;
#endif
/* The fight registers at most one disc source and one asset (the music track, adx_music.c) and keeps no file open or
 * cache block: LibSaturn's default registry (32 mounts, 16 handles, 32 assets, 32 cache blocks, 4 prefetch requests,
 * 13 KiB) is more than it can fill. Two slots of each leave room for a second track. */
static sat_file_mount_slot_t g_asset_mounts[2] T3_HOT_WRAM;
static sat_file_handle_slot_t g_asset_handles[2] T3_HOT_WRAM;
static sat_asset_slot_t g_asset_entries[2] T3_HOT_WRAM;
static sat_asset_cache_slot_t g_asset_cache[1] T3_HOT_WRAM;
static sat_asset_prefetch_slot_t g_asset_prefetch[1] T3_HOT_WRAM;
SAT_ASSET_MEMORY(g_asset_mounts, g_asset_handles, g_asset_entries, g_asset_cache, g_asset_prefetch);
/* The fight registers no texture through sat_texture_create (the fighters' textures go to VDP1 through the texture
 * arena; a fight sampled on Ymir had every one of LibSaturn's 64 slots unused): the default registry (64 textures,
 * 64 regions, 128 buckets, 5 KiB) is dead weight. Four of each keep the API usable. */
static sat_texture_slot_t g_texture_slots[4] T3_HOT_WRAM;
static sat_texture_region_slot_t g_texture_regions[4] T3_HOT_WRAM;
static uint16_t g_texture_buckets[4] T3_HOT_WRAM;
SAT_TEXTURE_MEMORY(g_texture_slots, g_texture_regions, g_texture_buckets);
/* Explicitly cleared and uploaded by HUD initialization before its first use. */
static sat_ascii_font_t g_font __attribute__((section(".wram_l")));
static sat_hud_t g_hud;
#ifndef T3_VIEWPORT_SIGN
#define T3_VIEWPORT_SIGN 2
#endif
#ifndef T3_VIEWPORT_DX
#define T3_VIEWPORT_DX 6
#endif
static sat_camera3d_t g_camera;
#if defined(T3_NATIVE_COMMANDS)
enum { STAGE_FACES=60 };
static sat_view_cache_item_t g_stage_storage[STAGE_FACES] __attribute__((section(".wram_l")));
static sat_view_cache_camera_t g_stage_camera __attribute__((section(".wram_l")));
static sat_view_cache_t g_stage_cache;
static uint16_t g_stage_count,g_stage_face,g_stage_cursor,g_stage_ready_count;
static const sat_view_cache_item_t* g_stage_ready;
static uint8_t g_stage_baking;
#endif
#if defined(T3_STAGE_HUD) || \
    (defined(T3_NATIVE_PHASE_PROBE) && !defined(T3_NATIVE_PHASE_PROBE_SILENT)) || \
    (defined(T3_NATIVE_WAIT_PROBE) && !defined(T3_NATIVE_WAIT_PROBE_SILENT))
static uint8_t g_show_profiler=1;
#else
static uint8_t g_show_profiler;
#endif
/* OPTION MODE's music switch, and the readings of the hardware report. */
static uint8_t g_music_off;
/* GAME OPTION of this session, from the boot argument (the menu saves it; see options_save.h). Tekken Ball keeps its
 * own rules, so its build holds the defaults only: the Ball program is short of Work RAM High. */
#if defined(T3_BALL_PROGRAM)
static const t3_game_options_t g_options={T3_DIFFICULTY_MEDIUM,1,2,0,0,0,0,T3_BGM_ARRANGE,T3_SPEAKER_STEREO};
#else
static t3_game_options_t g_options;
#endif
/* The fight's music is off by the menu's switch or by GAME OPTION's BGM SELECT SILENT. */
static int fight_music_off(void) {return g_music_off || g_options.bgm==T3_BGM_SILENT;}
static sat_result_t g_cdda_result,g_cd_status_result;
static sat_cd_status_t g_cd_status;
#if defined(T3_ADX_MUSIC)
static uint8_t g_adx_on;   /* the ADX stream owns the drive and the music */
static uint8_t g_adx_due;  /* this frame's music service has not run yet (see simulation_join) */

/* The ADX decode is the Master's largest audio cost (a 44.1 kHz stereo track, about a fifth of the Master on Ymir).
 * Run in series it pushed images from two fields to three; run while the Master waits for the Slave it is hidden. */
static void adx_service_due(void) {
    if(!g_adx_due)return;
    g_adx_due=0;
    t3_adx_music_service();
}
#endif
static uint32_t g_end_frame_ms,g_end_frame_sum_ms,g_end_frame_avg_ms,g_rate_sample_ticks,g_tick_rate_x10;
static uint32_t g_render_work_ms, g_render_submissions;
#if defined(T3_NATIVE_WAIT_PROBE)
static uint32_t g_t3_submit_ticks_last, g_t3_submit_ticks_sum, g_t3_submit_ticks_count;
static uint32_t g_t3_native_sim_ticks, g_t3_native_prepare_ticks;
static uint32_t g_t3_native_flush_ticks, g_t3_native_hud_ticks, g_t3_native_join_ticks;
static uint32_t g_t3_native_pre_ticks, g_t3_native_post_ticks;
/* Whole-run image statistics: duration buckets, and phase sums by the
 * image's tick count ([0] 2, [1] 3+, [2] 1), with each class's whole
 * duration (vblank wait included). */
static uint32_t g_t3_hist[4], g_t3_by_ticks[3][6], g_t3_by_ticks_n[3], g_t3_duration_sum[3];
/* From the start of preparation to the Slave's dispatch, summed the same way. */
static uint16_t g_t3_prepare_started_frc, g_t3_dispatch_ticks;
static volatile uint32_t g_t3_dispatch_sum[3];
/* The Master's own work (the image less its vblank and join waits), by
 * tick count: <6000, <6500, <7000, <7465, more. */
static volatile uint32_t g_t3_own_hist[3][5];
static uint32_t g_t3_native_painter_ticks, g_t3_native_emit_ticks;
static uint32_t g_t3_painter_sum, g_t3_emit_sum, g_t3_flush_samples;
#endif
#if defined(T3_OVERLAP_VDP1)
volatile uint32_t g_t3_vdp1_overlap_frames;
#endif
static uint32_t g_rate_sample_vblank, g_rate_sample_frames, g_rate_x10;
#if defined(T3_FIGHTER_PACKS) && defined(T3_VDP2_FLOOR) && !defined(T3_BALL_PROGRAM)
#define T3_RATE_METER 1
/* The frame-rate meter (DEBUG report). Per image, in FRT ticks summed over about a second: the wait at the
 * top of the loop, the waits for the Slave, the time in t3_stage_vdp2_present and sat_end_frame, and the
 * whole image. The view holds the last second: averages in 0.1 ms, pictures by fields shown, and so on. */
enum { VIEW_CPU,VIEW_JOIN,VIEW_END,VIEW_TOP,VIEW_LATENCY,VIEW_LATE,VIEW_HOLD,
       VIEW_SLAVE_TICK=VIEW_HOLD+6,VIEW_SLAVE_PREP,VIEW_SLAVE_STAGE,VIEW_MASTER_TICK,VIEW_SLAVE_CCR,VIEW_COUNT };
/* view stays at word 14 (scripts/rate_meter_series.py); the Slave's sums follow it. */
static struct {
    uint32_t top,join,end,all,images,late,holds[6],latency[2],view[VIEW_COUNT];
    uint32_t master_tick,master_ticks,slave[3],slave_ticks;
} g_meter;
#define g_meter_top g_meter.top
#define g_meter_join g_meter.join
#define g_meter_end g_meter.end
#define g_meter_all g_meter.all
#define g_meter_images g_meter.images
#define g_meter_late g_meter.late
#define g_meter_holds g_meter.holds
#define g_meter_latency g_meter.latency
#define g_meter_view g_meter.view
static uint8_t g_pace=1;
static uint32_t meter_ticks(void){return (uint32_t)sat_time_ticks();}
static uint32_t meter_tenth_ms(uint32_t ticks,uint32_t images) {
    const uint64_t per=(uint64_t)sat_time_frequency_hz()*images;
    return per?(uint32_t)(((uint64_t)ticks*10000u+per/2u)/per):0u;
}
static void meter_snapshot(uint32_t late_swaps) {
    const uint32_t n=g_meter_images;
    const uint32_t own=g_meter_all-g_meter_top-g_meter_join-g_meter_end;
    g_meter_view[VIEW_CPU]=meter_tenth_ms(own,n);
    g_meter_view[VIEW_JOIN]=meter_tenth_ms(g_meter_join,n);
    g_meter_view[VIEW_END]=meter_tenth_ms(g_meter_end,n);
    g_meter_view[VIEW_TOP]=meter_tenth_ms(g_meter_top,n);
    const uint32_t latency[2]={g_t3_swap_latency_sum,g_t3_swap_latency_count};
    const uint32_t lc=latency[1]-g_meter_latency[1];
    g_meter_view[VIEW_LATENCY]=lc?((latency[0]-g_meter_latency[0])*10u+lc/2u)/lc:0u;
    g_meter_latency[0]=latency[0];g_meter_latency[1]=latency[1];
    g_meter_view[VIEW_LATE]=late_swaps-g_meter_late;g_meter_late=late_swaps;
    for(unsigned i=0;i<6u;++i) {
        const uint32_t h=g_t3_swap_holds[i];
        g_meter_view[VIEW_HOLD+i]=h-g_meter_holds[i];g_meter_holds[i]=h;
    }
    {   /* the Slave's FRT sums, read past the Master's cache; its ticks are timed on its own FRT */
        const volatile uint32_t* const slave=(const volatile uint32_t*)((uintptr_t)g_t3_slave_frt|0x20000000u);
        const uint32_t ticks=*(const volatile uint32_t*)((uintptr_t)&g_t3_slave_sim_ticks|0x20000000u);
        const uint32_t sum[3]={slave[0],slave[1],slave[2]},done=ticks-g_meter.slave_ticks;
        g_meter_view[VIEW_SLAVE_TICK]=meter_tenth_ms(sum[0]-g_meter.slave[0],done);
        g_meter_view[VIEW_SLAVE_PREP]=meter_tenth_ms(sum[1]-g_meter.slave[1],n);
        g_meter_view[VIEW_SLAVE_STAGE]=meter_tenth_ms(sum[2]-g_meter.slave[2],n);
        for(unsigned i=0;i<3u;++i)g_meter.slave[i]=sum[i];
        g_meter.slave_ticks=ticks;
        g_meter_view[VIEW_SLAVE_CCR]=slave[7];
        g_meter_view[VIEW_MASTER_TICK]=meter_tenth_ms(g_meter.master_tick,g_meter.master_ticks);
        g_meter.master_tick=g_meter.master_ticks=0;
    }
    g_meter_top=g_meter_join=g_meter_end=g_meter_all=g_meter_images=0;
}
#endif


/* Read by emulator/debugger using the ELF symbol g_t3_diagnostics.
 * frame_serial is written last: it marks a complete snapshot. */
volatile t3_diagnostics_t g_t3_diagnostics __attribute__((section(".wram_l")));

enum {
    BOOT_MODEL, BOOT_PLAYER1, BOOT_PLAYER2, BOOT_MOVES, BOOT_POSES, BOOT_READY,
    LOADING_TITLE_Y = 64, LOADING_LABEL_Y = 100, LOADING_STAGE_Y = 124,
    LOADING_BAR_Y = 160, LOADING_CREDIT_Y = 200, LOADING_PERCENT_MAX = 100,
    FRAME_BACKGROUND = SAT_RGB555(2,3,8), LOADING_FILL = SAT_RGB555(28,5,4)
};

#if defined(T3_VS_SCREEN)
/* The VS screen is up: nothing drawn with VDP1 would show. */
#define loading_frame(completed,stage) ((void)(completed))
#else
static void loading_frame(unsigned completed, const char* stage) {
    sat_loading_screen_t screen;
    sat_loading_screen_default(&screen);
    screen.background = FRAME_BACKGROUND;
    screen.fill = LOADING_FILL;
    screen.y = LOADING_BAR_Y;
    SAT_PANIC_IF_ERROR(sat_wait_vblank());
    SAT_PANIC_IF_ERROR(sat_set_clear_color(screen.background));
    SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(screen.background));
    SAT_PANIC_IF_ERROR(sat_begin_frame());
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud, "TEKKEN 3 " T3_VERSION, W / 2, LOADING_TITLE_Y));
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud, "LOADING", W / 2, LOADING_LABEL_Y));
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud, stage, W / 2, LOADING_STAGE_Y));
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud, "MADE USING celsowm/libsaturn", W / 2, LOADING_CREDIT_Y));
    SAT_PANIC_IF_ERROR(sat_loading_screen_draw_bar(&screen,
        (uint16_t)(completed * LOADING_PERCENT_MAX / BOOT_READY)));
    SAT_PANIC_IF_ERROR(sat_end_frame());
}
#endif

static void character_loading_progress(void* context, t3_character_load_stage_t stage) {
    (void)context;
    switch (stage) {
    case T3_CHARACTER_LOAD_MODEL_READY: loading_frame(BOOT_PLAYER1, "PLAYER 1"); break;
    case T3_CHARACTER_LOAD_PLAYER1_READY: loading_frame(BOOT_PLAYER2, "PLAYER 2"); break;
    case T3_CHARACTER_LOAD_PLAYER2_READY: loading_frame(BOOT_MOVES, "MOVE DATA"); break;
    }
}

/* Inline: the original camera build uses neither helper. */
static inline sat_vec3_t vec(sat_fx16_t x, sat_fx16_t y, sat_fx16_t z) {
    sat_vec3_t v = {x, y, z};
    return v;
}
static inline sat_fx16_t from_q8(int32_t v) {
    return (sat_fx16_t)(v * (SAT_FX16_ONE / 256));
}

#if !defined(T3_VDP2_FLOOR)
static void quad(sat_vec3_t a, sat_vec3_t b, sat_vec3_t c, sat_vec3_t d,
                 uint16_t color) {
    sat_quad3_t q = {{a, b, c, d}};
    sat_scene3d_material_t m = {0};
    m.kind = SAT_SCENE3D_RGB;
    m.rgb555 = color;
    m.color_calc_slot = SAT_INDEXED_SOLID_OPAQUE;
#if defined(T3_NATIVE_COMMANDS)
    const uint16_t face=g_stage_face++;
    if(g_stage_ready && g_stage_cursor<g_stage_ready_count &&
       g_stage_ready[g_stage_cursor].tag==face && g_stage_ready[g_stage_cursor].color==color) {
        SAT_PANIC_IF_ERROR(sat_scene_queue_baked_view_item_material(
            &g_scene,&g_stage_ready[g_stage_cursor++],&m,0));
        return;
    }
    if(g_stage_baking) {
        const sat_result_t cached=sat_view_cache_append_world(&g_stage_cache,&q,color,face);
        if(cached!=SAT_ERR_UNSUPPORTED)SAT_PANIC_IF_ERROR(cached);
    }
#endif
    SAT_PANIC_IF_ERROR(sat_scene_submit_quad(&g_scene, &q, &m, 0));
}

/* All six sides are submitted to the same global painter, rather than
 * submitting per-object and getting incorrectly ordered overlapping actors.
 * Front face is the -Z side (the camera looks from -Z). */
static void box3(sat_fx16_t x, sat_fx16_t y, sat_fx16_t z,
                 sat_fx16_t hx, sat_fx16_t hy, sat_fx16_t hz,
                 uint16_t front, uint16_t side, uint16_t top) {
    sat_fx16_t xl = x - hx, xr = x + hx;
    sat_fx16_t yb = y - hy, yt = y + hy;
    sat_fx16_t zn = z - hz, zf = z + hz;
    quad(vec(xr,yt,zn),vec(xl,yt,zn),vec(xl,yb,zn),vec(xr,yb,zn),front);
    quad(vec(xl,yt,zf),vec(xr,yt,zf),vec(xr,yb,zf),vec(xl,yb,zf),front);
    quad(vec(xl,yt,zn),vec(xl,yt,zf),vec(xl,yb,zf),vec(xl,yb,zn),side);
    quad(vec(xr,yt,zf),vec(xr,yt,zn),vec(xr,yb,zn),vec(xr,yb,zf),side);
    quad(vec(xl,yt,zn),vec(xr,yt,zn),vec(xr,yt,zf),vec(xl,yt,zf),top);
    quad(vec(xl,yb,zf),vec(xr,yb,zf),vec(xr,yb,zn),vec(xl,yb,zn),side);
}

#endif

#if defined(T3_VDP2_FLOOR) && defined(T3_PSX_CAMERA) && !defined(T3_NATIVE_COMMANDS)
static int32_t g_stage_input[3]; /* the world centre the image's camera was built around */
#endif
#if defined(T3_VDP2_FLOOR) && defined(T3_PSX_CAMERA) && !defined(T3_NATIVE_COMMANDS) && !defined(T3_PARTICLE_ORDERED_MASK_PROBE) && \
    !defined(T3_PARTICLE_PREPARE)
/* A stand-in for builds without the original particles (T3_PARTICLE_PREPARE draws the real sparks; with the plain compose
 * this cross showed over every hit). Hit and guard sparks: a four-point flash at the defender, 6 images long. The
 * original spawns effect sprites at the contact point (HitSpawnEffect,
 * FUN_80076F10); the flash sits on the hitting segment's end point. */
enum { SPARK_IMAGES = 6 };
static struct { uint8_t age; uint8_t block; int32_t at[3]; } g_spark[2];
static void spark_events(const t3_combat_event_t* events,unsigned count) {
    uint8_t fresh[2]={0,0};
    for(unsigned n=0;n<count;++n) {
        const t3_combat_event_t* e=&events[n];
        if(e->kind!=T3_EVENT_HIT && e->kind!=T3_EVENT_BLOCK)continue;
        const unsigned i=e->fighter;
        /* The attacker's hitting segment end, in PS1 world units (as the camera reads it). */
        g_spark[i].age=1u;g_spark[i].block=e->kind==T3_EVENT_BLOCK;
        for(unsigned axis=0;axis<3u;++axis)g_spark[i].at[axis]=e->at[axis];
        fresh[i]=1u;
    }
    for(unsigned i=0;i<2u;++i)
        if(!fresh[i] && g_spark[i].age && ++g_spark[i].age>SPARK_IMAGES)g_spark[i].age=0u;
}
/* Drawn with the HUD, projected through the image's camera: scene faces in front
 * of the fighters cost about 2.5 images/s however small they were. */
static void __attribute__((optimize("Os"))) draw_sparks(void) {
    for(unsigned i=0;i<2u;++i) {
        if(!g_spark[i].age)continue;
        int16_t sx,sy;
        const sat_fx16_t x=(g_spark[i].at[0]-g_stage_input[0])*96;
        const sat_fx16_t z=-(g_spark[i].at[2]-g_stage_input[1])*96;
        const sat_fx16_t y=-g_spark[i].at[1]*96;
        if(sat_project_to_screen(&g_camera.view_proj,x,y,z,W,H,&sx,&sy)!=SAT_OK)continue;
        const int arm=6+g_spark[i].age*3,thick=2+g_spark[i].age/2;
        const uint16_t empty=0,color=g_spark[i].block?SAT_RGB555(14,22,31):SAT_RGB555(31,28,10);
        SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud,sx-arm,sy-thick/2,2*arm,thick,1u,1u,empty,color));
        SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud,sx-thick/2,sy-arm,thick,2*arm,1u,1u,empty,color));
    }
}
#else
static void spark_events(const t3_combat_event_t* events,unsigned count) { (void)events;(void)count; }
static void draw_sparks(void) {}
#endif

#if defined(T3_VDP2_FLOOR)
#if defined(T3_PSX_CAMERA) && !defined(T3_NATIVE_COMMANDS) && !defined(T3_FIGHTER_MESH_SHADOWS)
/* Drop shadows. The original flattens each fighter's PSSDW mesh onto the floor
 * with the stage light's shear (FighterBuildShadowPrims, opaque POLY_F3/F4, the
 * stage record's shadow colour); here an octagon of two quads sits under the
 * root at floor height instead, in the same colour.
 * World units match t3_move_probe_camera: PS1 units * 96. */
static void __attribute__((optimize("Os"))) drop_shadows(void) {
    const int32_t R = 420 * 96, S = R * 8 / 10;
    static const int8_t ring[2][4][2] = {{{-1,-1},{1,-1},{1,1},{-1,1}},{{0,-1},{1,0},{0,1},{-1,0}}};
    sat_scene3d_material_t m = {0};
    m.kind = SAT_SCENE3D_RGB;m.rgb555 = t3_stage_vdp2_shadow();
    m.color_calc_slot = SAT_INDEXED_SOLID_OPAQUE;
    for(unsigned k = 0; k < 4u; ++k) {
        const unsigned i = k >> 1, shape = k & 1u, r = shape ? R : S;
        if(!t3_move_probe_fighter_shown(i))continue;
        const int32_t x = (t3_move_probe_owned_value(i,1u) - t3_move_probe_world_center(0)) * 96;
        const int32_t z = -(t3_move_probe_owned_value(i,3u) - t3_move_probe_world_center(2)) * 96;
        sat_quad3_t q;
        for(unsigned v = 0; v < 4u; ++v)
            q.v[v] = (sat_vec3_t){x + ring[shape][v][0] * r, 0, z + ring[shape][v][1] * r};
        const sat_result_t st = sat_scene_submit_quad(&g_scene, &q, &m, 0);
        if(st != SAT_OK)SAT_PANIC_IF_ERROR(st);
    }
}
#endif
/* The inputs are read before the Slave task can start ticking; the tables
 * are built after the actors, while the Slave runs those ticks. */
static int32_t g_stage_input[3];
#if defined(T3_BALL_PROGRAM)
static t3_ball_backdrop_t g_ball_backdrop;
/* The pause menu's HOW TO page (volley.ovl FUN_800B4088, modes.md): the picture on a light frame with a black shadow, shown until a
 * button is pressed. The original's picture is 216 x 204 of 384 x 480 coordinates at (76, 128) on a frame of 240 x 236 at (64, 112); the
 * x' = x * 20 / 23 and y' = (y - 20) / 2 mapping of the HUD puts them here. The picture (shrunk to 192 x 102 by pack_ball_howto.py) is read on
 * first use and kept in VDP1 VRAM; the scene's face array is in use, so it has its own buffer in High Work RAM. */
#if defined(T3_BALL_PROGRAM)
/* Ball: High WRAM .bss is full against its 0x3d00 stack reserve; the palette is read once, so Low holds it. */
static uint16_t g_how_to_palette[256] __attribute__((section(".wram_l")));
#else
static uint16_t g_how_to_palette[256];
#endif
static uint8_t g_how_to_pending;
static void how_to_page(void) {
    static sat_vdp1_texture_t picture;
    static unsigned ready;
    static uint16_t saved[256];
    enum { PALETTE=512, WIDTH=192, HEIGHT=102, BANK=7 };
    /* The picture's palette shares colour RAM bank 7 with the stage's backdrop (the VDP2 picture palette): the bank is kept
     * while the page shows and put back when it closes. */
    volatile const uint16_t* cram=(volatile const uint16_t*)(0x25F00000u+BANK*512u);
    if(!ready) {
        /* the picture goes to VDP1 VRAM a kilobyte at a time (the program has no room for it; the scene's face array is the Slave's) */
        sat_cdfs_volume_t* volume;
        sat_cdfs_file_t file;
        uint32_t read=0,offset;
        uint8_t chunk[1024];
        SAT_PANIC_IF_ERROR(t3_disc_volume(&volume));
        SAT_PANIC_IF_ERROR(sat_cdfs_lookup(volume,"HOWTO.BIN",&file));
        SAT_PANIC_IF_ERROR(sat_cdfs_read_at(volume,&file,0,g_how_to_palette,PALETTE,&read));
        if(read!=PALETTE)SAT_PANIC_IF_ERROR(SAT_ERR_IO);
        SAT_PANIC_IF_ERROR(sat_vdp1_vram_reserve(WIDTH*HEIGHT,&offset));
        for(uint32_t at=0;at<WIDTH*HEIGHT;at+=sizeof chunk) {
            const uint32_t n=WIDTH*HEIGHT-at<sizeof chunk?WIDTH*HEIGHT-at:sizeof chunk;
            SAT_PANIC_IF_ERROR(sat_cdfs_read_at(volume,&file,PALETTE+at,chunk,n,&read));
            if(read!=n)SAT_PANIC_IF_ERROR(SAT_ERR_IO);
            SAT_PANIC_IF_ERROR(sat_vdp1_vram_write(offset+at,chunk,n));
        }
        picture=(sat_vdp1_texture_t){(uint16_t)(offset/8u),WIDTH,HEIGHT,BANK,1,SAT_VDP1_TEXTURE_INDEXED8};
        ready=1;
    }
    for(unsigned i=0;i<256u;++i)saved[i]=cram[i];
    SAT_PANIC_IF_ERROR(sat_palette_upload_indexed8(g_how_to_palette,BANK));
    for(unsigned age=0;;++age) {
        sat_pad_state_t pad={0};
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&pad));
        if(age>=3u&&(pad.pressed&(SAT_PAD_START|SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z)))break;
        SAT_PANIC_IF_ERROR(sat_begin_frame());
        {
            const int x=64*20/23-160,y=(112-20)/2-112,w=240*20/23,h=236/2,shadow_x=6*20/23,shadow_y=8/2;
            const sat_quad2_t dark={{(int16_t)(x+shadow_x),(int16_t)(x+shadow_x+w),(int16_t)(x+shadow_x+w),(int16_t)(x+shadow_x)},
                                    {(int16_t)(y+shadow_y),(int16_t)(y+shadow_y),(int16_t)(y+shadow_y+h),(int16_t)(y+shadow_y+h)}};
            const sat_quad2_t light={{(int16_t)x,(int16_t)(x+w),(int16_t)(x+w),(int16_t)x},{(int16_t)y,(int16_t)y,(int16_t)(y+h),(int16_t)(y+h)}};
            SAT_PANIC_IF_ERROR(sat_draw_quad2_polygon_effects(&dark,SAT_RGB555(0,0,0),SAT_SPRITE_FLAG_OPAQUE));
            SAT_PANIC_IF_ERROR(sat_draw_quad2_polygon_effects(&light,SAT_RGB555(30,30,30),SAT_SPRITE_FLAG_OPAQUE));
            SAT_PANIC_IF_ERROR(sat_draw_sprite_scaled_screen(&picture,76*20/23+216*20/46,(128-20)/2+204/4,216*20/23,204/2,BANK));
        }
        SAT_PANIC_IF_ERROR(sat_end_frame());
    }
    SAT_PANIC_IF_ERROR(sat_palette_upload_indexed8(saved,BANK));
}
/* The fight's pause menu in Tekken Ball (modes.md: CANCEL, COMMAND, RESET, plus HOW TO): START opens it, the fight stands still. COMMAND (the
 * move list) is not made. Returns 1 for RESET, else 0 (CANCEL, START, or back from HOW TO). */
/* The pause menu's COMMAND page: the first player's command list (scripts/extract_command_lists.py's blob, CMDLIST.BIN) in the debug font;
 * UP and DOWN scroll, any face button or START returns. The 9 KB are read when the page opens. */
static uint8_t g_picks[2];   /* defined with its values below */
static uint8_t g_command_list[9472] __attribute__((aligned(4)));
static void command_page(void) {
    enum { ENTRIES=8, X=8, Y=36 };
    const uint8_t* blob;
    uint32_t blob_size;
    sat_cdfs_volume_t* volume;
    sat_cdfs_file_t file;
    uint32_t read=0;
    const char* problem="";
    blob=NULL;blob_size=0;
    if(t3_disc_volume(&volume)!=SAT_OK)problem="NO DISC";
    else if(sat_cdfs_lookup(volume,"CMDLIST.BIN",&file)!=SAT_OK)problem="NO CMDLIST.BIN";
    else if(file.size>sizeof g_command_list)problem="TOO BIG";
    else if(sat_cdfs_read_at(volume,&file,0,g_command_list,file.size,&read)!=SAT_OK||read!=file.size)problem="READ FAILED";
    else{blob=g_command_list;blob_size=file.size;}
    const unsigned count=t3_practice_command_count(blob,blob_size,g_picks[0]);
    unsigned top=0;
    for(unsigned age=0;;++age) {
        sat_pad_state_t pad={0};
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&pad));
        if(age>=3u) {
            if((pad.pressed&SAT_PAD_DOWN)&&top+ENTRIES<count)++top;
            if((pad.pressed&SAT_PAD_UP)&&top)--top;
            if(pad.pressed&(SAT_PAD_START|SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z))return;
        }
        SAT_PANIC_IF_ERROR(sat_begin_frame());
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"COMMAND",W/2,20));
        if(*problem)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,problem,W/2,100));
        else if(!count)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"NO LIST",W/2,100));
        for(unsigned i=0;i<ENTRIES&&top+i<count;++i) {
            const char *name,*command;
            char text[48];
            unsigned n=0;
            if(!t3_practice_command_line(blob,blob_size,g_picks[0],top+i,&name,&command))break;
            while(*name&&n<39u)text[n++]=*name++;
            text[n]=0;
            SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,text,X,Y+(int)i*20));
            /* the input: bytes 0x80-0x90 are direction arrows (db d df b f ub u uf, capitals when held, 16 neutral), 0x91-0xA0 button
             * masks (1 LP, 2 RP, 3 LK, 4 RK, as "1+3"); the original draws them as icons, the debug font spells them */
            static const char* const arrows[8]={"db","d","df","b","f","ub","u","uf"};
            n=0;
            for(const unsigned char* c=(const unsigned char*)command;*c&&n<37u;++c) {
                char piece[8]="";
                unsigned len=0;
                if(*c>=0x80u&&*c<=0x90u) {
                    const unsigned index=*c-0x80u;
                    if(index==16u)piece[len++]='N';
                    else for(const char* a=arrows[index&7u];*a;++a)piece[len++]=(char)((index&8u)&&*a>='a'&&*a<='z'?*a-32:*a);
                    piece[len++]=',';
                } else if(*c>=0x91u&&*c<=0xA0u) {
                    const unsigned mask=*c-0x91u;
                    for(unsigned b=0;b<4u;++b)if(mask&(1u<<b)){if(len)piece[len++]='+';piece[len++]=(char)('1'+b);}
                    if(!len)piece[len++]='?';
                    piece[len++]=',';
                } else piece[len++]=(char)(*c>=32u&&*c<127u?*c:'?');
                for(unsigned k=0;k<len&&n<37u;++k)text[n++]=piece[k];
            }
            text[n]=0;
            SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,text,X+16,Y+10+(int)i*20));
        }
        SAT_PANIC_IF_ERROR(sat_end_frame());
    }
}
static uint8_t g_ball_reset;
static unsigned pause_menu(void) {
    static const char* const items[4]={"CANCEL","COMMAND","RESET","HOW TO"};
    unsigned cursor=0;
    for(unsigned age=0;;++age) {
        sat_pad_state_t pad={0};
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&pad));
        if(age>=3u) {
            if(pad.pressed&SAT_PAD_UP)cursor=cursor?cursor-1u:3u;
            if(pad.pressed&SAT_PAD_DOWN)cursor=cursor>=3u?0u:cursor+1u;
            if(pad.pressed&SAT_PAD_START)return 0;
            if(pad.pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z)) {
                if(cursor==0u)return 0;
                if(cursor==2u)return 1;
                if(cursor==1u)command_page();else how_to_page();
                age=0;
                continue;
            }
        }
        SAT_PANIC_IF_ERROR(sat_begin_frame());
        for(unsigned i=0;i<4u;++i) {
            char text[16]="  ";
            const char* name=items[i];
            unsigned n=0;
            text[0]=i==cursor?'>':' ';n=1;
            while(*name&&n<14u)text[n++]=*name++;
            text[n]=0;
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,text,W/2,92+(int)i*20));
        }
        SAT_PANIC_IF_ERROR(sat_end_frame());
    }
}
/* Tekken Ball's part of an image: the court's backdrop placed from the camera, then the ball, its shadow and the court's lines
 * as scene faces (ball_render.c). */
static void ball_image(void) {
    const t3_ball_view_t* view=t3_move_probe_ball();
    t3_psx_camera_view_t camera;
    t3_psx_camera_matrix_t matrix;
    t3_ball_backdrop_out_t placed;
    t3_ball_mesh_t mesh;
    const t3_psx_trig_t* trig=t3_move_probe_trig();
    if(!view||!trig||!t3_move_probe_camera_view(&camera)||!t3_move_probe_camera_matrix(&matrix))return;
    if(t3_ball_backdrop_step(&g_ball_backdrop,&camera,&matrix,trig,view->round_state,0,&placed))
        t3_stage_vdp2_set_strip(placed.scroll,placed.first_shift,placed.top);
    if(t3_move_probe_ball_mesh(&mesh))
        SAT_PANIC_IF_ERROR(t3_ball_render(&g_scene,view,&mesh,trig->data,(const int32_t[3]){camera.x,camera.y,camera.z},g_stage_input[0],g_stage_input[1],t3_stage_vdp2_shadow()));
}
#endif
static void floor_tiles(void) {
#if defined(T3_PSX_CAMERA)
    g_stage_input[2]=t3_move_probe_backdrop_turn();
#else
    g_stage_input[2]=0;
#endif
    g_stage_input[0]=t3_move_probe_world_center(0);
    g_stage_input[1]=t3_move_probe_world_center(2);
#if defined(T3_PSX_CAMERA) && !defined(T3_NATIVE_COMMANDS) && !defined(T3_FIGHTER_MESH_SHADOWS)
    drop_shadows();
#endif
#if defined(T3_BALL_PROGRAM)
    ball_image();
#endif
}
/* Set when the Slave's task may build this image's tables after its ticks.
 * Then whichever CPU gets there first claims them: the Master once it has
 * flushed the scene and drawn the HUD, the Slave once its ticks are done. */
static uint8_t g_stage_on_worker,g_stage_by_master;
static volatile uint8_t g_stage_claim;
/* The image's deferred-tick count: read by the W4.2 policies and by the W4.1
 * probe. One store per image when no probe is built in. */
static uint8_t g_stage_deferred;
#if defined(T3_STAGE_OWNER_PROBE)
/* W4.1 of docs/POST_VRAM_FRAME_RATE_PLAN.md: per deferred-tick bucket, who
 * built the stage tables and how long it took (FRT /128). Row 0 is the
 * Master, row 1 the Slave; read from a Mednafen save state. */
volatile uint32_t g_stage_owner_claims[2][7],g_stage_owner_ftr[2][7];
volatile uint32_t g_stage_owner_worst[2];
#define STAGE_OWNER_BUCKET() (g_stage_deferred>6u?6u:g_stage_deferred)
#endif
static sat_result_t stage_build(void) {
    return t3_stage_vdp2_prepare(&g_camera,g_stage_input[0],g_stage_input[1],g_stage_input[2]);
}
static void stage_claim_reset(void) {
    *(volatile uint8_t*)sat_parallel_uncached_address((const void*)&g_stage_claim)=0;
}
/* TAS.B is one locked read-modify-write on the bus: true for the first CPU. */
static int stage_claim(void) {
    volatile uint8_t* flag=sat_parallel_uncached_address((const void*)&g_stage_claim);
    int first;
    __asm__ volatile("tas.b @%1\n\tmovt %0":"=r"(first):"r"(flag):"t","memory");
    return first;
}
static void stage_prepare(void) {
    if(!g_stage_on_worker)SAT_PANIC_IF_ERROR(stage_build());
}
static sat_result_t stage_worker(void) {
#if T3_STAGE_SLAVE_SKIP_DEFERRED > 0
    /* W4.2 prototype: on images that deferred few ticks, leave the stage to
     * the Master's window and keep this short chain free of the (~4.6 ms)
     * build. 0 disables the policy. */
    if(g_stage_deferred<=T3_STAGE_SLAVE_SKIP_DEFERRED)return SAT_OK;
#endif
    if(!stage_claim())return SAT_OK;
#if defined(T3_STAGE_OWNER_PROBE)
    const uint16_t owner_started=sat_time_frc();
#endif
    SLAVE_FRT_START(started);
    const sat_result_t st=stage_build();
    SLAVE_FRT_ADD(2,started);
    SLAVE_FRT_COUNT(3);
#if defined(T3_STAGE_OWNER_PROBE)
    {
        const uint8_t bucket=STAGE_OWNER_BUCKET();
        const uint32_t spent=(uint16_t)(sat_time_frc()-owner_started);
        ++g_stage_owner_claims[1][bucket];
        g_stage_owner_ftr[1][bucket]+=spent;
        if(spent>g_stage_owner_worst[1])g_stage_owner_worst[1]=spent;
    }
#endif
    return st;
}
static void stage_before_join(void) {
#if defined(T3_STAGE_FORCE_SLAVE_PROBE)
    g_stage_by_master=0;
#else
#if T3_STAGE_MASTER_MIN_DEFERRED > 1
    /* W4.2 prototype: leave the stage to the Slave's chain unless this image
     * deferred at least T3_STAGE_MASTER_MIN_DEFERRED ticks to it. */
    if(g_stage_deferred<T3_STAGE_MASTER_MIN_DEFERRED)g_stage_by_master=0;
    else
#endif
    g_stage_by_master=stage_claim();
    if(g_stage_by_master){
#if defined(T3_STAGE_OWNER_PROBE)
        const uint16_t stage_started=sat_time_frc();
#endif
        SAT_PANIC_IF_ERROR(stage_build());
        SLAVE_FRT_COUNT(4);
#if defined(T3_STAGE_OWNER_PROBE)
        const uint32_t spent=(uint16_t)(sat_time_frc()-stage_started);
        const uint8_t bucket=STAGE_OWNER_BUCKET();
        ++g_stage_owner_claims[0][bucket];
        g_stage_owner_ftr[0][bucket]+=spent;
        if(spent>g_stage_owner_worst[0])g_stage_owner_worst[0]=spent;
#endif
    }
#endif
}
static sat_result_t stage_sync(void) {return g_stage_by_master?SAT_OK:t3_stage_vdp2_sync();}
#else
static void stage_prepare(void) {}
static uint8_t g_stage_on_worker;
static void stage_claim_reset(void) {}
static void stage_before_join(void) {}
static sat_result_t stage_worker(void) {return SAT_OK;}
static sat_result_t stage_sync(void) {return SAT_OK;}
static void floor_tiles(void) {
    int x, z;
#if defined(T3_NATIVE_COMMANDS)
    g_stage_face=g_stage_cursor=0;g_stage_ready=NULL;g_stage_ready_count=0;
    const sat_result_t cached=sat_view_cache_view_camera(&g_stage_cache,0,&g_camera,Q(25),W,H,
        &g_stage_ready,&g_stage_ready_count);
    g_stage_baking=cached==SAT_ERR_NOT_FOUND;
    if(g_stage_baking)SAT_PANIC_IF_ERROR(sat_view_cache_begin_camera(&g_stage_cache,0,&g_camera,Q(25),W,H));
    else SAT_PANIC_IF_ERROR(cached);
#endif
    for (z = -2; z < 2; ++z) for (x = -6; x < 6; ++x) {
        sat_fx16_t l = FX(x), r = FX(x+1);
        sat_fx16_t n = FX(z), f = FX(z+1);
        uint16_t color = (x + z) & 1 ? SAT_RGB555(7, 10, 15)
                                      : SAT_RGB555(9, 12, 18);
        quad(vec(l,0,n),vec(r,0,n),vec(r,0,f),vec(l,0,f),color);
    }
    /* Stage perimeter at walk height, drawn only as thin rails. */
    box3(0, Q(4), -FX(2), FX(6), Q(4), Q(5),
         SAT_RGB555(10,16,20), SAT_RGB555(8,12,15), SAT_RGB555(14,21,23));
    box3(0, Q(4), FX(2), FX(6), Q(4), Q(5),
         SAT_RGB555(10,16,20), SAT_RGB555(8,12,15), SAT_RGB555(14,21,23));
#if defined(T3_NATIVE_COMMANDS)
    if(g_stage_baking)SAT_PANIC_IF_ERROR(sat_view_cache_finish(&g_stage_cache));
    g_stage_baking=0;
#endif
}

#endif

/* Arcade rule: with no pad in port 2 the original CPU opponent plays P2
 * (difficulty 1, level 4: the defaults the original's options start from).
 * Recorded and reference replays always drive both fighters themselves. */
static uint8_t g_arcade_stage;

/* Arcade sequencing: each match the player wins against the CPU raises the
 * CPU level (4..7); a loss or a draw repeats the stage. The player picks each
 * opponent. */
static void arcade_advance(int winner) {
    if(winner==0 && g_arcade_stage<3u)++g_arcade_stage;
}

/* A one-player arcade ladder (arcade_ladder.c): g_arcade_stage is the fight index, and the seed, the
 * flags and a carried score travel in the boot argument; the menu picks each opponent from them. */
static uint8_t g_ladder,g_seed[4],g_carry[3];
#if defined(T3_OGRE_SCENE)
#include "saturn/vdp2_color_offset.h"
/* PHASE_OGRE: the player's character while the scene shows the stage-9 boss in its place, 0xFF otherwise. */
static uint8_t g_scene_player=0xFFu,g_scene_costume;
#define SCENE_ON() (g_scene_player!=0xFFu)
#define SCENE_PHASE PHASE_OGRE
#else
#define SCENE_ON() 0
#define SCENE_PHASE PHASE_SELECT
#endif
static uint8_t g_menu_flags;   /* boot argument flag bits only the menu reads (VS MODE) */
#if defined(T3_BALL_PROGRAM)
/* BALL.BIN: Tekken Ball (docs/TEKKEN_BALL_PLAN.md). The ball type rides in the boot argument's stage byte. */
#define T3_READ_PRACTICE(flags) ((void)(flags))
static uint8_t g_ball_type;
#else
#define T3_READ_PRACTICE(flags) do{g_practice=((flags)>>1)&1u;t3_practice_menu_reset(&g_pmenu);t3_move_probe_set_practice(g_practice);}while(0)
#endif
/* Fields left of CONTINUE? and of GAME OVER (zero while neither shows), and since the match ended. */
static unsigned g_continue_left,g_game_over_left,g_ladder_wait,g_challenger_left;
static uint32_t g_ladder_field;

/* The title's demonstration: both fighters are CPU, and any button or the end of the match goes back. */
static uint8_t g_demo;
static unsigned g_demo_ticks;
#if defined(T3_BENCH)
/* The bench disc (CMake T3_BENCH): the attract fight from tick BENCH_FROM to BENCH_TO is the same
 * fight on every variant, so the fields it takes and the images drawn in them compare variants.
 * State 0 waits, 1 measures, 2 shows the page and the clock stops. */
enum { BENCH_FROM=600u, BENCH_TO=4200u, BENCH_ZOOM_AFTER=1000u, BENCH_PAGE_FIELDS=480u };
static uint8_t g_bench_state,g_bench_zoomed;
static uint32_t g_bench_field,g_bench_tick,g_bench_drop,g_bench_images;
static uint32_t g_bench_fields,g_bench_ticks,g_bench_drops,g_bench_hz;
#endif
/* Practice: P2 is a dummy (or a second human), the match starts again by itself, START leaves. */
#if defined(T3_BALL_PROGRAM)
static const uint8_t g_practice=0;   /* BALL.BIN has no Practice: its code and data (about 42 KB) make room for the court, the ball and the HUD */
#else
static uint8_t g_practice;
#endif
static t3_practice_menu_t g_pmenu;
/* The fight's own pause menu (modes.md, "Pause"); its COMMAND list reuses practice's list state. */
#if !defined(T3_BALL_PROGRAM)   /* the Ball program is short of Work RAM High for the stack */
static t3_pause_menu_t g_pause;
static t3_practice_menu_t g_pause_list;
#endif
/* COMMAND LIST's text (scripts/extract_command_lists.py's C source, when the build has it). */
extern const uint8_t t3_practice_command_blob[] __attribute__((weak));
extern const uint32_t t3_practice_command_blob_size __attribute__((weak));
static const uint8_t* command_blob(uint32_t* size) {
    *size=&t3_practice_command_blob_size?t3_practice_command_blob_size:0u;
    return t3_practice_command_blob;   /* a weak symbol: NULL when the build has none */
}
#if defined(T3_PRACTICE_SELFTEST)
static uint32_t g_selftest_frame;
#endif
/* Run modes (modes.md): 0 arcade or VS, 1 survival, 2 time attack. The wins and the seconds fought
 * so far travel in the boot argument; the player picks every opponent. */
/* Survival and time attack runs (run_rules.c): wins and seconds fought travel in the boot argument. */
static uint8_t g_run_mode,g_wins;
static uint16_t g_run_seconds;
static uint32_t g_run_mark;



static t3_key_config_t g_key_layout;   /* KEY CONFIGURATION: from the boot argument (the default layout without one) */
static t3_key_step_t g_key_step[2];
static uint8_t g_key_arg[T3_KEY_BYTES];   /* the layout as the argument carried it, handed on to the next program */

/* The player's physical pad word as the original logs it (practice's key ring). */
__attribute__((noinline,optimize("Os")))
static uint16_t practice_bits(uint16_t mask) {
    uint16_t word=0;
    if(mask&SAT_PAD_UP)word|=0x1000u;
    if(mask&SAT_PAD_RIGHT)word|=0x2000u;
    if(mask&SAT_PAD_DOWN)word|=0x4000u;
    if(mask&SAT_PAD_LEFT)word|=0x8000u;
    const uint16_t attacks=t3_key_config_attacks(g_key_layout.action[0],mask);   /* player 1's layout */
    if(attacks&T3_IN_LP)word|=0x80u;
    if(attacks&T3_IN_RP)word|=0x10u;
    if(attacks&T3_IN_LK)word|=0x40u;
    if(attacks&T3_IN_RK)word|=0x20u;
    if(mask&SAT_PAD_Z)word|=0x100u;   /* the original's Select */
    return word;
}
static uint16_t practice_pad_word(const sat_pad_state_t* pad) {return practice_bits(pad->held);}
static uint16_t practice_pad_pressed(const sat_pad_state_t* pad) {return practice_bits(pad->pressed);}
/* The menu's settings as the CPU that runs the ticks needs them. */
static t3_practice_settings_t practice_settings(const sat_pad_state_t* pad1) {
    return (t3_practice_settings_t){.on=g_practice,.sub=g_pmenu.sub,.dummy=g_pmenu.dummy,.counter=g_pmenu.counter_attacks,
        .human2=(uint8_t)(pad1 && pad1->connected),.cpu_difficulty=g_pmenu.cpu_difficulty,.cpu_level=g_pmenu.cpu_level,
        .freeze=(uint8_t)(g_pmenu.freeze_signal && !g_pmenu.open),
        .combo_player=g_pmenu.combo_player,.combo_type=g_pmenu.combo_type,.paused=g_pmenu.open,.recorder=g_pmenu.recorder,
        .replay=g_pmenu.replay_setting};
}

/* GAME OPTION applies to the fights of the modes that take it: not practice, Tekken Ball or the demonstration. */
static int options_apply(void) {return !g_demo && !g_practice && !(g_menu_flags&ARG_BALL);}
#if defined(T3_BALL_PROGRAM)
static void apply_rules(void) {}   /* Tekken Ball's rules are its own; the option code stays out of its Work RAM High */
#else
static int timer_infinite(void) {return options_apply() && t3_game_options_infinite(&g_options);}
static void apply_rules(void) {
    if(!options_apply()) {t3_move_probe_set_rules(2u,0u,0,0);return;}
    t3_move_probe_set_rules(g_run_mode==T3_RUN_SURVIVAL?1u:t3_game_options_rounds(&g_options),t3_game_options_round_frames(&g_options),
                            timer_infinite(),g_options.guard_damage);
}
#endif
static void choose_cpu(const sat_pad_state_t* pad1) {
#if !defined(T3_DEMO_CPU_MASK)
#define T3_DEMO_CPU_MASK 3u
#endif
    apply_rules();
    if(g_demo) {t3_move_probe_set_cpu(T3_DEMO_CPU_MASK,1u,5u);return;}
    t3_move_probe_set_practice(g_practice);
    if(g_practice) {
        const t3_practice_settings_t settings=practice_settings(pad1);
        t3_move_probe_practice_apply(&settings);
        return;
    }
    /* Team Battle: CPU already configured in enter_fight_phase from TEAM.BIN */
    if((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM) return;

#if defined(T3_REPLAY_INPUT_TAPE) || defined(T3_REFERENCE_REPLAY)
    (void)pad1;t3_move_probe_set_cpu(0u,1u,4u);
#else
    /* Ladders use the CPU outside challenger matches. Survival, Time Attack and solo Ball are CPU modes. */
    const int human2=pad1->connected && g_run_mode==T3_RUN_ARCADE && (!(g_menu_flags&ARG_BALL) || (g_menu_flags&ARG_VERSUS)) &&
        (!g_ladder || (g_ladder&LADDER_CHALLENGE));
    if(human2)g_arcade_stage=0u;
    {
        uint8_t level=g_ladder?t3_arcade_level(g_arcade_stage):(uint8_t)(4u+g_arcade_stage);
        if(g_run_mode==T3_RUN_SURVIVAL)level=t3_survival_level(g_wins);
        else if(g_run_mode==T3_RUN_TIME_ATTACK)level=t3_time_attack_level(g_wins);
        t3_move_probe_set_cpu(human2?0u:2u,options_apply()?g_options.difficulty:1u,level);
    }
#endif
}

#if !defined(T3_REFERENCE_REPLAY)
static uint16_t original_start_buttons(const sat_pad_state_t* pad) {
    uint16_t out=0;
    if(pad->held&SAT_PAD_X)out|=0x80u;
    if(pad->held&SAT_PAD_Y)out|=0x10u;
    if(pad->held&SAT_PAD_A)out|=0x40u;
    if(pad->held&SAT_PAD_B)out|=0x20u;
    if(pad->held&SAT_PAD_L)out|=0x04u;
    return out;
}
#endif

#if defined(T3_TITLE_SCREEN) && !defined(T3_FIGHTER_PACKS)
/* Title composition follows Tekken3Remake docs/research/code/modes.md;
 * Copyright (c) 2026 n0madic, PolyForm Noncommercial; see NOTICE.md.
 * Port 2 determines whether the playable mode is arcade or VS. */
static void title_screen(void) {
    unsigned selected=0,options=0;
#if defined(T3_ORIGINAL_TITLE)
    unsigned attract=1;
#endif
#if defined(T3_ORIGINAL_TITLE)
    sat_vdp1_texture_t title_texture,namco_texture;
    sat_cdfs_volume_t* volume;
    sat_cdfs_file_t file;
    uint32_t read=0;
    _Static_assert(sizeof(g_faces)>=512u+136u*200u+72u*16u,"title scratch too small");
    SAT_PANIC_IF_ERROR(t3_disc_volume(&volume));
    SAT_PANIC_IF_ERROR(sat_cdfs_lookup(volume,"TITLE.BIN",&file));
    SAT_PANIC_IF_ERROR(sat_cdfs_read_at(volume,&file,0,g_faces,512u+136u*200u+72u*16u,&read));
    if(read!=512u+136u*200u+72u*16u)SAT_PANIC_IF_ERROR(SAT_ERR_IO);
    SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8(&title_texture,(const uint8_t*)g_faces+512u,
        136,200,(const uint16_t*)g_faces,7));
    SAT_PANIC_IF_ERROR(sat_tex_upload_indexed8_pixels(&namco_texture,
        (const uint8_t*)g_faces+512u+136u*200u,72,16,7));
#endif
    for(unsigned blink=0;;++blink) {
        sat_pad_state_t pad0={0},pad1={0};
        unsigned was_options=options;
#if defined(T3_ORIGINAL_TITLE)
        unsigned was_attract=attract;
#endif
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
#if defined(T3_ORIGINAL_TITLE)
        SAT_PANIC_IF_ERROR(sat_set_clear_color(SAT_RGB555(0,0,0)));
        SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(SAT_RGB555(0,0,0)));
#else
        SAT_PANIC_IF_ERROR(sat_set_clear_color(FRAME_BACKGROUND));
        SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(FRAME_BACKGROUND));
#endif
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&pad0));
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(1,0,&pad1));
#if defined(T3_ORIGINAL_TITLE)
        if(attract) {
            if(pad0.pressed&(SAT_PAD_START|SAT_PAD_A|SAT_PAD_X))attract=0;
        } else
#endif
        if(options) {
            if(pad0.pressed&(SAT_PAD_LEFT|SAT_PAD_RIGHT|SAT_PAD_A|SAT_PAD_X))g_show_profiler^=1u;
            if(pad0.pressed&(SAT_PAD_B|SAT_PAD_START))options=0;
        } else if(pad0.pressed&(SAT_PAD_UP|SAT_PAD_DOWN))selected^=1u;
        SAT_PANIC_IF_ERROR(sat_begin_frame());
#if defined(T3_ORIGINAL_TITLE)
        if(attract) {
            SAT_PANIC_IF_ERROR(sat_draw_sprite_scaled_screen(&title_texture,160,112,320,224,7));
            if(blink&48u)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
                pad1.connected?"PUSH P1 AND/OR P2 BUTTON":"PUSH P1 START BUTTON",W/2,169));
            SAT_PANIC_IF_ERROR(sat_draw_sprite_scaled_screen(&namco_texture,160,184,63,8,7));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"(C)1994 1995 1996 1998 NAMCO LTD.",W/2,192));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"ALL RIGHTS RESERVED",W/2,203));
            SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,T3_VERSION,264,4));
        } else {
        {
            SAT_PANIC_IF_ERROR(sat_draw_sprite_scaled_screen(&title_texture,160,112,320,224,7));
        }
        if(options) {
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"OPTION MODE",W/2,150));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
                g_show_profiler?"< DEBUG: ON >":"< DEBUG: OFF >",W/2,174));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"B OR START: BACK",W/2,204));
        } else {
            SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud,35,selected?186:162,250,2,1,1,
                SAT_RGB555(25,25,25),SAT_RGB555(25,25,25)));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
                pad1.connected?"VS MODE":"ARCADE MODE",W/2,170));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
                "OPTION MODE",W/2,194));
        }
        }
#else
        {
            const char* logo="TEKKEN 3";
            for(unsigned i=0;logo[i];++i)if(logo[i]!=' ')
                SAT_PANIC_IF_ERROR(sat_draw_sprite_scaled_screen(
                    &g_font.glyphs[(unsigned)logo[i]-32u],64+(int)i*24,28,24,32,
                    g_hud.palette));
        }
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,T3_VERSION "  -  PAUL VS LAW",W/2,70));
        SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud,44,88,232,2,1,1,
            SAT_RGB555(22,4,3),SAT_RGB555(22,4,3)));
        if(options) {
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"OPTIONS",W/2,105));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
                g_show_profiler?"< DEBUG: ON >":"< DEBUG: OFF >",W/2,134));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"LEFT/RIGHT: CHANGE",W/2,164));
            SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"B OR START: BACK",W/2,181));
        } else {
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
            pad1.connected?"2 PLAYER VS":"1 PLAYER ARCADE",W/2,103));
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
            selected?"  START GAME":"\x3e START GAME",W/2,130));
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
            selected?"\x3e OPTIONS":"  OPTIONS",W/2,150));
        if(blink&32u)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"UP/DOWN  -  START: SELECT",W/2,185));
        }
#endif
        SAT_PANIC_IF_ERROR(sat_end_frame());
        if(!was_options &&
#if defined(T3_ORIGINAL_TITLE)
           !was_attract &&
#endif
           (pad0.pressed&(SAT_PAD_START|SAT_PAD_A|SAT_PAD_X))) {
            if(selected) { options=1; continue; }
#if !defined(T3_FIGHTER_PACKS)
            choose_cpu(&pad1);
#if !defined(T3_REFERENCE_REPLAY)
            t3_move_probe_set_start_buttons(original_start_buttons(&pad0),original_start_buttons(&pad1));
#endif
            t3_move_probe_reset(g_game.round);
#endif
            return;
        }
    }
}
#endif

/* Highest VDP1 commands and flushed scene faces in any frame since boot: sizes the program's VDP1 tables from a measured fight. */
uint32_t g_t3_vdp1_peak[2];

#if defined(T3_FIGHTER_PACKS)
/* Title and select run before anything is loaded. The fight restarts this same
 * program with the picks, so each pairing starts on a clean machine whatever
 * the previous one left in VRAM, CRAM and Sound RAM. */

static uint8_t g_picks[2]={0,1};
static uint8_t g_costumes[2];   /* an arcade ladder's costumes, carried in the picks' top bits (boot_arg.h) */
static t3_team_handoff_t g_team_handoff;
#if defined(T3_PRACTICE_FONT)
typedef struct {const uint8_t* blob;uint32_t size;unsigned character[2];} command_view_t;
static int command_view_line(void* context,unsigned column,unsigned index,const char** name,const char** command) {
    const command_view_t* cv=context;
    return t3_practice_command_line(cv->blob,cv->size,cv->character[column],index,name,command);
}
#endif

/* The menu owns the opponent history. Forward it with the next Survival fight. */
static t3_survival_t g_survival;
_Static_assert(BOOT_ARG_BYTES+sizeof(t3_survival_t)<=SAT_EXEC_ARG_MAX,"Survival state fits the sat_exec argument");
static void restart_program(uint8_t phase) {
    sat_cdfs_volume_t* volume;
    uint8_t arg[BOOT_ARG_BYTES]={phase,(uint8_t)(g_picks[0]|g_costumes[0]<<ARG_COSTUME_SHIFT),
        (uint8_t)(g_picks[1]|g_costumes[1]<<ARG_COSTUME_SHIFT),g_arcade_stage,(uint8_t)(g_show_profiler|(g_practice<<1)|(g_run_mode<<2)|(g_music_off<<4)|g_menu_flags),
        g_wins,(uint8_t)(g_run_seconds>>8),(uint8_t)g_run_seconds,g_seed[0],g_seed[1],g_seed[2],g_seed[3],
        g_ladder,g_carry[0],g_carry[1],g_carry[2],0,0};
#if !defined(T3_BALL_PROGRAM)
    t3_game_options_pack(&g_options,arg+ARG_OPTIONS);
#endif
    __builtin_memcpy(arg+ARG_KEYS,g_key_arg,T3_KEY_BYTES);
#if defined(T3_ADX_MUSIC)
    if(g_adx_on)t3_adx_music_stop();   /* the next program reads the drive through its own scheduler-free path */
#endif
    SAT_PANIC_IF_ERROR(t3_disc_volume(&volume));
    /* The title and select are their own 704x448 program (menu_main.c). */
    /* PHASE_MENU is the title without the opening movie. */
#if defined(T3_BALL_PROGRAM)
    const char* program=phase==PHASE_FIGHT?"BALL.BIN":"MENU.BIN";   /* a Ball match again runs this program */
#else
    const char* program=phase==PHASE_FIGHT || phase==PHASE_OGRE?"0.BIN":"MENU.BIN";
#endif
#if defined(T3_INTRO)
    /* A cold boot shows the opening movie first; a disc without it goes straight to the title. */
    sat_cdfs_file_t intro;
    /* So does the end of an arcade run, for the winner's ending movie when the disc has one. */
    if((phase==PHASE_TITLE || phase==PHASE_ENDING) && sat_cdfs_lookup(volume,"INTRO.BIN",&intro)==SAT_OK)
        program="INTRO.BIN";
#endif
    uint8_t packet[SAT_EXEC_ARG_MAX];
    unsigned bytes=BOOT_ARG_BYTES;
    __builtin_memcpy(packet,arg,BOOT_ARG_BYTES);
    if((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM) {
        __builtin_memcpy(packet+bytes,&g_team_handoff,sizeof g_team_handoff);
        bytes+=sizeof g_team_handoff;
    } else if(phase==PHASE_SELECT && g_run_mode==T3_RUN_SURVIVAL) {
        __builtin_memcpy(packet+bytes,&g_survival,sizeof g_survival);
        bytes+=sizeof g_survival;
    }
    SAT_PANIC_IF_ERROR(sat_exec(volume,program,packet,bytes));
}

/* A team bout ends after one round. Relaunching the fight program loads the
 * next pair's complete fighter packs and leaves all selection state in the
 * sat_exec argument. */
static void team_next_bout(void) {
    const unsigned outcome=g_game.winner<0?3u:(unsigned)g_game.winner+1u;
#if defined(T3_TEAM_RECOVERY)
    static const uint8_t shares[8]={T3_TEAM_RECOVERY_VALUES};
#else
    static const uint8_t shares[8]={0};
#endif
    const int32_t health=outcome==3?0:t3_move_probe_team_health(outcome-1u);
    const int next=t3_team_battle_advance(&g_team_handoff,outcome,health,170*65536,shares);
    if(!next)SAT_PANIC_IF_ERROR(SAT_ERR_INVALID_ARG);
    if(next==2)restart_program(PHASE_RESULT);
    for(unsigned i=0;i<2;++i)
        g_picks[i]=g_team_handoff.key[i][g_team_handoff.index[i]]>>2;
#if defined(T3_VS_SCREEN)
    restart_program(PHASE_TEAM_VS);
#else
    restart_program(PHASE_FIGHT);
#endif
}

/* The ladder around a finished match (modes.md#match-flow): a win goes on to the next fight once
 * the result has shown (or on START), a loss counts CONTINUE? down (a face button takes a digit
 * off, START fights the same opponent again), and the end of the count is GAME OVER, then the
 * title. Ladder fight 10's first round won against Ogre reloads him as True Ogre with the score. */
enum { LADDER_RESULT_FIELDS=300, CHALLENGER_FIELDS=66 };
static void ladder_step(const sat_pad_state_t* pad0,const sat_pad_state_t* pad1) {
    const uint32_t now=sat_field_count();
    const unsigned fields=g_ladder_field?now-g_ladder_field:1u;
    g_ladder_field=now;
    if(g_challenger_left) {
        /* A NEW CHALLENGER ENTERS!! for 66 fields, then both players pick (sub-states 13-14). */
        g_challenger_left=g_challenger_left>fields?g_challenger_left-fields:0u;
        if(!g_challenger_left) {
            g_ladder|=LADDER_CHALLENGE;
            restart_program(PHASE_SELECT);
        }
        return;
    }
    if(g_ladder&LADDER_CHALLENGE) {
        /* The challenger's match: the winner carries the run on at the same ladder fight. */
        if(!g_game.match_done)return;
        g_ladder_wait+=fields;
        if(g_ladder_wait<LADDER_RESULT_FIELDS && !(pad0->pressed&SAT_PAD_START))return;
        if(g_game.winner<0)restart_program(PHASE_SELECT);          /* a draw: the challenge again */
        if(g_game.winner==1) {g_picks[0]=g_picks[1];g_costumes[0]=g_costumes[1];g_ladder|=LADDER_SWAP;}
        else g_ladder&=(uint8_t)~LADDER_SWAP;
        g_ladder&=(uint8_t)~LADDER_CHALLENGE;
        restart_program(PHASE_SELECT);
    }
    if(!g_game_over_left && !g_continue_left && pad1->connected && (pad1->pressed&SAT_PAD_START)) {
        g_challenger_left=CHALLENGER_FIELDS;
        return;
    }
    if(g_game_over_left) {
        g_game_over_left=g_game_over_left>fields?g_game_over_left-fields:0u;
        if(!g_game_over_left) {g_ladder|=LADDER_LOST;restart_program(PHASE_MENU);}
        return;
    }
    if(g_continue_left) {
        if(pad0->pressed&SAT_PAD_START) {
            ARCADE_SFX(0x4CC0);
            g_carry[0]=g_carry[1]=g_carry[2]=0;
            g_ladder&=(uint8_t)~LADDER_CARRY;
            g_ladder|=LADDER_RETRY;
#if defined(T3_ARCADE_CART)
            /* modes.md: with character change off the same fight restarts.
             * Keep the loaded fighters and stage and use the normal match reset. */
            if(!g_options.character_change) {
                g_continue_left=g_ladder_wait=0;
                t3_move_probe_set_carry(0,0,0);
                return;
            }
#endif
            restart_program(PHASE_SELECT);
        }
        unsigned cut=fields;
        if(pad0->pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z))cut+=T3_CONTINUE_DIGIT;
        g_continue_left=g_continue_left>cut?g_continue_left-cut:0u;
        if(!g_continue_left) {g_game_over_left=T3_GAME_OVER_FIELDS;ARCADE_SFX(0x86C6);}
        return;
    }
#if defined(T3_LADDER_SELFTEST)
    /* Test builds: four seconds into the fight the ladder goes on as if the player had won,
     * through True Ogre's carried score at fight 10. */
    static unsigned selftest;
    if(!g_game.match_done && (selftest+=fields)>=240u) {
        if(g_arcade_stage==T3_LADDER_FIGHTS-1u && !(g_ladder&LADDER_CARRY)) {
            g_ladder|=LADDER_CARRY;g_carry[0]=1;g_carry[1]=0;g_carry[2]=1;
            restart_program(SCENE_PHASE);
        }
        g_carry[0]=g_carry[1]=g_carry[2]=0;
        if(++g_arcade_stage>=T3_LADDER_FIGHTS)restart_program(PHASE_ENDING);
        g_ladder&=(uint8_t)~LADDER_CARRY;
        restart_program(PHASE_SELECT);
    }
#endif
    if(!g_game.match_done) {
        if(g_arcade_stage==T3_LADDER_FIGHTS-1u && !(g_ladder&LADDER_CARRY) && g_picks[1]==T3_LADDER_OGRE &&
           g_game.wins[0]>0u && !g_game.round_done) {
            /* The next round has begun: the original's Ogre scene reloads the fight here. */
            g_ladder|=LADDER_CARRY;
            g_carry[0]=g_game.wins[0];g_carry[1]=g_game.wins[1];
            g_carry[2]=(uint8_t)(g_game.round?g_game.round-1u:0u);
            restart_program(SCENE_PHASE);
        }
        return;
    }
    g_ladder_wait+=fields;
    if(g_ladder_wait<LADDER_RESULT_FIELDS && !(pad0->pressed&SAT_PAD_START))return;
    if(g_game.winner==0) {
        g_carry[0]=g_carry[1]=g_carry[2]=0;
        if(g_picks[1]==17u)g_ladder|=LADDER_GON;
        if(++g_arcade_stage>=T3_LADDER_FIGHTS)restart_program(PHASE_ENDING);
        g_ladder&=(uint8_t)~LADDER_CARRY;
        restart_program(PHASE_SELECT);
    }
    g_continue_left=T3_CONTINUE_FIELDS;
    ARCADE_SFX(0x8685);
}

/* Returns only in the fight phase, with both packs open. */
/* The previous program's argument, taken once: reading it forgets it (sat_exec_arg). */
static uint8_t g_boot_arg[SAT_EXEC_ARG_MAX];
static uint32_t g_boot_arg_bytes;
static int8_t g_boot_arg_state=-1;   /* -1 not read yet, 0 none, 1 read */
static uint8_t g_vs_resumed;          /* the menu's VS screen is up and ends before the fight */
static int boot_arg(void) {
    if(g_boot_arg_state<0)g_boot_arg_state=(int8_t)(sat_exec_arg(g_boot_arg,sizeof g_boot_arg,&g_boot_arg_bytes)==SAT_OK);
    return g_boot_arg_state;
}
static void enter_fight_phase(void) {
#if defined(T3_BOOT_FIGHTER_0)
    /* Test builds name a pairing and skip the menus. */
    g_picks[0]=T3_BOOT_FIGHTER_0;g_picks[1]=T3_BOOT_FIGHTER_1;
#if defined(T3_BALL_PROGRAM)
#if !defined(T3_BOOT_BALL_TYPE)
#define T3_BOOT_BALL_TYPE 0
#endif
    g_ball_type=T3_BOOT_BALL_TYPE;t3_move_probe_set_ball(1u,g_ball_type);
#endif
#if defined(T3_BOOT_PRACTICE)
    g_practice=1;t3_practice_menu_reset(&g_pmenu);t3_move_probe_set_practice(1u);
#endif
#else
    t3_key_config_default(&g_key_layout);
    const uint8_t* arg=g_boot_arg;
    const uint32_t arg_bytes=boot_arg()?g_boot_arg_bytes:0u;
    const int survival=arg_bytes==BOOT_ARG_BYTES+sizeof g_survival && ((arg[ARG_FLAGS]>>2)&3u)==T3_RUN_SURVIVAL;
    const int restarted=arg_bytes==BOOT_ARG_BYTES || arg_bytes==BOOT_ARG_BYTES+sizeof g_team_handoff || survival;
    if(survival)__builtin_memcpy(&g_survival,arg+BOOT_ARG_BYTES,sizeof g_survival);
    if(restarted) {
        g_picks[0]=arg[1]&ARG_PICK_ID;g_picks[1]=arg[2]&ARG_PICK_ID;g_arcade_stage=arg[3];
        g_costumes[0]=(uint8_t)(arg[1]>>ARG_COSTUME_SHIFT);g_costumes[1]=(uint8_t)(arg[2]>>ARG_COSTUME_SHIFT);g_show_profiler=arg[4]&1u;T3_READ_PRACTICE(arg[4]);
#if defined(T3_TL_TEST_DEBUG)
        g_show_profiler=1u;   /* emulator check of the timeline pages, never on a disc */
#endif

        g_run_mode=(arg[4]>>2)&3u;g_music_off=(arg[4]>>4)&1u;g_menu_flags=arg[4]&0xE0u;g_wins=arg[5];g_run_seconds=(uint16_t)((arg[6]<<8)|arg[7]);
#if !defined(T3_BALL_PROGRAM)
        t3_game_options_unpack(arg+ARG_OPTIONS,&g_options);
#endif
        if(t3_key_config_unpack(arg+ARG_KEYS,&g_key_layout))__builtin_memcpy(g_key_arg,arg+ARG_KEYS,T3_KEY_BYTES);
        else t3_key_config_default(&g_key_layout);
        __builtin_memcpy(g_seed,arg+ARG_SEED,sizeof g_seed);
        g_ladder=arg[ARG_LADDER];
        __builtin_memcpy(g_carry,arg+ARG_CARRY_WINS,sizeof g_carry);
        t3_move_probe_set_carry(g_carry[0],g_carry[1],g_carry[2]);
    }
#if defined(T3_BALL_PROGRAM)
    g_ball_type=restarted?(uint8_t)(arg[ARG_STAGE]&3u):0u;
    g_arcade_stage=g_ball_type;g_menu_flags|=ARG_BALL;
    t3_move_probe_set_ball(1u,g_ball_type);
#endif
    g_demo=restarted && arg[0]==PHASE_DEMO;
#if defined(T3_OGRE_SCENE)
    if(restarted && arg[0]==PHASE_OGRE) {
        /* The Ogre scene: the player's fighter becomes the stage-9 boss, Heihachi (Jin for a Heihachi player). */
        g_scene_player=g_picks[0];
        g_picks[0]=g_picks[0]==T3_LADDER_HEIHACHI?T3_LADDER_JIN:T3_LADDER_HEIHACHI;
        g_scene_costume=g_costumes[0];
        g_costumes[0]=t3_arcade_opponent_costume(g_costumes[0],g_picks[0]);   /* ladder entry 8's costume */
        t3_move_probe_set_scene(1u);
    }
#endif
    if(!restarted || (arg[0]!=PHASE_FIGHT && !g_demo && !SCENE_ON()))restart_program(restarted?PHASE_SELECT:PHASE_TITLE);
    if((arg[ARG_FLAGS]&(ARG_TEAM|ARG_BALL))==ARG_TEAM && arg_bytes!=BOOT_ARG_BYTES+sizeof g_team_handoff)
        SAT_PANIC_IF_ERROR(SAT_ERR_INVALID_ARG);
    /* Validate the packet before using its fighter IDs. */
    if (restarted && (arg[ARG_FLAGS]&(ARG_TEAM|ARG_BALL))==ARG_TEAM && arg_bytes==BOOT_ARG_BYTES+sizeof g_team_handoff) {
            __builtin_memcpy(&g_team_handoff,arg+BOOT_ARG_BYTES,sizeof g_team_handoff);
            if(!t3_team_battle_valid(&g_team_handoff,0))SAT_PANIC_IF_ERROR(SAT_ERR_INVALID_ARG);
            {
                t3_move_probe_team_bout(g_team_handoff.human_mask,g_team_handoff.health_side,g_team_handoff.health);
                /* Store team data for CPU level calculation and match config */
                /* The match config will be set up in psx_match.c */
                /* For CPU level, we need to calculate it here and set via t3_move_probe_set_cpu */
                int human_mask = g_team_handoff.human_mask;
                int cpu_side = (human_mask & 1) ? 1 : 0;  /* if side 0 is human, CPU is side 1 */
                int cpu_team_size = g_team_handoff.size[cpu_side]-g_team_handoff.index[cpu_side];

                /* FUN_800B0E78 uses the low bits of the video frame counter,
                 * then raises the level as the CPU runs out of members. */
                int difficulty = options_apply()?g_options.difficulty:1;
                int cpu_level = difficulty + 3 + (int)(sat_field_count() & 3u);

                /* FUN_800B0E78 increases the level as the CPU runs out of members. */
                if(human_mask==1 || human_mask==2) {
                    if(cpu_team_size==1)cpu_level+=3;
                    else if(cpu_team_size==2)cpu_level+=1;
                }

                /* Clamp to valid range */
                if (cpu_level > 9) cpu_level = 9;
                if (cpu_level < 0) cpu_level = 0;

                /* Set CPU for the CPU side */
                uint8_t cpu_mask = (uint8_t)(~human_mask & 3u);
                t3_move_probe_set_cpu(cpu_mask, difficulty, (uint8_t)cpu_level);
            }
    }
#endif
#if defined(T3_TEAM_ALT_COSTUMES)
    if((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM)
        SAT_PANIC_IF_ERROR(t3_fighter_packs_open_team(g_team_handoff.key[0][g_team_handoff.index[0]],
                                                     g_team_handoff.key[1][g_team_handoff.index[1]]));
    else if(g_costumes[0]|g_costumes[1])
        SAT_PANIC_IF_ERROR(t3_fighter_packs_open_team((unsigned)g_picks[0]<<2|g_costumes[0],
                                                     (unsigned)g_picks[1]<<2|g_costumes[1]));
    else
#endif
    SAT_PANIC_IF_ERROR(t3_fighter_packs_open(g_picks[0],g_picks[1]));
}
#endif

static sat_result_t start_fight_theme(void) {
#if defined(T3_FIGHTER_PACKS)
    static const uint8_t home_track[]=T3_ROSTER_TRACKS;
    return t3_stage_cdda_start(home_track[g_picks[t3_stage_side(g_demo)]]);
#else
    return t3_stage_cdda_start(7u);
#endif
}

#if defined(T3_ADX_MUSIC)
/* The ADX player has its own arena in .bss (adx_music.c), so every pairing plays the stream; CD-DA is the fallback
 * if it cannot start. The drive is the scheduler's while the stream plays. */
static sat_result_t start_fight_music(void) {
    sat_cdfs_volume_t* volume;
    sat_cd_block_t* block;
    sat_result_t st;
    if((st=t3_disc_volume(&volume))!=SAT_OK) t3_adx_music_skipped(2u,(uint32_t)-st);
    else if((st=t3_disc_block(&block))!=SAT_OK) t3_adx_music_skipped(3u,(uint32_t)-st);
    else if(t3_adx_music_start_resident(volume,block,IMA_SAMPLE_COUNT,IMA_SAMPLE_RATE,IMA_BYTES)==SAT_OK) {
        g_adx_on=1;
        return SAT_OK;
    }
    return start_fight_theme();
}
#else
#define start_fight_music start_fight_theme
#endif

#if defined(T3_VDP2_FLOOR)
#if defined(T3_STAGE_SPLIT_PROBE)
/* Elapsed milliseconds for cart setup, stage load and stage init. Keep
 * the VS fade and the rest of the boot outside the measured intervals. */
volatile uint32_t g_t3_stage_boot_ms[3];
#define STAGE_BOOT_TIME(slot,call) do { \
    const uint32_t started=sat_time_ms(); \
    SAT_PANIC_IF_ERROR(call); \
    g_t3_stage_boot_ms[slot]=sat_time_ms()-started; \
} while(0)
#else
#define STAGE_BOOT_TIME(slot,call) SAT_PANIC_IF_ERROR(call)
#endif
static unsigned fight_stage_number(void) {
#if defined(T3_BALL_PROGRAM)
    return 19u;
#elif defined(T3_FIGHTER_PACKS)
    static const uint8_t home_stage[]=T3_ROSTER_STAGES;
    return home_stage[g_picks[t3_stage_side(g_demo)]];
#else
    return 0u;
#endif
}

static sat_result_t load_fight_stage(void) {
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BALL_PROGRAM)
    return t3_stage_vdp2_load(fight_stage_number(),t3_stage_true_ogre(g_picks),g_faces,sizeof g_faces);
#else
    return t3_stage_vdp2_load(fight_stage_number(),0,g_faces,sizeof g_faces);
#endif
}
#endif

/* `player` 0 or 1 picks the layout and the STEP key's state; `first` is the batch's first tick (a press counts once). */
__attribute__((noinline,optimize("Os")))
static t3_input_t controller(const sat_pad_state_t* pad, int facing, unsigned player, unsigned first) {
    t3_input_t out = {0,0};
    uint16_t mask;
    unsigned suppress;
    if (!pad->connected) return out;
    mask = pad->held;
    out = t3_key_config_step(g_key_layout.action[player],&g_key_step[player],mask,pad->pressed,first,&suppress);
    if (!suppress) {
        if (mask & (facing > 0 ? SAT_PAD_RIGHT : SAT_PAD_LEFT))
            out.held |= T3_IN_FORWARD;
        if (mask & (facing > 0 ? SAT_PAD_LEFT : SAT_PAD_RIGHT))
            out.held |= T3_IN_BACK;
        if (mask & SAT_PAD_UP) out.held |= T3_IN_LEFT;
        if (mask & SAT_PAD_DOWN) out.held |= T3_IN_RIGHT;
    }
    /* The port's own extras sit on buttons the layout leaves unused: guard on L, crouch on R, jump on C. */
    if ((mask & SAT_PAD_L) && g_key_layout.action[player][6] == T3_KEY_NONE) out.held |= T3_IN_GUARD;
    if ((mask & SAT_PAD_R) && g_key_layout.action[player][7] == T3_KEY_NONE) out.held |= T3_IN_CROUCH;
    if ((mask & SAT_PAD_C) && g_key_layout.action[player][2] == T3_KEY_NONE) out.held |= T3_IN_JUMP;
    return out;
}

#if defined(T3_POSE_HELPER)
/* Between the Master's own stages while the Slave simulates: take a posted pose job (pose_helper.c). */
#define T3_POSE_HELP() ((void)t3_pose_helper_serve())
#else
#define T3_POSE_HELP() ((void)0)
#endif
#if defined(T3_SLAVE_SIMULATION)
extern sat_result_t t3_simulation_task_entry(const void*,uint32_t,void*,uint32_t,uint32_t*);
sat_result_t t3_simulation_task_body(const void* input,uint32_t bytes,void* output,
        uint32_t capacity,uint32_t* written) {
    if(!input || bytes!=sizeof(simulation_job_t) || !output ||
       capacity<sizeof(t3_match_t) || !written)return SAT_ERR_INVALID_ARG;
    const simulation_job_t* job=input;
    t3_match_t* view=output; /* Executor supplies an uncached Slave alias. */
    if(!job->count || job->first+job->count>T3_MAX_RECOVERY_FIELDS)return SAT_ERR_INVALID_ARG;
    if(g_slave_simulation_epoch!=job->epoch) {
        const sat_result_t st=t3_move_probe_simulation_sync(1);
        if(st!=SAT_OK)return st;
        g_slave_simulation_epoch=job->epoch;
    }
    SLAVE_FRT_START(ticks_started);
    if(job->practice.on)t3_move_probe_practice_apply(&job->practice);
    for(uint32_t i=0;i<job->count;++i) {
        t3_input_t p1=controller(&job->pads[0],view->fighters[0].facing,0u,!(job->first+i));
        t3_input_t p2=controller(&job->pads[1],view->fighters[1].facing,1u,!(job->first+i));
        if(job->practice.on){p1=t3_move_probe_practice_p1(p1);p2=t3_move_probe_practice_p2(p2);}
        if(job->first+i) {p1.pressed=0;p2.pressed=0;}
#if defined(T3_REPLAY_INPUT_TAPE)
        t3_input_tape_step(view->total_ticks,&p1,&p2);
#endif
        /* T3_SIM_PROFILE times the Slave's ticks; the tick count stands in
         * for the field (the warm-up skips the first 300). */
        T3_TL(t3_tl_slave_begin(T3_TL_S_TICK));
        t3_sim_tick_begin(view->total_ticks,view->total_ticks);
        const sat_result_t st=t3_move_probe_owned_step(p1,p2,view);
        if(st!=SAT_OK)return st;
        T3_SIM_START(bridge_started,T3_SIM_BRIDGE);
        t3_move_probe_tick(view);
        if(job->practice.on)t3_move_probe_practice_tick(job->practice_pad,i?0u:job->practice_pressed);
        t3_combat_events_tick(view->total_ticks);
        T3_SIM_END(bridge_started);
        t3_sim_tick_end();
        T3_TL(t3_tl_slave_end());
    }
    SLAVE_FRT_ADD(0,ticks_started);
#if defined(T3_SLAVE_FRT_ON) && !defined(T3_SLAVE_FRT_PROBE)
    g_t3_slave_frt[7]=sat_sh2_cache_control();
#endif
    g_t3_slave_sim_ticks=view->total_ticks;
    ++g_t3_slave_sim_jobs;
    *written=sizeof(*view);
    return SAT_OK;
}

static sat_result_t simulation_submit(const sat_pad_state_t pads[2],uint32_t first,
        uint32_t count,sat_parallel_handle_t* handle) {
    g_simulation_job=(simulation_job_t){{pads[0],pads[1]},first,count,g_simulation_epoch,practice_settings(&pads[1]),
                                        practice_pad_word(&pads[0]),practice_pad_pressed(&pads[0])};
    return sat_parallel_submit(SIMULATION_TASK,&g_simulation_job,sizeof(g_simulation_job),
        &g_game,sizeof(g_game),handle);
}

#if defined(T3_SLAVE_SIMULATION_POLL_TICKS)
static sat_result_t simulation_wait(sat_parallel_handle_t handle) {
    const uint16_t begin=sat_time_frc();
    uint16_t checked=begin;
    uint32_t spins=0;
    for(;;) {
        /* A short wait services the same owned task and propagates executor
         * errors. A timeout retains ownership; it never reruns the task. */
        const sat_result_t st=sat_parallel_wait(handle,1u);
        if(st!=SAT_ERR_TIMEOUT)return st;
        uint16_t now=sat_time_frc();
        while((uint16_t)(now-checked)<T3_SLAVE_SIMULATION_POLL_TICKS) {
            if((uint16_t)(now-begin)>=SIMULATION_TIMEOUT || ++spins>=2000000u)
                return SAT_ERR_TIMEOUT;
            now=sat_time_frc();
        }
        checked=now;
        if((uint16_t)(now-begin)>=SIMULATION_TIMEOUT)return SAT_ERR_TIMEOUT;
    }
}
#endif

#if defined(T3_POSE_HELPER) && !defined(T3_SLAVE_SIMULATION_POLL_TICKS)
/* While the Slave runs its ticks the Master computes the pose jobs it posts
 * (pose_helper.c), then waits as sat_parallel_wait would. */
static sat_result_t simulation_wait_helping(sat_parallel_handle_t handle) {
    uint16_t last=sat_time_frc();
    uint32_t elapsed=0;
    for(;;) {
        const sat_result_t st=sat_parallel_service();
        if(st!=SAT_OK)return st;
        if(sat_parallel_done(handle))return sat_parallel_wait(handle,SIMULATION_TIMEOUT);
        (void)t3_pose_helper_serve();
        const uint16_t now=sat_time_frc();
        elapsed+=(uint16_t)(now-last);last=now;
        if(elapsed>=SIMULATION_TIMEOUT)return sat_parallel_wait(handle,SIMULATION_TIMEOUT);
    }
}
#endif

static sat_result_t simulation_join(sat_parallel_handle_t handle,uint32_t count) {
#if defined(T3_ADX_MUSIC)
    if(g_adx_due && sat_parallel_service()==SAT_OK && !sat_parallel_done(handle))adx_service_due();
#endif
    const uint32_t started=sat_time_ms();
#if defined(T3_RATE_METER)
    const uint32_t join_started=meter_ticks();
#endif
#if defined(T3_SLAVE_SIMULATION_POLL_TICKS)
    sat_result_t st=simulation_wait(handle);
#elif defined(T3_POSE_HELPER)
    sat_result_t st=simulation_wait_helping(handle);
#else
    sat_result_t st=sat_parallel_wait(handle,SIMULATION_TIMEOUT);
#endif
    g_t3_slave_sim_wait_ms=sat_time_ms()-started;
#if defined(T3_RATE_METER)
    g_meter_join+=meter_ticks()-join_started;
#endif
    if(g_t3_slave_sim_wait_ms>g_t3_slave_sim_max_wait_ms)
        g_t3_slave_sim_max_wait_ms=g_t3_slave_sim_wait_ms;
    if(st==SAT_ERR_TIMEOUT) {
        /* Authoritative work may be partial. Stop it; never redo its ticks. */
        (void)sat_parallel_abort(handle,SIMULATION_TIMEOUT);
        return st;
    }
    if(st!=SAT_OK)return st;
    uint32_t written=0;
    if((st=sat_parallel_result(handle,&written))!=SAT_OK) return st;
    if(written!=sizeof(g_game))return SAT_ERR_VERIFY_FAILED;
    if((st=sat_parallel_release(handle))!=SAT_OK) return st;
    if((st=t3_move_probe_simulation_sync(0))!=SAT_OK) return st;
    T3_TL(t3_tl_phase(T3_TL_MTICK));
    /* The single-clip bridge has no time-varying generic clip selection.
     * Advance its exact tick count locally; Slave never mutates actor storage. */
#if defined(T3_RATE_METER)
    const uint16_t master_tick_started=sat_time_frc();
#endif
    for(uint32_t i=0;i<count;++i)
        if((st=t3_characters_tick(&g_game))!=SAT_OK) return st;
#if defined(T3_RATE_METER)
    g_meter.master_tick+=(uint16_t)(sat_time_frc()-master_tick_started);
    g_meter.master_ticks+=count;
#endif
    return SAT_OK;
}

static void capture_image_match(void) {
    g_image_match=g_game;
#if defined(T3_PARTICLE_IMAGE_SNAPSHOT)
    SAT_PANIC_IF_ERROR(t3_move_probe_capture_particles());
#endif
#if defined(T3_ORIGINAL_HUD) && defined(T3_ENABLE_PSX_OWNED_MATCH)
    t3_move_probe_hud_bars(g_image_hud_bars);
#endif
    g_image_round[0]=t3_move_probe_round_value(0);
    g_image_round[1]=t3_move_probe_round_value(1);
    g_image_round[2]=t3_move_probe_round_value(4);
    g_image_round[3]=t3_move_probe_round_value(11);
    g_image_round[4]=t3_move_probe_round_value(10);
    g_image_round[5]=t3_move_probe_round_value(12);
#if defined(T3_ORIGINAL_HUD)
    g_image_round[6]=t3_move_probe_round_value(13);
    g_image_round[7]=t3_move_probe_round_value(14);
    g_image_round[8]=t3_move_probe_round_value(15);
    g_image_round[9]=t3_move_probe_round_value(16);
    g_image_round[10]=t3_move_probe_round_value(17);
    g_image_round[11]=t3_move_probe_round_value(18);
    g_image_round[12]=t3_move_probe_round_value(19);
#endif
    g_t3_slave_sim_pose_tick=g_game.total_ticks;
}

#if defined(T3_FUSED_ACTOR_PREPARATION)
/* The deferred ticks follow the Slave's actor in one task, so they start as
 * soon as that actor is prepared instead of after the Master's actor, the
 * merge and another dispatch. The image state is captured just before. */
enum { PREPARE_SIMULATION_TASK=0x102u };
static simulation_job_t g_prepare_job;
static sat_parallel_handle_t g_prepare_handle;

extern void t3_prepare_worker_entry(void);
static sat_result_t prepare_simulation_entry(const void* input,uint32_t bytes,void* output,
        uint32_t capacity,uint32_t* written) {
    T3_TL(t3_tl_slave_begin(T3_TL_S_PREP));
#if defined(T3_SLAVE_FRT_PROBE)
    /* W1.1: is the unconditional purge recoverable latency? One FRT tick is
     * 1/28.636 MHz; a field is 3,728 ticks. */
    SLAVE_FRT_START(purge_started);
    sat_parallel_purge_cache(); /* the worker reads the Master's cached data */
    SLAVE_FRT_ADD(5,purge_started);
    SLAVE_FRT_COUNT(6);
    {
        const uint32_t purge=(uint16_t)(sat_time_frc()-purge_started);
        if(purge>g_t3_slave_frt[7])g_t3_slave_frt[7]=purge;
    }
#else
    sat_parallel_purge_cache(); /* the worker reads the Master's cached data */
#endif
    SLAVE_FRT_START(prep_started);
    t3_prepare_worker_entry();
    SLAVE_FRT_ADD(1,prep_started);
    T3_TL(t3_tl_slave_end());
    const sat_result_t st=t3_simulation_task_entry(input,bytes,output,capacity,written);
    /* The Master is still drawing; its camera and stage inputs are final. */
#if defined(T3_FRAME_TIMELINE)
    if(st==SAT_OK && g_stage_on_worker) {
        t3_tl_slave_begin(T3_TL_S_STAGE);
        const sat_result_t stage=stage_worker();
        t3_tl_slave_end();
        return stage;
    }
    return st;
#else
    return st==SAT_OK && g_stage_on_worker?stage_worker():st;
#endif
}

static sat_result_t start_prepare_simulation(void) {
#if defined(T3_NATIVE_WAIT_PROBE)
    g_t3_dispatch_ticks=(uint16_t)(sat_time_frc()-g_t3_prepare_started_frc);
#endif
    capture_image_match();
    g_stage_on_worker=T3_PERF_MODE!=1;
    stage_claim_reset();
    g_simulation_job=g_prepare_job;
    return sat_parallel_submit(PREPARE_SIMULATION_TASK,&g_simulation_job,
        sizeof(g_simulation_job),&g_game,sizeof(g_game),&g_prepare_handle);
}
#endif
#endif

/* The Saturn HUD maps the original mode-0 2D rectangle (0,20,368,448)
 * into 320x224: x' = x*20/23, y' = (y-20)/2. The 3D projection's centre
 * at x=192 does not add a crop offset to these 2D coordinates. The
 * original-HUD build keeps FUN_8004E55C's lengths in 152-pixel units at 60 Hz
 * and only converts them here for the VDP1 sprite width. */
enum { BAR_X0 = 9, BAR_X1 = 176, BAR_WIDTH = 136, BAR_FILL = 132,
       BAR_Y = 10, BAR_HEIGHT = 12 };
#if !defined(T3_ORIGINAL_HUD_BARS) || !defined(T3_ENABLE_PSX_OWNED_MATCH)
static int g_recent_damage[2];
static void health_bar(int x, int inner_right, int health, int* recent) {
    int length = (health * BAR_WIDTH + T3_MAX_HEALTH - 1) / T3_MAX_HEALTH;
    if (length < 0) length = 0;
    if (length > BAR_WIDTH) length = BAR_WIDTH;
    if (*recent < length) *recent = length;
    else if (*recent > length) *recent -= (*recent - length + 7) / 8;
#if defined(T3_ORIGINAL_HUD_BARS)
    SAT_PANIC_IF_ERROR(t3_original_hud_bar(x,BAR_Y,BAR_WIDTH,length,*recent,inner_right));
#else
    const uint16_t empty = SAT_RGB555(13,4,4);
    SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud, x, BAR_Y, BAR_WIDTH, BAR_HEIGHT, 0, 1u, empty, empty));
    if (*recent > 0)
        SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud, inner_right ? x + BAR_WIDTH - *recent : x,
            BAR_Y, *recent, BAR_HEIGHT, 1u, 1u, empty, SAT_RGB555(28,22,4)));
    if (length > 0)
        SAT_PANIC_IF_ERROR(sat_hud_bar(&g_hud, inner_right ? x + BAR_WIDTH - length : x,
            BAR_Y, length, BAR_HEIGHT, 1u, 1u, empty, SAT_RGB555(6,27,12)));
#endif
}
#endif

static void draw_hud(void) {
#if defined(T3_SLAVE_SIMULATION)
    const t3_match_t* game=&g_image_match;
#else
    const t3_match_t* game=&g_game;
#endif
#if defined(T3_RENDER_BENCH_TICK) && !defined(T3_RENDER_BENCH_HIDE_STATUS)
#if defined(T3_STAGE_HUD)
    enum { BENCH_STATUS_Y=183 };
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,"RENDER BENCHMARK",80,BENCH_STATUS_Y));
#else
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,"RENDER BENCHMARK",80,65));
#endif
#endif
#if !defined(T3_ORIGINAL_HUD)
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud, "P1", 8, 5));
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud, t3_move_probe_cpu_mask()&2u?"CPU":"P2", 288, 5));
#endif
    /* HudRoundUpdate draws nothing while hud_shown (0x800AE6C8) is 0: Tekken Ball clears it from result frame 16 until its
     * deciding point's last replay ends, which hides the bars, timer, marks, names and mode line together */
    int ball_hidden=0;
    (void)ball_hidden;   /* not every configuration reads it */
#if defined(T3_ORIGINAL_HUD_BARS) && defined(T3_ENABLE_PSX_OWNED_MATCH)
#if defined(T3_SLAVE_SIMULATION)
    const t3_psx_hud_bar_t* bars=g_image_hud_bars;
#else
    t3_psx_hud_bar_t current_bars[2];
    t3_move_probe_hud_bars(current_bars);
    const t3_psx_hud_bar_t* bars=current_bars;
#endif
#if defined(T3_SLAVE_SIMULATION) && defined(T3_ORIGINAL_HUD)
    ball_hidden=(g_image_round[12]&2)!=0;
#else
    ball_hidden=(t3_move_probe_round_value(19)&2)!=0;
#endif
    /* practice sets hud_shown to 0 (practice_mode.gd frame), and Tekken Ball while its deciding point replays: no bars,
     * timer, marks or names */
    if(!g_practice && !ball_hidden) {
        SAT_PANIC_IF_ERROR(t3_original_hud_bar(BAR_X0,BAR_Y,BAR_WIDTH,
            bars[0].drawn*BAR_FILL/152,bars[0].recent*BAR_FILL/152,1));
        SAT_PANIC_IF_ERROR(t3_original_hud_bar(BAR_X1,BAR_Y,BAR_WIDTH,
            bars[1].drawn*BAR_FILL/152,bars[1].recent*BAR_FILL/152,0));
    }
#if defined(T3_BALL_PROGRAM)
    {
        /* Tekken Ball's two power gauges (FUN_800B4E6C, ball_hud_art.c); the gauge of the player whose charged ball is in
         * play pulses (the owner of a ball with a charge) */
        const t3_ball_view_t* bv=t3_move_probe_ball();
        if(bv) {
            const unsigned highlight=bv->ball.charge!=0 && bv->ball.owner>=0 && bv->ball.owner<2?1u<<bv->ball.owner:0u;
            SAT_PANIC_IF_ERROR(t3_ball_hud_gauges(bv->gauge,highlight,sat_field_count()));
#if defined(T3_BALL_TEST_POINT)
            {   /* test only: effects in the pool and the particles the prepare calls visible */
                char text[20]="FX 00 V00";
                const unsigned n=t3_move_probe_effect_count(),v=(unsigned)g_t3_prepared_particles.visible;
                text[3]=(char)('0'+n/10u%10u);text[4]=(char)('0'+n%10u);text[7]=(char)('0'+v/10u%10u);text[8]=(char)('0'+v%10u);
                SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,text,8,60));
            }
#endif
            if(!ball_hidden)SAT_PANIC_IF_ERROR(t3_ball_hud_mode_line(0u,sat_field_count(),g_ball_pad2));   /* the mode line (FUN_8004EFF8) */
            /* the texts over the ball: "!" for a set or an unblockable, the charge a hit added; they rise while they last */
            t3_psx_camera_matrix_t view_matrix;
            if(t3_move_probe_camera_matrix(&view_matrix)) {
                if(bv->ball.kind==2&&bv->active) {
                    /* a point's flash (kind 2, ball_sim._streaks): four streaks from the ball's centre to the top and bottom of
                     * the screen, 8 * k dots wide at the far end and jittered sideways; half-transparent white */
                    static uint32_t jitter=0x2545F491u;
                    int32_t centre[3];
                    t3_psx_camera_project(&view_matrix,bv->ball.pos,centre);
                    const int cx=t3_psx_viewport_x(centre[0])-160,cy=t3_psx_viewport_y(centre[1])-112;
                    for(unsigned k=0;k<4u;++k) {
                        jitter=jitter*1664525u+1013904223u;
                        const int x0=t3_psx_viewport_x(centre[0]+(int)((jitter>>20)&0x7FFu)-0x400)-160;
                        const int x1=x0+(int)(bv->ball.timer*8*20/23),y=(k&2u)?-112:111;
                        const sat_quad2_t q={{(int16_t)cx,(int16_t)cx,(int16_t)x1,(int16_t)x0},{(int16_t)cy,(int16_t)cy,(int16_t)y,(int16_t)y}};
                        SAT_PANIC_IF_ERROR(sat_draw_quad2_polygon_effects(&q,SAT_RGB555(31,31,31),SAT_SPRITE_FLAG_HALF_TRANSPARENT));
                    }
                }
                if((bv->ball.kind==6||bv->ball.kind==7||bv->ball.kind==9)&&bv->active) {
                    /* The charged ball's glow (effect type 15, FUN_80073F78): kinds 6 and 7 loop the hitter's character flipbook
                     * (frames 9 to 20) on the ball, kind 9 is a flame (type 6's grow and loop); the sprite is the quad of the
                     * original's model 0x8002595C (half size 576, 1 by 5/3 on the screen) over the ball. */
                    static unsigned glow_tick,glow_kind;
                    int32_t centre[3],edge[3],offset[3]={bv->ball.pos[0]+576,bv->ball.pos[1],bv->ball.pos[2]};
                    t3_psx_camera_project(&view_matrix,bv->ball.pos,centre);
                    t3_psx_camera_project(&view_matrix,offset,edge);
                    const int cx=t3_psx_viewport_x(centre[0])-160,cy=t3_psx_viewport_y(centre[1])-112;
                    int half_w=t3_psx_viewport_x(edge[0])-t3_psx_viewport_x(centre[0]);
                    int half_h=t3_psx_viewport_y(centre[1]+(edge[0]-centre[0])*5/3)-t3_psx_viewport_y(centre[1]);
                    if(half_w<0)half_w=-half_w;
                    if(half_h<0)half_h=-half_h;
                    if((unsigned)bv->ball.kind!=glow_kind){glow_kind=(unsigned)bv->ball.kind;glow_tick=0;}
                    SAT_PANIC_IF_ERROR(t3_flipbook_burst_ball_glow(cx,cy,half_w,half_h,glow_kind,glow_tick++));
                }
                for(unsigned k=0;k<BALL_POPUPS;++k) {
                    const t3_ball_popup_t* pp=&bv->popup[k];
                    int32_t projected[3];
                    if(!pp->used)continue;
                    t3_psx_camera_project(&view_matrix,pp->pos,projected);
                    const int px=t3_psx_viewport_x(projected[0]),py=t3_psx_viewport_y(projected[1])-8-(int)pp->age/2;
                    if(pp->number<0)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"!",px,py));
                    else SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"",(uint32_t)pp->number,px-6,py));
                }
            }
        }
    }
#endif
#else
    health_bar(BAR_X0,1,game->fighters[0].health,&g_recent_damage[0]);
    health_bar(BAR_X1,0,game->fighters[1].health,&g_recent_damage[1]);
#endif
    draw_sparks();
#if !defined(T3_ORIGINAL_HUD)
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "ROUND ", game->round, 8, 35));
#endif
#if defined(T3_ORIGINAL_HUD)
    /* FUN_8004E410/FUN_8004E87C: digits at original x 184/169, y 22; marks
     * from x 151/202 at y 70, 14 apart. FUN_8004EB9C: names at 14 and
     * 354-width, y 66, on plates from four pixels outside the name, rows
     * y+9..y+19. */
    /* Practice has no round timer; its attack data (modes.md) shows in the debug font instead. */
#if !defined(T3_BALL_PROGRAM)
        if(g_pause.open && !g_practice) {
            int drawn=0;
            if(g_pause.command) {
#if defined(T3_PRACTICE_FONT)
                command_view_t cv={0};
                uint32_t size;
                cv.blob=command_blob(&size);cv.size=size;
                cv.character[0]=g_picks[0];cv.character[1]=g_picks[1];
                t3_practice_menu_view_t view={.menu=&g_pause_list,.player_name={t3_fighter_name(g_picks[0]),t3_fighter_name(g_picks[1])},
                    .command_line=command_view_line,.context=&cv};
                if(cv.blob)view.column[0]=(t3_practice_command_column_t){1u,g_pause_list.command_count[0],g_pause_list.command_cursor,g_picks[0],g_pause_list.command_offset};
                drawn=t3_practice_menu_draw(&view);
#endif
            } else {
#if defined(T3_PRACTICE_FONT)
                drawn=t3_pause_menu_draw(&g_pause,(unsigned)(sat_field_count()>>5)&1u);
#endif
            }
            if(!drawn && !g_pause.command) {   /* without PFONT.BIN: the items in the debug font */
                static const char* const PAUSE_ITEMS[T3_PAUSE_ITEMS]={"CANCEL","COMMAND","RESET"};
                SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,"PAUSE",60,88));
                for(unsigned r=0;r<T3_PAUSE_ITEMS;++r) {
                    char line[16]="  ";
                    unsigned n=2;
                    for(const char* c=PAUSE_ITEMS[r];*c && n<14u;++c)line[n++]=*c;
                    line[n]=0;
                    if(r==g_pause.cursor)line[0]='>';
                    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,line,60,100+12*(int)r));
                }
            }
        }
#endif
    if(g_practice) {
        /* modes.md Practice HUD: TOTAL DMG for each side (columns 23 and 1), the last hit's DMG and share, and the
         * combo counter, in the debug font until the original's fonts cover digits. */
        int original_text=0;
#if defined(T3_PRACTICE_FONT)
        if(!g_pmenu.open && !g_pmenu.command_open) {   /* FUN_800B6898 in the original font (PFONT.BIN) */
            const t3_practice_hud_t hud={.state=t3_move_probe_practice_state(),.sub=g_pmenu.sub,.replay_setting=g_pmenu.replay_setting,
                .attack_data=g_pmenu.attack_data,.recorder=g_pmenu.recorder,
                .combo_known=(uint8_t)(g_pmenu.combo_count[g_pmenu.combo_player&1u]!=0)};
            original_text=t3_practice_hud_draw(&hud);
        }
#endif
        for(unsigned side=0;side<2u && g_pmenu.attack_data && !g_pmenu.open && !original_text;++side) {
            const t3_practice_player_t* pd=&t3_move_probe_practice_state()->data.p[side^1u];   /* the hits the other side landed */
            const int x=side?232:8;
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"TOTAL DMG:",(uint32_t)pd->total,x,60));
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"DMG:",(uint32_t)pd->hit_damage,x,72));
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"PCT:",(uint32_t)pd->hit_share,x,84));
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"COMBO ",(uint32_t)pd->combo,x,96));
        }
        int menu_in_original_font=0;
#if defined(T3_PRACTICE_FONT)
        if(g_pmenu.open) {
            command_view_t cv={0};
            uint32_t size;
            cv.blob=command_blob(&size);cv.size=size;
            const unsigned who=g_pmenu.sub==T3_PM_SUB_COMBO?(g_pmenu.combo_player&1u):0u;
            cv.character[0]=g_picks[who];cv.character[1]=g_picks[1];
            t3_practice_menu_view_t view={.menu=&g_pmenu,.player_name={t3_fighter_name(g_picks[0]),t3_fighter_name(g_picks[1])},
                .command_line=command_view_line,.context=&cv};
            if(cv.blob) {
                view.column[0]=(t3_practice_command_column_t){1u,g_pmenu.command_count[who],g_pmenu.command_cursor,g_picks[who],g_pmenu.command_offset};
                view.column[1]=(t3_practice_command_column_t){g_pmenu.command_two,g_pmenu.command_count[1],g_pmenu.command_cursor2,g_picks[1],g_pmenu.command_offset2};
            }
            menu_in_original_font=t3_practice_menu_draw(&view);
        }
#endif
        if(g_pmenu.open && !menu_in_original_font) {
            /* Without PFONT.BIN: the page in the debug font, one line per item. */
            uint8_t rows[T3_PM_MAX_ROWS];
            const unsigned count=g_pmenu.mode_select?0u:t3_practice_menu_rows(&g_pmenu,rows);
            static const char* const SELECT[T3_PM_SELECT_ROWS]={"1P FREESTYLE","VS CPU","COMBO TRAINING","PLAYER SELECT","RESET"};
            static const char* const ITEMS[]={"OK","COMMAND LIST","TRAINING DUMMY","COUNTER ATTACKS","CPU DIFFICULTY","CPU LEVEL",
                "ATTACK DATA","HIT ANALYSIS","COMBO REPLAY","COMBO PLAYER","COMBO TYPE","RETURN TO MODE SELECT"};
            const unsigned lines=g_pmenu.mode_select?(unsigned)T3_PM_SELECT_ROWS:count;
            for(unsigned r=0;r<lines;++r) {
                char line[40]="  ";
                unsigned n=2;
                for(const char* c=g_pmenu.mode_select?SELECT[r]:ITEMS[rows[r]];*c && n<38u;++c)line[n++]=*c;
                line[n]=0;
                if(r==t3_practice_menu_cursor(&g_pmenu))line[0]='>';
                SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,line,60,100+12*(int)r));
            }
        }
#if defined(T3_PRACTICE_SELFTEST)
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"SF ",g_selftest_frame,252,100));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"TK ",g_game.total_ticks,252,110));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"RD ",(uint32_t)g_game.round,252,120));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"PX ",(uint32_t)t3_move_probe_owned_value(0u,1u),252,140));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"LX ",(uint32_t)t3_move_probe_owned_value(1u,1u),252,150));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"PZ ",(uint32_t)t3_move_probe_owned_value(0u,3u),252,160));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"LZ ",(uint32_t)t3_move_probe_owned_value(1u,3u),252,170));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"MN ",(uint32_t)(g_pmenu.open|(g_pmenu.dummy<<4)|(g_pmenu.freeze_signal<<8)),252,130));
#endif
        if(g_pmenu.attack_data && !g_pmenu.open) {   /* not over the menu or the command list */
            /* The hit markers (FUN_800B75AC): a burst with its level label at the hit's screen point; as text without the pictures. */
            for(unsigned k=0;k<T3_PRACTICE_MARKERS;++k) {
                if(t3_move_probe_practice_state()->markers.frames[k]<=0)continue;
                const unsigned a=(unsigned)t3_move_probe_practice_state()->markers.attack[k];
#if defined(T3_PRACTICE_ICONS) && defined(T3_ORIGINAL_FIGHTER_PROJECTION)
                if(t3_practice_icons_ready()) {
                    t3_psx_camera_matrix_t camera;
                    if(t3_move_probe_camera_matrix(&camera)) {
                        int32_t screen[3];
                        t3_psx_camera_project(&camera,t3_move_probe_practice_state()->markers.point[k],screen);
                        SAT_PANIC_IF_ERROR(t3_practice_icons_marker(t3_practice_marker_kind(a),screen[0],screen[1]));
                    }
                    continue;
                }
#endif
                const char* level=(a&0x18u)==0x18u?"MID":(a&0x10u)?"HIGH":(a&0x08u)?"LOW":"UNBLOCKABLE";
                SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,level,120,120+12*(int)k));
            }
        }
        if(!g_pmenu.open) {
            /* The guide's prompts (FUN_800B6898, modes.md): Select plays the combo guide. */
            const t3_practice_guide_t* guide=&t3_move_probe_practice_state()->guide;
            const char* prompt=NULL;
            if(g_pmenu.sub==T3_PM_SUB_COMBO || (g_pmenu.sub==T3_PM_SUB_FREE && g_pmenu.recorder)) {
                if(g_pmenu.sub==T3_PM_SUB_COMBO && !g_pmenu.combo_count[g_pmenu.combo_player&1u])prompt="NO COMBOS";
                else switch(guide->state) {
                    case T3_GUIDE_READY:prompt=g_pmenu.sub==T3_PM_SUB_COMBO?"PLAY = SELECT":"PLAY(SEL) REC(DW+SEL)";break;
                    case T3_GUIDE_RECORD_WAIT:prompt="START REC = ANY KEY";break;
                    case T3_GUIDE_RECORDING:prompt="REC (STOP = SEL)";break;
                    case T3_GUIDE_PLAY:prompt="PLAY";break;
                    case T3_GUIDE_MODE:prompt="GUIDE MODE";break;
                    case T3_GUIDE_REPLAY:prompt="PLAY";break;
                    default:break;
                }
            }
            if(prompt && !original_text)SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,prompt,100,24));
        }
        if(g_pmenu.sub==T3_PM_SUB_COMBO && !g_pmenu.command_open) {   /* the USA key display: only with the guide, outside FREE */
            /* The key display (FUN_800B7C84): the new directions and buttons, oldest first from x 12, 23 apart, along y 400. */
#if defined(T3_PRACTICE_ICONS)
            if(t3_practice_icons_ready()) {
                const t3_practice_state_t* ps=t3_move_probe_practice_state();
                t3_practice_key_item_t items[T3_KEY_ITEMS];
                const unsigned count=t3_practice_keys_items(&ps->keys,ps->guide.replay_pos,ps->guide.prompt,ps->guide.prompt_timer,
                                                            ps->guide.guide_prompt!=0,items);
                for(unsigned k=0;k<count;++k) {
                    const int x=12+23*(int)k;
                    if(items[k].pad&0xF000u)SAT_PANIC_IF_ERROR(t3_practice_icons_arrow(items[k].pad,items[k].colour,x,400));
                    else SAT_PANIC_IF_ERROR(t3_practice_icons_button(items[k].pad,items[k].colour,x,400));
                }
            } else
#endif
            for(unsigned age=0;age<7u;++age) {
                char text[8];
                t3_practice_keys_text(&t3_move_probe_practice_state()->keys,age,text);
                if(text[0])SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,text,8+40*(int)(6u-age),208));
            }
        }
    } else if(ball_hidden) {
    } else
#if defined(T3_BALL_PROGRAM)
    SAT_PANIC_IF_ERROR(t3_original_hud_timer_infinite(t3_original_hud_x(169),1));   /* Tekken Ball plays without a time limit */
#else
    if(timer_infinite())SAT_PANIC_IF_ERROR(t3_original_hud_timer_infinite(t3_original_hud_x(169),1));
    else SAT_PANIC_IF_ERROR(t3_original_hud_timer((game->timer + 59u) / 60u,t3_original_hud_x(169),1));
#endif
    if(!g_practice && !ball_hidden) {
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BALL_PROGRAM)
        if((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM) {
            for(unsigned side=0;side<2;++side)
                SAT_PANIC_IF_ERROR(t3_original_hud_team(side,g_team_handoff.index[side],g_team_handoff.size[side]));
        } else
#endif
        for(unsigned mark=0;mark<(g_run_mode==T3_RUN_SURVIVAL?1u:2u);++mark) {
            SAT_PANIC_IF_ERROR(t3_original_hud_mark(0,game->wins[0]>mark,t3_original_hud_x(151-14*(int)mark),25));
            SAT_PANIC_IF_ERROR(t3_original_hud_mark(1,game->wins[1]>mark,t3_original_hud_x(202+14*(int)mark),25));
        }
        SAT_PANIC_IF_ERROR(t3_original_hud_plate(t3_original_hud_x(10),27,NAME_PLATE(0)));
        SAT_PANIC_IF_ERROR(t3_original_hud_name(0,t3_original_hud_x(14),23,NAME_PADDED(0)*7/8));
        /* P2's name is right-anchored at 354 (FUN_8004EB9C): the plate spans the
         * art plus 4 texels each side and the padded sheet ends at the anchor. */
        SAT_PANIC_IF_ERROR(t3_original_hud_plate(t3_original_hud_x(350-NAME_WIDTH(1)),27,NAME_PLATE(1)));
        SAT_PANIC_IF_ERROR(t3_original_hud_name(1,t3_original_hud_x(354-NAME_PADDED(1)),23,NAME_PADDED(1)*7/8));

    }
#else
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "TIME ", (game->timer + 59u) / 60u, 125, 35));
#endif
#if !defined(T3_ORIGINAL_HUD)
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "WINS ", game->wins[0], 8, 47));
#endif
    /* One-based render submission serial, independent of logic ticks and VBlanks. */
#if !defined(T3_RENDER_BENCH_HIDE_STATUS) && !defined(T3_HIDE_FRAME_COUNTER)
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "FRAME ", g_render_submissions + 1u, 112, HUD_FRAME_Y));
#endif
#if defined(T3_CPU_DIAGNOSTICS)
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"MCCR ",g_t3_boot_cache[0],HUD_MASTER_CACHE_X,HUD_CPU_Y));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"SCCR ",g_t3_boot_slave_verified?(int32_t)g_t3_boot_cache[1]:-1,
        HUD_SLAVE_CACHE_X,HUD_CPU_Y));
#endif
#if !defined(T3_ORIGINAL_HUD)
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "WINS ", game->wins[1], 248, 47));
#endif
#if defined(T3_REPLAY_INPUT_TAPE)
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"RECORDED INPUT DEMO",W/2,61));
#endif
#if defined(T3_REFERENCE_REPLAY)
    SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"PS1 REFERENCE REPLAY",W/2,61));
#endif
#if defined(T3_SLAVE_SIMULATION)
    const int replay=g_image_round[2];
    const int round_active=g_image_round[0],round_state=g_image_round[1];
    const int intro_frame=g_image_round[3],round_number=g_image_round[4],final_round=g_image_round[5];
#if defined(T3_ORIGINAL_HUD)
    const int round_result=g_image_round[6],human_mask=g_image_round[7],replay_request=g_image_round[8];
    const int frame_counter=g_image_round[9],max_rounds=g_image_round[10],replay_entry=g_image_round[11];
    const int ball_round=g_image_round[12];
#endif
#else
    const int replay=t3_move_probe_round_value(4);
    const int round_active=t3_move_probe_round_value(0),round_state=t3_move_probe_round_value(1);
    const int intro_frame=t3_move_probe_round_value(11),round_number=t3_move_probe_round_value(10);
    const int final_round=t3_move_probe_round_value(12);
#if defined(T3_ORIGINAL_HUD)
    const int round_result=t3_move_probe_round_value(13),human_mask=t3_move_probe_round_value(14);
    const int replay_request=t3_move_probe_round_value(15),frame_counter=t3_move_probe_round_value(16);
    const int max_rounds=t3_move_probe_round_value(17),replay_entry=t3_move_probe_round_value(18);
    const int ball_round=t3_move_probe_round_value(19);
#endif
#endif
#if !defined(T3_ORIGINAL_HUD)
    if(replay>=1 && replay<=4)
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"REPLAY",W/2,85));
    else if(round_active && round_state==0) {
        /* hud.md: the round name from the intro's start, READY? from frame 106 (46 after round 1). */
        if(intro_frame<(round_number==1?106:46)) {
            if(g_run_mode==T3_RUN_SURVIVAL)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"SURVIVAL BATTLE",W/2,70));
            else if(final_round)SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"FINAL ROUND",W/2,70));
            else SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"ROUND ",(uint32_t)round_number,W/2-36,70));
        } else SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"READY?",W/2,85));
    } else if(round_active && round_state==1 && round_number==1 && intro_frame<45 && !game->round_done) {
        /* Round 1 starts in the fight itself (psx_match.c); announce it as it begins. */
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,"FIGHT!",W/2,70));
    } else if (game->match_done || game->round_done) {
        /* hud.md: K.O. / DOUBLE K.O. / TIME UP, then the winner. */
        const int down0=game->fighters[0].health<=0,down1=game->fighters[1].health<=0;
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
            down0&&down1?"DOUBLE K.O.":down0||down1?"K.O.":"TIME UP",W/2,70));
        SAT_PANIC_IF_ERROR(sat_hud_text_centered(&g_hud,
            game->match_done?(game->winner<0?"MATCH DRAW":game->winner==0?"PLAYER 1 WINS!":"PLAYER 2 WINS!"):
            (game->winner<0?"DRAW":game->winner==0?"PLAYER 1 ROUND":"PLAYER 2 ROUND"),W/2,90));
    }
#else
    (void)replay;(void)final_round;
    const t3_psx_hud_messages_t facts={.state=round_state,.frame=intro_frame,
        .played=round_number,.max_rounds=max_rounds,.result=round_result,
        .replay_request=replay_request,.human_mask=human_mask,.winner=game->winner,
        .frame_counter=(uint32_t)frame_counter,.replay_mode=replay_entry,.practice=g_practice,
        .ball_wait=(uint8_t)(ball_round&1),
        .survival=g_run_mode==T3_RUN_SURVIVAL,
        .team=(uint8_t)((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM),
#if defined(T3_FIGHTER_PACKS)
        .winner_name=t3_fighter_pack(game->winner==0?0u:1u)->name};
#else
        .winner_name=game->winner==0?"PAUL":"LAW"};
#endif
    t3_psx_hud_message_t messages[2];
    const unsigned count=t3_psx_hud_messages(&facts,messages);
    for(unsigned i=0;i<count;++i)
        SAT_PANIC_IF_ERROR(t3_original_hud_text(messages[i].text,messages[i].colour,
            messages[i].font,messages[i].x,messages[i].y));
#endif
    /* The original has no control hints; each glyph is a VDP1 command the
     * Master writes, so show them only while a round is introduced. */
    if(!round_active || round_state==0) {
#if !defined(T3_ORIGINAL_HUD)
        SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud, t3_move_probe_combat()?"X HIGH  DF+X MID  D+A LOW":t3_move_probe_owned()?
            "X/Y PUNCH  A/B KICK":"X/Y PUNCH  A/B KICK  L GUARD", 40, 196));
        SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud, t3_move_probe_owned()?
            "D-PAD MOVE/GUARD START RESET":"D-PAD MOVE/STEP  START RESET", 40, 208));
#endif
    }
#if defined(T3_ORIGINAL_HUD) && defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
    /* FUN_800502D8's CONTINUE? n (colour 9, font 2, at 63, 200) and GAME OVER (colour 1, at 85, 200). */
    if(g_continue_left) {
        char line[]="CONTINUE? 9";
        line[10]=(char)('0'+t3_continue_digit(g_continue_left));
        SAT_PANIC_IF_ERROR(t3_original_hud_text(line,9u,2u,63,200));
    } else if(g_game_over_left) {
        SAT_PANIC_IF_ERROR(t3_original_hud_text("GAME OVER",1u,2u,85,200));
    } else if(g_challenger_left && (g_challenger_left&24u)) {
        /* The original's colour 7 is not among the extracted message colours; colour 8 stands in. */
        SAT_PANIC_IF_ERROR(t3_original_hud_text("A NEW CHALLENGER",8u,2u,8,288));
        SAT_PANIC_IF_ERROR(t3_original_hud_text("ENTERS!!",8u,2u,8,330));
    }
#endif
}

static void prepare_scene(void) {
    T3_PERF_START(pose_publication_started);
    t3_move_probe_present();
    T3_PERF_ADD(placement,pose_publication_started);
    T3_PERF_START(camera_started);
#if defined(T3_PSX_CAMERA)
    /* The original fight camera, view_proj included. */
    SAT_PANIC_IF_ERROR(t3_move_probe_camera(&g_camera));
#else
    sat_fx16_t center = from_q8((g_game.fighters[0].x + g_game.fighters[1].x) / 2);
#if defined(T3_CLOSE_CAMERA)
    sat_fx16_t separation=from_q8(g_game.fighters[0].x-g_game.fighters[1].x);
    if(separation<0)separation=-separation;
    /* FOV 45 and a world-space margin leave room for limbs at both edges.
     * Change camera distance, never the authored model or contact scale. */
    sat_fx16_t distance=separation+Q(260);
    if(distance<Q(560))distance=Q(560);
    /* A fallen fighter extends across the floor towards the camera. Leave
     * room for that pose and the winner without putting the body under HUD. */
    if(g_game.round_done && distance<FX(7))distance=FX(7);
    g_camera.eye=vec(center,Q(200),-distance);
    g_camera.target=vec(center,g_game.round_done?Q(120):Q(150),0);
#else
    g_camera.eye = vec(center, Q(390), -FX(9));
    g_camera.target = vec(center, FX(1), 0);
#endif
    SAT_PANIC_IF_ERROR(sat_camera3d_update(&g_camera));
#endif
#if defined(T3_PARTICLE_GATED_PROJECTION) && defined(T3_STAGE_ORIGINAL_VERTICAL_PROBE)
    /* Images without an effect draw the fighters through the SDK, images with
     * one through the original projection, and the stage is mapped to the
     * original's vertical viewport (rows 20..468 of the picture onto the 224
     * rows, picture centre on row 110). The SDK fighters get the same mapping
     * here, in clip space: y' = 15/14 y + w/56. The stage keeps reading the
     * unadjusted g_camera and applies its own correction. */
    static sat_camera3d_t scene_camera;
    scene_camera=g_camera;
    for(unsigned j=0;j<4;++j) {
        /* The same quotients as C's int64 division, on the on-chip divider. */
        scene_camera.view_proj.m[4+j]=(sat_fx16_t)(t3_div64_32((int64_t)g_camera.view_proj.m[4+j]*15,14)+
            t3_div64_32((int64_t)T3_VIEWPORT_SIGN*g_camera.view_proj.m[12+j],112));
        /* The original's GTE centre is x=167, not 160. */
        scene_camera.view_proj.m[j]=(sat_fx16_t)((int64_t)g_camera.view_proj.m[j]+
            t3_div64_32((int64_t)T3_VIEWPORT_DX*g_camera.view_proj.m[12+j],160));
    }
    SAT_PANIC_IF_ERROR(sat_scene_begin(&g_scene, &scene_camera, Q(25), W, H, HUD_COMMANDS+(g_show_profiler?REPORT_COMMANDS:0)));
#else
    SAT_PANIC_IF_ERROR(sat_scene_begin(&g_scene, &g_camera, Q(25), W, H, HUD_COMMANDS+(g_show_profiler?REPORT_COMMANDS:0)));
#endif
#if defined(T3_NATIVE_COMMANDS)
    SAT_PANIC_IF_ERROR(sat_vdp1_command_batch_reserve(FACE_CAP,&g_native_commands));
    SAT_PANIC_IF_ERROR(sat_scene3d_faces_bind_native_commands(&g_scene.faces,&g_native_commands));
#endif
    T3_PERF_ADD(camera,camera_started);
    if(T3_PERF_MODE!=1) {
        T3_PERF_START(stage_started);
        floor_tiles();
        T3_POSE_HELP();
        T3_PERF_ADD(stage,stage_started);
        SAT_PANIC_IF_ERROR(t3_characters_render(&g_scene, &g_game));
        T3_POSE_HELP();
        T3_PERF_START(stage_late_started);
        stage_prepare();
        T3_PERF_ADD(stage,stage_late_started);
    }
}

/* The most cold (clipping-fallback) scene records one frame has used:
 * clipped faces and emitted fallbacks, for sizing the cold store. */
volatile uint16_t g_t3_cold_peak[2] __attribute__((section(".wram_l")));

static void flush_scene(void) {
    T3_PERF_START(flush_started);
#if defined(T3_TRUSTED_SCENE_FLUSH)
    /* Both actors' textures and materials are uploaded once and the binding
     * is immutable after t3_characters_init, so the flush census revalidated
     * residency that cannot change: one 24-byte record per face every image.
     * The stage and shadows submit resident RGB faces, and the HUD is drawn
     * outside the scene. */
    SAT_PANIC_IF_ERROR(sat_scene_flush_trusted(&g_scene));
#else
    SAT_PANIC_IF_ERROR(sat_scene_flush(&g_scene));
#endif
    if(g_scene.faces.clipped_faces>g_t3_cold_peak[0])g_t3_cold_peak[0]=g_scene.faces.clipped_faces;
    if(g_scene.faces.fallback_faces>g_t3_cold_peak[1])g_t3_cold_peak[1]=g_scene.faces.fallback_faces;
#if defined(T3_NATIVE_WAIT_PROBE)
    sat_scene3d_profile_t scene_profile={0};
    if(sat_scene3d_profile_get(&scene_profile)==SAT_OK) {
        g_t3_native_painter_ticks=scene_profile.painter_ticks;
        g_t3_native_emit_ticks=scene_profile.emission_ticks;
        g_t3_painter_sum+=scene_profile.painter_ticks;
        g_t3_emit_sum+=scene_profile.emission_ticks;
        ++g_t3_flush_samples;
    }
#endif
#if defined(T3_NATIVE_COMMANDS)
    ++g_t3_native_command_frames;
    g_t3_cached_stage_faces=g_scene.replayed_items;
#endif
    T3_PERF_ADD(flush,flush_started);
}

#if defined(T3_OVERLAY_RESERVATION_SELFTEST)
/* One diagnostic frame deliberately fills the remaining world quota. These
 * single-dot commands are submitted once; following frames use normal HUD. */
volatile uint32_t g_t3_overlay_reservation_selftest[5];
static sat_result_t overlay_reservation_selftest(void) {
    sat_vdp1_command_stats_t before,after;
    sat_result_t st=sat_vdp1_command_stats(&before);
    if(st!=SAT_OK)return st;
    if(before.overlay_pass || !before.overlay_reserved)return SAT_ERR_VERSION;
    unsigned filled=0;
    while((st=sat_draw_rect_screen(0,0,1,1,0x8000u))==SAT_OK)++filled;
    if(st!=SAT_ERR_CAPACITY)return st;
    if((st=sat_vdp1_command_stats(&after))!=SAT_OK)return st;
    if(after.used!=before.used+filled || after.overlay_reserved!=before.overlay_reserved)return SAT_ERR_VERSION;
    if((st=sat_vdp1_overlay_begin())!=SAT_OK)return st;
    if((st=sat_draw_rect_screen(0,0,1,1,0x8000u))!=SAT_OK)return st;
    if((st=sat_vdp1_command_stats(&after))!=SAT_OK)return st;
    if(!after.overlay_pass || after.used!=before.used+filled+1u)return SAT_ERR_VERSION;
    g_t3_overlay_reservation_selftest[1]=filled;
    g_t3_overlay_reservation_selftest[2]=before.overlay_reserved;
    g_t3_overlay_reservation_selftest[3]=after.used;
    g_t3_overlay_reservation_selftest[4]=after.capacity;
    g_t3_overlay_reservation_selftest[0]=1;
    return SAT_OK;
}
#endif


#if defined(T3_BENCH)
/* Called once per image after the diagnostics: opens the window, counts its images, closes it. */
static void bench_update(void) {
    if(!g_demo)return;
    if(g_bench_state==0u) {
        g_show_profiler=0;   /* measured without the report */
        if(g_game.total_ticks<BENCH_FROM)return;
        g_bench_state=1u;
        g_bench_field=sat_field_count();
        g_bench_tick=g_game.total_ticks;
        g_bench_drop=g_tick_clock.discarded_fields;
        g_bench_images=0;
        SAT_PANIC_IF_ERROR(t3_bench_probe_start());   /* the samplers run through the window */
        t3_bench_kernels_gate(1);
        return;
    }
    if(g_bench_state!=1u)return;
    ++g_bench_images;
    if(!g_bench_zoomed && g_game.total_ticks-g_bench_tick>=BENCH_ZOOM_AFTER) {
        t3_bench_probe_zoom();
        g_bench_zoomed=1u;
    }
    if(g_game.total_ticks<BENCH_TO && !g_game.match_done)return;
    g_bench_fields=sat_field_count()-g_bench_field;
    g_bench_ticks=g_game.total_ticks-g_bench_tick;
    g_bench_drops=g_tick_clock.discarded_fields-g_bench_drop;
    g_bench_hz=sat_video_refresh_hz();
    t3_bench_kernels_gate(0);
    SAT_PANIC_IF_ERROR(t3_bench_probe_finish());   /* samplers off, then the memory costs */
    SAT_PANIC_IF_ERROR(t3_bench_insn_run());       /* then what each instruction costs, on both CPUs */
    g_bench_state=2u;
    g_show_profiler=1u;   /* the page: draw_profiler */
}

static void draw_bench(void) {
    enum { X=40,Y=28,ROW=14,PAGES=1+T3_BENCH_PROBE_PAGES+T3_BENCH_KERNEL_PAGES+T3_BENCH_INSN_PAGES };
    /* The summary, then the probes' pages, 8 s each, in turn. */
    const unsigned page=(sat_field_count()/BENCH_PAGE_FIELDS)%PAGES;
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"PAGINA ",page+1u,200,212));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"DE ",PAGES,272,212));
#if defined(T3_BENCH_KERNELS)
    if(page==1u+T3_BENCH_PROBE_PAGES) {
        /* Slave FRT ticks per call, x10: the same units in Ymir, so the two compare directly. */
        static const char* const label[T3_KERNELS][T3_KERNEL_WAYS]={
            {"POSE NAT ","POSE WARM ","POSE COLD "},{"COMP NAT ","COMP WARM ","COMP COLD "}};
        uint32_t sum[T3_KERNELS][T3_KERNEL_WAYS],n;
        t3_bench_kernels_totals(sum,&n);
        SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,"KERNELS FRT x10",X,Y));
        unsigned row=2u;
        for(unsigned k=0;k<T3_KERNELS;++k)
            for(unsigned w=0;w<T3_KERNEL_WAYS;++w,++row)
                SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,label[k][w],n?(sum[k][w]*10u+n/2u)/n:0u,X,Y+ROW*(int)row));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"N ",n,X,Y+ROW*(int)(row+1u)));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"FRT HZ ",sat_time_frequency_hz(),X,Y+ROW*(int)(row+2u)));
        return;
    }
#endif
    if(T3_BENCH_INSN_PAGES && page==PAGES-1u) {
        SAT_PANIC_IF_ERROR(t3_bench_insn_draw(&g_hud));
        return;
    }
    if(page) {
        SAT_PANIC_IF_ERROR(t3_bench_probe_draw(&g_hud,page-1u));
        return;
    }
    const uint32_t fields=g_bench_fields?g_bench_fields:1u;
    const struct {const char* label;uint32_t value;} rows[]={
        {"IMG PER S x10 ",(g_bench_images*g_bench_hz*10u+fields/2u)/fields},
        {"SPEED PCT ",(g_bench_ticks*g_bench_hz*100u+fields*30u)/(fields*60u)},
        {"DROP PER MIN ",(g_bench_drops*g_bench_hz*60u+fields/2u)/fields},
        {"IMAGES ",g_bench_images},{"FIELDS ",g_bench_fields},{"TICKS ",g_bench_ticks},
        {"DROPS ",g_bench_drops},{"HZ ",g_bench_hz},
        {"SLV ",g_t3_boot_slave_verified}};
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,"BENCH " T3_BENCH,X,Y));
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,T3_VERSION,X+176,Y));
    for(unsigned i=0;i<sizeof rows/sizeof rows[0];++i)
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,rows[i].label,rows[i].value,X,Y+ROW*(int)(i+2u)));
    SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,PAGES>1?"FOTOGRAFE TODAS AS PAGINAS":"FOTOGRAFE ESTA PAGINA",X,Y+ROW*12+4));
}
#endif

static void draw_profiler(void) {
#if defined(T3_BENCH)
    if(g_bench_state==2u) {
        draw_bench();
        return;
    }
#endif
    /* Last completed diagnostic snapshot, never partial current-frame data. */
#if defined(T3_FRAME_TIMELINE)
    /* Pages 1 and 2 (6 s each, in turn with the report): docs/FRAME_TIMELINE_CONSOLE.md. */
    if(t3_tl_page()) {
        SAT_PANIC_IF_ERROR(t3_tl_draw(&g_hud));
        return;
    }
#endif
#if defined(T3_RATE_METER)
    /* The frame-rate report: docs/REAL_HARDWARE.md says how to read each value. */
    {
        typedef struct {const char* label;uint32_t value;} row_t;
        enum { LEFT_X=4,RIGHT_X=176,FIRST_Y=66,ROW=12 };
        const row_t left[]={
            {"LOOP x10 ",g_rate_x10},{"TICK x10 ",g_tick_rate_x10},{"DROP ",g_t3_diagnostics.discarded_fields},
            {"PACE ",g_pace},{"CPU ",g_meter_view[VIEW_CPU]},{"SLAVE ",g_meter_view[VIEW_JOIN]},
            {"END ",g_meter_view[VIEW_END]},{"TOP ",g_meter_view[VIEW_TOP]},{"VDP1 x10 ",g_meter_view[VIEW_LATENCY]},
            {"LATE ",g_meter_view[VIEW_LATE]},{"FACES ",g_t3_diagnostics.faces_flushed},
            {"CMD ",g_t3_diagnostics.commands_used}};
        const row_t right[]={
            {"F2 ",g_meter_view[VIEW_HOLD+2]},{"F3 ",g_meter_view[VIEW_HOLD+3]},
            {"F4 ",g_meter_view[VIEW_HOLD+4]},{"F5+ ",g_meter_view[VIEW_HOLD+5]},
            {"SLV ",g_t3_boot_slave_verified},{"MCCR ",sat_sh2_cache_control()},
            {"SCCR ",g_meter_view[VIEW_SLAVE_CCR]},{"S TICK ",g_meter_view[VIEW_SLAVE_TICK]},
            {"S PREP ",g_meter_view[VIEW_SLAVE_PREP]},{"S STG ",g_meter_view[VIEW_SLAVE_STAGE]},
            {"M TICK ",g_meter_view[VIEW_MASTER_TICK]}};
        for(unsigned i=0;i<sizeof left/sizeof left[0];++i)
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,left[i].label,left[i].value,LEFT_X,FIRST_Y+ROW*(int)i));
        for(unsigned i=0;i<sizeof right/sizeof right[0];++i)
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,right[i].label,right[i].value,RIGHT_X,FIRST_Y+ROW*(int)i));
#if defined(T3_PACE_CYCLE)
        static const char* const names[4]={"","MODO LIVRE","MODO 30 FIXO","MODO 20 FIXO"};
        SAT_PANIC_IF_ERROR(sat_hud_text(&g_hud,names[g_pace&3u],RIGHT_X,FIRST_Y+ROW*11));
#endif
    }
    return;
#endif
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "LOOP x10 ", g_rate_x10, 4, 66));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "VDP1 CMD ", g_t3_diagnostics.commands_used, 4, 78));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "SCENE FACES ", g_t3_diagnostics.faces_flushed, 4, 90));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "FRAME MS ", g_t3_diagnostics.frame_work_ms, 4, 102));
#if defined(T3_NATIVE_WAIT_PROBE)
    {
        static const char* const names[6]={"PRE ","PREP ","FLSH ","HUD ","JOIN ","POST "};
        for(unsigned k=0;k<2;++k) {
            const uint32_t n=g_t3_by_ticks_n[k]?g_t3_by_ticks_n[k]:1u;
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,k?"N3 ":"N2 ",g_t3_by_ticks_n[k],k?248:176,66));
            for(unsigned j=0;j<6;++j)
                SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,names[j],g_t3_by_ticks[k][j]/n,
                    k?248:176,78+12*j));
        }
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"H<7000 ",g_t3_hist[0],176,150));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"H<7465 ",g_t3_hist[1],176,162));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"H<8500 ",g_t3_hist[2],176,174));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"H>8500 ",g_t3_hist[3],176,186));
    }
#endif
#if defined(T3_NATIVE_PHASE_PROBE)
    const t3_character_phase_profile_t* phase=t3_characters_phase_profile();
    if(phase) {
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P1 SKIN ",phase->skin[0],176,66));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P1 PLACE ",phase->placement[0],176,78));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P1 GEOM ",phase->geometry[0],176,90));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P2 SKIN ",phase->skin[1],176,102));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P2 PLACE ",phase->placement[1],176,114));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P2 GEOM ",phase->geometry[1],176,126));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"SETUP ",phase->setup,176,138));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"DISPATCH ",phase->dispatch,176,150));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"MERGE ",phase->merge,176,162));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"FALLBACK ",g_scene.faces.fallback_faces,176,174));
#if defined(SAT_SCENE3D_INSTANCE_PROFILE_AVAILABLE)
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P1 PROJ ",phase->projection[0],4,138));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P1 FACE ",phase->face_prep[0],4,150));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P2 PROJ ",phase->projection[1],4,162));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"P2 FACE ",phase->face_prep[1],4,174));
#endif
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"CLIPPED ",g_scene.faces.clipped_faces,4,186));
    }
#endif
    if (t3_move_probe_active()) {
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "PSX SLOT 1", t3_move_probe_slot(0), 4, 114));
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud, "PSX SLOT 2", t3_move_probe_slot(1), 4, 126));
    }
#if defined(T3_FIGHTER_PACKS)
    /* The hardware report: docs/REAL_HARDWARE.md says how to read each value. */
    {
        enum { RIGHT_X=176,RIGHT_Y=66,LEFT_Y=138,ROW=12 };
        const int cdda=g_cdda_result<0?-(int)g_cdda_result:(int)g_cdda_result;
        const int status=g_cd_status_result<0?-(int)g_cd_status_result:(int)g_cd_status_result;
        const struct {const char* label;uint32_t value;} right[]={
            {"TICK ",g_tick_rate_x10},{"DROP ",g_t3_diagnostics.discarded_fields},
            {"ELAP ",g_t3_diagnostics.elapsed_fields_last},{"IRQ ",(uint32_t)sat_irq_active()},
            {"VBI ",sat_irq_count(SAT_IRQ_VBLANK_IN)},{"IFB ",sat_irq_fallbacks()},
            {"HZ ",sat_video_refresh_hz()},{"PAL ",sat_video_is_pal()},
            {"MCCR ",sat_sh2_cache_control_at_start(0)},
            {"SCCR ",g_t3_boot_slave_verified?sat_sh2_cache_control_at_start(1):999u},
            {"SLV ",g_t3_boot_slave_verified},{"END MS ",g_end_frame_avg_ms}};
        typedef struct {const char* label;uint32_t value;} row_t;
        const row_t cd_rows[]={
            {"MUSIC ",(uint32_t)!g_music_off},{"CD PLAY ",(uint32_t)cdda},{"CD CMD ",(uint32_t)status},
            {"CD ST ",g_cd_status.state},{"CD TRK ",g_cd_status.track},
            {"CD FAD ",g_cd_status.fad}};
        const row_t* left=cd_rows;
        unsigned left_rows=sizeof(cd_rows)/sizeof(cd_rows[0]);
#if defined(T3_ADX_MUSIC)
        /* The stream owns the CD Block, which is then not asked for its status: its own counters instead. */
        const row_t adx_rows[]={
            {"MUSIC ",(uint32_t)!g_music_off},{"ADX UND ",g_t3_adx_music.underruns},
            {"ADX MIN ",g_t3_adx_music.min_fill},{"ADX SEC ",g_t3_adx_music.consumed/IMA_SAMPLE_RATE},
            {"ADX STEP ",g_t3_adx_music.step}};
        if(g_adx_on) {
            left=adx_rows;
            left_rows=sizeof(adx_rows)/sizeof(adx_rows[0]);
        }
#endif
        for(unsigned i=0;i<sizeof(right)/sizeof(right[0]);++i)
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,right[i].label,right[i].value,RIGHT_X,RIGHT_Y+ROW*(int)i));
        for(unsigned i=0;i<left_rows;++i)
            SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,left[i].label,left[i].value,4,LEFT_Y+ROW*(int)i));
    }
#endif
#if defined(T3_STAGE_HUD)
    enum { COLUMN_X=176,FIRST_Y=66,ROW_HEIGHT=12 };
    t3_perf_sample_t completed={0};
    if(g_t3_perf.count) {
        const uint32_t at=(g_t3_perf.cursor+T3_PERF_CAPACITY-1u)%T3_PERF_CAPACITY;
        completed=g_t3_perf.samples[at];
    }
    const char* const labels[]={"SIM ","SKEL ","SKIN ","PLACE ","GEOM ","FLUSH ","PRES ","WORK ","TICKS "};
    const uint32_t values[]={completed.simulation,completed.skeleton,completed.skin,
        completed.placement,completed.geometry,completed.flush,completed.present,completed.work,completed.ticks};
    for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);++i)
        SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,labels[i],values[i],COLUMN_X,FIRST_Y+ROW_HEIGHT*i));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"CAM ",completed.camera,4,FIRST_Y+ROW_HEIGHT*6));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"FLOOR ",completed.stage,4,FIRST_Y+ROW_HEIGHT*7));
    SAT_PANIC_IF_ERROR(sat_hud_value(&g_hud,"DIAG ",completed.diagnostics,4,FIRST_Y+ROW_HEIGHT*8));
#endif
}

static void publish_diagnostics(uint32_t work_started_ms, uint32_t tick_count,
                                const sat_pad_state_t pads[2]) {
    sat_scene_stats_t scene = {0};
    sat_vdp1_command_stats_t commands = {0};
    sat_vdp1_frame_stats_t pacing = {0};
    uint32_t now = sat_field_count();
    uint32_t span = now - g_rate_sample_vblank;
    ++g_t3_diagnostics.snapshot_epoch;
    g_t3_diagnostics.elapsed_fields_last=g_tick_clock.elapsed_last;
    g_t3_diagnostics.observed_fields=g_tick_clock.observed_fields;
    g_t3_diagnostics.discarded_fields=g_tick_clock.discarded_fields;
    g_t3_diagnostics.scheduled_ticks=g_tick_clock.scheduled_ticks;
    uint32_t pose_cache[4];
    t3_move_probe_pose_cache_stats(pose_cache);
    for(unsigned i=0;i<4;++i)g_t3_diagnostics.local_pose_cache[i]=pose_cache[i];
    SAT_PANIC_IF_ERROR(sat_scene_stats(&g_scene, &scene));
    SAT_PANIC_IF_ERROR(sat_vdp1_command_stats(&commands));
    SAT_PANIC_IF_ERROR(sat_vdp1_frame_stats(&pacing));

    ++g_rate_sample_frames;
    g_end_frame_sum_ms+=g_end_frame_ms;
    if (span >= sat_video_refresh_hz()) {
        /* Work-loop throughput, NOT a count of actual presented frames. */
        g_rate_x10 = (g_rate_sample_frames * sat_video_refresh_hz() * 10u + span/2u) / span;
        /* A match reset restarts the tick count: that sample reads zero. */
        const uint32_t sample_ticks=g_game.total_ticks>=g_rate_sample_ticks?g_game.total_ticks-g_rate_sample_ticks:0u;
        g_tick_rate_x10=(sample_ticks*sat_video_refresh_hz()*10u+span/2u)/span;
        g_rate_sample_ticks=g_game.total_ticks;
        g_end_frame_avg_ms=g_end_frame_sum_ms/g_rate_sample_frames;
#if defined(T3_RATE_METER)
        meter_snapshot(pacing.late_swaps);
#endif
        g_end_frame_sum_ms=0;
        /* Only while the report shows: normal play sends the CD Block nothing. */
        if(g_show_profiler
#if defined(T3_ADX_MUSIC)
           && !g_adx_on
#endif
          )g_cd_status_result=t3_stage_cdda_status(&g_cd_status);
        g_rate_sample_vblank = now;
        g_rate_sample_frames = 0;
    }

    g_t3_diagnostics.vblanks = now;
    g_t3_diagnostics.sim_ticks = g_game.total_ticks;
    g_t3_diagnostics.sim_steps_last_frame = tick_count;
    g_t3_diagnostics.loop_rate_x10 = g_rate_x10;
    g_t3_diagnostics.frame_work_ms = sat_time_ms() - work_started_ms;
    g_t3_diagnostics.faces_submitted = scene.submitted_faces;
    g_t3_diagnostics.faces_flushed = scene.flushed_faces;
    g_t3_diagnostics.faces_culled = scene.culled_faces;
    g_t3_diagnostics.faces_rejected = scene.rejected_faces;
    g_t3_diagnostics.faces_skipped = scene.skipped_faces;
    g_t3_diagnostics.commands_used = commands.used;
    if (commands.used > g_t3_vdp1_peak[0]) g_t3_vdp1_peak[0] = commands.used;
    if (scene.flushed_faces > g_t3_vdp1_peak[1]) g_t3_vdp1_peak[1] = scene.flushed_faces;
    g_t3_diagnostics.commands_capacity = commands.capacity;
    g_t3_diagnostics.late_swaps = pacing.late_swaps;
    g_t3_diagnostics.draw_waits = pacing.draw_waits;
    g_t3_diagnostics.draw_timeouts = pacing.draw_timeouts;
    g_t3_diagnostics.first_error = (int32_t)scene.result;
    for (unsigned i = 0; i < 2u; ++i) {
        const t3_fighter_t* f = &g_game.fighters[i];
        g_t3_diagnostics.pad_connected[i] = pads[i].connected;
        g_t3_diagnostics.pad_held[i] = pads[i].held;
        g_t3_diagnostics.pad_pressed[i] = pads[i].pressed;
        g_t3_diagnostics.fighter_x[i] = f->x;
        g_t3_diagnostics.fighter_z[i] = f->z;
        g_t3_diagnostics.health[i] = f->health;
        g_t3_diagnostics.attack[i] = f->attack;
        g_t3_diagnostics.attack_age[i] = f->attack_age;
        g_t3_diagnostics.guarding[i] = f->guarding;
        g_t3_diagnostics.crouching[i] = f->crouching;
        g_t3_diagnostics.stun[i] = f->stun;
        g_t3_diagnostics.wins[i] = g_game.wins[i];
    }
    g_t3_diagnostics.round = g_game.round;
    g_t3_diagnostics.round_done = g_game.round_done;
    g_t3_diagnostics.match_done = g_game.match_done;
    g_t3_diagnostics.winner = g_game.winner;
    g_t3_diagnostics.timer = g_game.timer;
    g_t3_diagnostics.hits = g_game.hits;
    g_t3_diagnostics.blocks = g_game.blocks;
    g_t3_diagnostics.psx_logic_active = t3_move_probe_active();
    g_t3_diagnostics.psx_move_slot[0] = t3_move_probe_slot(0);
    g_t3_diagnostics.psx_move_slot[1] = t3_move_probe_slot(1);
    g_t3_diagnostics.psx_move_frame[0] = t3_move_probe_frame(0);
    g_t3_diagnostics.psx_move_frame[1] = t3_move_probe_frame(1);
    g_t3_diagnostics.psx_attack_word[0] = t3_move_probe_attack_word(0);
    g_t3_diagnostics.psx_attack_word[1] = t3_move_probe_attack_word(1);
    g_t3_diagnostics.psx_transitions[0] = t3_move_probe_transitions(0);
    g_t3_diagnostics.psx_transitions[1] = t3_move_probe_transitions(1);
    g_t3_diagnostics.psx_attack_segments[0] = t3_move_probe_segments(0);
    g_t3_diagnostics.psx_attack_segments[1] = t3_move_probe_segments(1);
    g_t3_diagnostics.psx_event_status[0] = t3_move_probe_event_status(0);
    g_t3_diagnostics.psx_event_status[1] = t3_move_probe_event_status(1);
    g_t3_diagnostics.psx_extra_kind[0] = t3_move_probe_extra_kind(0);
    g_t3_diagnostics.psx_extra_kind[1] = t3_move_probe_extra_kind(1);
    g_t3_diagnostics.psx_extra_damage[0] = t3_move_probe_extra_damage(0);
    g_t3_diagnostics.psx_extra_damage[1] = t3_move_probe_extra_damage(1);
    g_t3_diagnostics.psx_events_fired[0] = t3_move_probe_event_fired(0);
    g_t3_diagnostics.psx_events_fired[1] = t3_move_probe_event_fired(1);
    g_t3_diagnostics.psx_attack_decode_errors[0] = t3_move_probe_decode_errors(0);
    g_t3_diagnostics.psx_attack_decode_errors[1] = t3_move_probe_decode_errors(1);
    g_t3_diagnostics.psx_pose_status[0] = t3_move_probe_pose_status(0);
    g_t3_diagnostics.psx_pose_status[1] = t3_move_probe_pose_status(1);
    g_t3_diagnostics.psx_pose_frames[0] = t3_move_probe_pose_frames(0);
    g_t3_diagnostics.psx_pose_frames[1] = t3_move_probe_pose_frames(1);
    g_t3_diagnostics.psx_motion_root[0][0] = t3_move_probe_root_pose(0,0);
    g_t3_diagnostics.psx_motion_root[0][1] = t3_move_probe_root_pose(0,1);
    g_t3_diagnostics.psx_motion_root[0][2] = t3_move_probe_root_pose(0,2);
    g_t3_diagnostics.psx_motion_root[1][0] = t3_move_probe_root_pose(1,0);
    g_t3_diagnostics.psx_motion_root[1][1] = t3_move_probe_root_pose(1,1);
    g_t3_diagnostics.psx_motion_root[1][2] = t3_move_probe_root_pose(1,2);
    g_t3_diagnostics.psx_fk_valid_slots[0] = t3_move_probe_fk_mask(0);
    g_t3_diagnostics.psx_fk_valid_slots[1] = t3_move_probe_fk_mask(1);
    g_t3_diagnostics.psx_fk_valid_model_parts[0] = t3_move_probe_fk_parts(0);
    g_t3_diagnostics.psx_fk_valid_model_parts[1] = t3_move_probe_fk_parts(1);
    g_t3_diagnostics.psx_ik_valid_slots[0] = t3_move_probe_ik_mask(0);
    g_t3_diagnostics.psx_ik_valid_slots[1] = t3_move_probe_ik_mask(1);
    g_t3_diagnostics.psx_skin_preview_applied[0] = t3_characters_skin_preview_applied(0);
    g_t3_diagnostics.psx_skin_preview_applied[1] = t3_characters_skin_preview_applied(1);
    g_t3_diagnostics.psx_hurt_zones_ready[0] = t3_move_probe_hurt_ready(0);
    g_t3_diagnostics.psx_hurt_zones_ready[1] = t3_move_probe_hurt_ready(1);
    g_t3_diagnostics.psx_hurt_head_local_y[0] = t3_move_probe_hurt_head_y(0);
    g_t3_diagnostics.psx_hurt_head_local_y[1] = t3_move_probe_hurt_head_y(1);
    g_t3_diagnostics.psx_fk_root_xx[0] = t3_move_probe_fk_root_xx(0);
    g_t3_diagnostics.psx_fk_root_xx[1] = t3_move_probe_fk_root_xx(1);
    g_t3_diagnostics.model_archive_bytes=T3_ARCHIVE_BYTES;
    g_t3_diagnostics.model_texture_count=T3_TEXTURE_COUNT;
    g_t3_diagnostics.model_texture_vram_bytes=t3_characters_texture_vram_bytes();
    g_t3_diagnostics.vdp1_vram_free=sat_vdp1_vram_free_bytes();
    g_t3_diagnostics.skin_work_ms=t3_characters_skin_work_ms();
    g_t3_diagnostics.render_work_ms=g_render_work_ms;
    g_t3_diagnostics.submitted_frames=g_render_submissions;
    g_t3_diagnostics.psx_lifecycle_active=t3_move_probe_phased();
    g_t3_diagnostics.psx_owned_active=t3_move_probe_owned();
    g_t3_diagnostics.psx_body_active=t3_move_probe_owned();
    g_t3_diagnostics.psx_contact_active=t3_move_probe_owned();
    g_t3_diagnostics.psx_combat_active=t3_move_probe_combat();
    g_t3_diagnostics.psx_round_flow_active=(uint32_t)t3_move_probe_round_value(0);
    g_t3_diagnostics.psx_round_state=t3_move_probe_round_value(1);
    g_t3_diagnostics.psx_round_counter=t3_move_probe_round_value(2);
    g_t3_diagnostics.psx_round_hold=t3_move_probe_round_value(3);
    g_t3_diagnostics.psx_replay_mode=t3_move_probe_round_value(4);
    g_t3_diagnostics.psx_replay_record=t3_move_probe_round_value(5);
    g_t3_diagnostics.psx_replay_play=t3_move_probe_round_value(6);
    g_t3_diagnostics.psx_replay_mark=t3_move_probe_round_value(7);
    g_t3_diagnostics.psx_replay_recorded=(uint32_t)t3_move_probe_round_value(8);
    g_t3_diagnostics.psx_replay_epoch=(uint32_t)t3_move_probe_round_value(9);
    for(unsigned fighter=0;fighter<2u;++fighter) {
        g_t3_diagnostics.psx_registered_hits[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,16);
        g_t3_diagnostics.psx_registered_blocks[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,17);
        g_t3_diagnostics.psx_unsupported_moves[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,18);
        g_t3_diagnostics.psx_damage_last_tick[fighter]=t3_move_probe_owned_value(fighter,19);
        g_t3_diagnostics.psx_reaction_slot[fighter]=t3_move_probe_owned_value(fighter,20);
        g_t3_diagnostics.psx_reaction_transition[fighter]=t3_move_probe_owned_value(fighter,21);
        g_t3_diagnostics.psx_hit_done[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,22);
        g_t3_diagnostics.psx_guarded_last_tick[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,23);
        g_t3_diagnostics.psx_ko_collapse[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,25);
        g_t3_diagnostics.psx_geometry_status[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,11);
        g_t3_diagnostics.psx_contact_zone[fighter]=t3_move_probe_owned_value(fighter,12);
        g_t3_diagnostics.psx_hit_gate[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,13);
        g_t3_diagnostics.psx_gate_frames[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,15);
        g_t3_diagnostics.psx_contact_frames[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,14);
        g_t3_diagnostics.psx_body_contacts[fighter]=(uint32_t)t3_move_probe_owned_value(fighter,7);
        for(unsigned axis=0;axis<3u;++axis)
            g_t3_diagnostics.psx_body_push[fighter][axis]=t3_move_probe_owned_value(fighter,axis+8u);
        g_t3_diagnostics.psx_health_q16[fighter]=t3_move_probe_owned_value(fighter,0);
        for(unsigned axis=0;axis<3u;++axis) {
            g_t3_diagnostics.psx_world_root[fighter][axis]=t3_move_probe_owned_value(fighter,axis+1u);
            g_t3_diagnostics.psx_anchor[fighter][axis]=t3_move_probe_owned_value(fighter,axis+4u);
        }
        g_t3_diagnostics.psx_pending_slot[fighter]=t3_move_probe_pending_slot(fighter);
        g_t3_diagnostics.psx_root_frame[fighter]=t3_move_probe_root_frame(fighter);
        g_t3_diagnostics.psx_move_age[fighter]=t3_move_probe_move_age(fighter);
        g_t3_diagnostics.psx_freeze[fighter]=t3_move_probe_freeze(fighter);
        g_t3_diagnostics.psx_hold_frames[fighter]=t3_move_probe_hold_frames(fighter);
        g_t3_diagnostics.psx_throw_state[fighter]=(int16_t)t3_move_probe_owned_value(fighter,31);
        g_t3_diagnostics.psx_in_throw[fighter]=(uint8_t)t3_move_probe_owned_value(fighter,32);
        g_t3_diagnostics.psx_attack_pending[fighter]=(uint8_t)t3_move_probe_owned_value(fighter,33);
    }
    g_t3_diagnostics.psx_camera_throw_player=(int16_t)t3_move_probe_camera_value(0);
    g_t3_diagnostics.psx_camera_thrower=(int16_t)t3_move_probe_camera_value(1);
    g_t3_diagnostics.psx_shadow_contact_status[0] = t3_move_probe_shadow_status(0);
    g_t3_diagnostics.psx_shadow_contact_status[1] = t3_move_probe_shadow_status(1);
    g_t3_diagnostics.psx_shadow_contact_zone[0] = t3_move_probe_shadow_zone(0);
    g_t3_diagnostics.psx_shadow_contact_zone[1] = t3_move_probe_shadow_zone(1);
    g_t3_diagnostics.psx_shadow_contact_edges[0] = t3_move_probe_shadow_edges(0);
    g_t3_diagnostics.psx_shadow_contact_edges[1] = t3_move_probe_shadow_edges(1);
    g_t3_diagnostics.psx_shadow_overlap_frames[0] = t3_move_probe_shadow_frames(0);
    g_t3_diagnostics.psx_shadow_overlap_frames[1] = t3_move_probe_shadow_frames(1);
    ++g_t3_diagnostics.frame_serial;
    for(unsigned m=0;m<T3_TICK_MARKS;++m)
        if(!g_t3_diagnostics.images_at_tick_mark[m] &&
           g_t3_diagnostics.sim_ticks>=T3_TICK_MARK_STEP*(m+1u)) {
            g_t3_diagnostics.images_at_tick_mark[m]=g_t3_diagnostics.frame_serial;
            g_t3_diagnostics.fields_at_tick_mark[m]=g_t3_diagnostics.observed_fields;
        }
    ++g_t3_diagnostics.snapshot_epoch;
}

#if defined(T3_COLD_LOW_WRAM)
extern uint8_t __t3_sdk_hot_start[],__t3_sdk_hot_end[];
#endif

int main(void) {
#if defined(T3_STACK_PAINT)
    {
        /* Measurement builds: fill the free Master stack below this frame, so a RAM dump shows the
         * deepest the stack has reached (the first word from the end of .bss that is no longer the pattern). */
        extern uint8_t _bss_end[]; /* the linker's __bss_end */
        uint32_t* word=(uint32_t*)(((uintptr_t)_bss_end+3u)&~3u);
        uint32_t* below=(uint32_t*)__builtin_frame_address(0)-64;
        while(word<below)*word++=0xA5A5A5A5u;
    }
#endif
#if defined(T3_COLD_LOW_WRAM)
    /* hot_wram.ld moves SDK runtime state out of crt0's cleared ranges. */
    for(uint8_t* byte=__t3_sdk_hot_start;byte<__t3_sdk_hot_end;++byte)*byte=0;
#endif
#if defined(T3_CPU_DIAGNOSTICS)
    g_t3_boot_master_entry=sat_sh2_cache_control();
#endif
#if T3_TEST_CACHE_OFF & 1u
    test_cache_off_uncached();
#endif
    sat_video_config_t video = {W, H, SAT_VIDEO_AUTO, 0};
    sat_vec3_t eye = {0, Q(390), -FX(9)};
    sat_vec3_t target = {0, FX(1), 0};
    sat_vec3_t up = {0, SAT_FX16_ONE, 0};
    uint32_t prev_frame;
    g_t3_diagnostics=(t3_diagnostics_t){
        .magic=T3_DIAGNOSTICS_MAGIC,.version=T3_DIAGNOSTICS_VERSION};
    SAT_PANIC_IF_ERROR(sat_init(&video));
#if defined(T3_NO_SCU_DMA)
    sat_dma_set_enabled(0);   /* TEMPORARY: a console test showed SCU DMA writes landing wrong */
#endif
#if defined(T3_FRAME_ON_SUBMIT)
    SAT_PANIC_IF_ERROR(sat_vdp1_set_frame_mode(SAT_VDP1_FRAME_ON_SUBMIT));
#endif
#if defined(T3_VS_SCREEN)
    {
        /* The menu only starts this program for a fight, with the screen in VRAM. A cold boot goes
         * back to the menu from enter_fight_phase. The Ogre scene follows a fight without a VS screen. */
        if(boot_arg() && g_boot_arg_bytes>0u
#if defined(T3_OGRE_SCENE)
           && g_boot_arg[0]!=PHASE_OGRE
#endif
          ){SAT_PANIC_IF_ERROR(t3_vs_screen_resume());g_vs_resumed=1;}
    }
#endif
    t3_perf_init();
    t3_sim_init();
    g_font=(sat_ascii_font_t){0};
    SAT_PANIC_IF_ERROR(sat_hud_init_default(&g_hud, &g_font));
#if defined(T3_MEMORY_PROBE)
    {
        void t3_memory_probe(void);
        t3_memory_probe();
    }
#endif
#if defined(T3_FIGHTER_PACKS)
    enter_fight_phase();
#endif
#if defined(T3_ARCADE_CART)
#if defined(T3_STAGE_SPLIT_PROBE)
    const uint32_t cart_started=sat_time_ms();
#endif
    if(t3_arcade_cart_prepare(fight_stage_number(),g_faces,sizeof g_faces)!=SAT_OK) {
#if defined(T3_VS_SCREEN)
        if(g_vs_resumed)SAT_PANIC_IF_ERROR(t3_vs_screen_finish());
#endif
        t3_arcade_cart_error(&g_hud);
    }
#if defined(T3_STAGE_SPLIT_PROBE)
    g_t3_stage_boot_ms[0]=sat_time_ms()-cart_started;
#endif
#endif
    loading_frame(BOOT_MODEL, "MODEL DATA");
    SAT_PANIC_IF_ERROR(sat_scene_init(&g_scene,g_faces,g_keys,g_order,FACE_CAP));
#if defined(T3_NATIVE_COMMANDS)
    SAT_PANIC_IF_ERROR(sat_view_cache_init(&g_stage_cache,g_stage_storage,&g_stage_count,1,STAGE_FACES));
    SAT_PANIC_IF_ERROR(sat_view_cache_bind_cameras(&g_stage_cache,&g_stage_camera,1));
#endif
#if defined(T3_PROJECTED_FACE_QUEUE)
    SAT_PANIC_IF_ERROR(sat_scene3d_faces_use_projected_storage(
        &g_scene.faces,g_projected_faces,FACE_CAP));
    g_scene.faces.cold_capacity=T3_COLD_FACES;
#if defined(T3_DIRECT_FACE_SPANS)
    SAT_PANIC_IF_ERROR(sat_scene3d_faces_use_projected_indices(
        &g_scene.faces,g_projected_indices,FACE_CAP));
#endif
#endif
    SAT_PANIC_IF_ERROR(sat_camera3d_init(&g_camera,&eye,&target,&up,
#if defined(T3_CLOSE_CAMERA)
        FX(45),
#else
        FX(60),
#endif
        (sat_fx16_t)(SAT_FX16_ONE * W / H), Q(25), FX(40)));
#if defined(T3_FIGHTER_LIGHTING) || defined(T3_FIGHTER_MESH_SHADOWS)
    {
        static const uint8_t light_stage[]=T3_ROSTER_STAGES;
        const unsigned stage=light_stage[g_picks[t3_stage_side(g_demo)]];
#if defined(T3_FIGHTER_LIGHTING)
        t3_fighter_light_stage(stage);
#endif
#if defined(T3_FIGHTER_MESH_SHADOWS)
        t3_fighter_shadow_stage(stage);
#endif
    }
#endif
    SAT_PANIC_IF_ERROR(t3_characters_init(character_loading_progress, NULL));
    t3_match_reset(&g_game);
    SAT_PANIC_IF_ERROR(t3_cold_data_load());
#if defined(T3_REFERENCE_REPLAY)
    /* The reference fixture owns both pads from the very first match init. */
    choose_cpu(NULL);
#endif
    SAT_PANIC_IF_ERROR(t3_move_probe_init());
#if !defined(T3_REFERENCE_REPLAY)
    {
        sat_pad_state_t boot_pad0={0},boot_pad1={0};
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0,0,&boot_pad0));
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(1,0,&boot_pad1));
        choose_cpu(&boot_pad1);
        t3_move_probe_set_start_buttons(original_start_buttons(&boot_pad0),original_start_buttons(&boot_pad1));
    }
    /* The reference initializer already applied its single original seed. */
    t3_move_probe_reset(g_game.round);
#endif
#if defined(T3_CAPTURE_INPUT_TAPE) || defined(T3_REPLAY_INPUT_TAPE)
    t3_input_tape_reset();
#endif
    loading_frame(BOOT_POSES, "FIGHTER POSES");
    SAT_PANIC_IF_ERROR(t3_characters_reset());
    SAT_PANIC_IF_ERROR(t3_characters_tick(&g_game));
#if defined(T3_CPU_DIAGNOSTICS) || defined(T3_FIGHTER_PACKS)
    capture_boot_cache();
#if T3_TEST_CACHE_OFF & 2u
    SAT_PANIC_IF_ERROR(sat_parallel_for(0,2,1,test_cache_off_slave,g_t3_boot_cache,
        g_t3_boot_cache,sizeof(g_t3_boot_cache)));
#endif
#endif
#if defined(T3_TITLE_SCREEN) && !defined(T3_FIGHTER_PACKS)
    title_screen();
#endif
#if defined(T3_VDP2_FLOOR) && !defined(T3_VS_SCREEN)
    loading_frame(BOOT_POSES, "STAGE");
    STAGE_BOOT_TIME(1,load_fight_stage());
    STAGE_BOOT_TIME(2,t3_stage_vdp2_init(g_faces,sizeof g_faces));
#endif
#if defined(T3_ORIGINAL_HUD)
    SAT_PANIC_IF_ERROR(t3_original_hud_init(g_faces,sizeof g_faces));
#if defined(T3_BALL_PROGRAM)
    SAT_PANIC_IF_ERROR(t3_ball_hud_art_init(g_faces,sizeof g_faces));
#endif
#if defined(T3_PRACTICE_ICONS) && !defined(T3_BALL_PROGRAM)
    /* the key display, and the COMMAND list of the fight's pause menu (modes.md, "Pause") */
    (void)t3_practice_icons_init(g_faces,sizeof g_faces);   /* without the file or the room the list stays text */
#endif
#if defined(T3_PRACTICE_FONT) && !defined(T3_BALL_PROGRAM)
    /* likewise the HUD text stays in the debug font; the fight's pause menu uses this font too (modes.md, "Pause") */
    (void)t3_practice_font_init(g_faces,sizeof g_faces);
#endif
#if defined(T3_FIGHTER_PACKS)
    SAT_PANIC_IF_ERROR(t3_original_hud_load_names(g_faces,sizeof g_faces));
#endif
#endif
#if defined(T3_PARTICLE_PREPARE)
    SAT_PANIC_IF_ERROR(t3_particle_prepare_init());
#endif
#if defined(T3_FLIPBOOK_BURST)
    SAT_PANIC_IF_ERROR(t3_flipbook_burst_init(g_faces,sizeof g_faces));
#endif
    /* The face store is idle until the first scene: it holds the sound file. */
    SAT_PANIC_IF_ERROR(t3_sfx_init(g_faces,sizeof g_faces));
#if defined(T3_VDP1_COVERAGE_PROBE)
    SAT_PANIC_IF_ERROR(t3_coverage_probe_init());
#endif
#if defined(T3_VS_SCREEN)
#if defined(T3_VDP2_FLOOR)
    STAGE_BOOT_TIME(1,load_fight_stage());
#endif
    /* The stage takes over the layer and the palette bank once the screen has ended. */
    if(g_vs_resumed)SAT_PANIC_IF_ERROR(t3_vs_screen_finish());
#if defined(T3_VDP2_FLOOR)
    STAGE_BOOT_TIME(2,t3_stage_vdp2_init(g_faces,sizeof g_faces));
#endif
#endif
#if defined(T3_KERNEL_VERIFY_FUZZ)
    t3_kernel_verify_fuzz();
#endif
    loading_frame(BOOT_READY, "READY");
    /* A failed start is shown by the report: the fight runs without music. */
    if(!fight_music_off() && !SCENE_ON())g_cdda_result=start_fight_music();
#if defined(T3_SLAVE_SIMULATION)
    for(unsigned stack_byte=0;stack_byte<sizeof(g_t3_simulation_stack);++stack_byte)
        g_t3_simulation_stack[stack_byte]=0xA5u;
    SAT_PANIC_IF_ERROR(sat_parallel_register_task(SIMULATION_TASK,t3_simulation_task_entry));
    SLAVE_FRT_RESET(); /* NOLOAD Low WRAM */
#if defined(T3_FUSED_ACTOR_PREPARATION)
    SAT_PANIC_IF_ERROR(sat_parallel_register_task(PREPARE_SIMULATION_TASK,prepare_simulation_entry));
#endif
#if defined(T3_FRAME_TIMELINE)
    SAT_PANIC_IF_ERROR(t3_tl_start());
#endif
#endif
    prev_frame = sat_field_count();
    g_rate_sample_vblank = prev_frame;
    g_run_mark = prev_frame;
#if defined(T3_OVERLAP_VDP1)
    /* Initialize the original pose before the first gameplay image. Later
     * iterations overlap preparation; this one startup wait is not repeated. */
    SAT_PANIC_IF_ERROR(sat_wait_vblank());
#endif
#if defined(T3_NATIVE_WAIT_PROBE)
    uint16_t native_loop_started=sat_time_frc();
#endif
    for (;;) {
        T3_TL(t3_tl_frame_begin());
#if defined(T3_BALL_PROGRAM)
        if(g_how_to_pending){g_how_to_pending=0;g_ball_reset=(uint8_t)pause_menu();}
#endif
        sat_pad_state_t pad0 = {0}, pad1 = {0};
        uint32_t now, elapsed, hz, ticks, work_started_ms;
#if defined(T3_RATE_METER)
        const uint32_t meter_started=meter_ticks();
#if defined(T3_PACE_CYCLE)
        {   /* TEMPORARY console test: the cadence changes every 8 s and the report names it */
            static const uint8_t paces[3]={1,2,3};
            const uint8_t pace=paces[(sat_time_ms()/8000u)%3u];
            if(pace!=g_pace){g_pace=pace;SAT_PANIC_IF_ERROR(sat_vdp1_set_min_swap_fields(pace));}
        }
#endif
#endif
#if !defined(T3_SLAVE_SIMULATION)
        uint32_t i;
#endif
        /* Both pads are sampled by ONE SMPC transaction. Using the generic
         * app helper followed by a second port poll wasted one transaction. */
#if !defined(T3_OVERLAP_VDP1)
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
#else
        /* Geometry/commands stay in WRAM. sat_end_frame waits for both END
         * and the preceding swap before it writes VDP1 VRAM. */
        const int overlapping_draw=sat_irq_active();
        if(!overlapping_draw)SAT_PANIC_IF_ERROR(sat_wait_vblank());
#endif
#if defined(T3_VDP2_FLOOR)
        SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(t3_stage_vdp2_back()));
        SAT_PANIC_IF_ERROR(sat_vdp1_set_erase_transparent());
#else
        SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(FRAME_BACKGROUND));
        SAT_PANIC_IF_ERROR(sat_set_clear_color(FRAME_BACKGROUND));
#endif
        SAT_PANIC_IF_ERROR(sat_begin_frame());
        work_started_ms = sat_time_ms();
        T3_TL(t3_tl_phase(T3_TL_LOGIC));
#if defined(T3_RATE_METER)
        g_meter_top+=meter_ticks()-meter_started;
#endif
        t3_perf_begin();
        T3_PERF_START(input_started);
        SAT_PANIC_IF_ERROR(sat_input_poll());
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(0, 0, &pad0));
        SAT_PANIC_IF_ERROR(sat_pad_tap_state(1, 0, &pad1));
#if defined(T3_BALL_PROGRAM)
        g_ball_pad2=(uint8_t)(pad1.connected!=0);
#endif
        T3_PERF_ADD(input,input_started);
#if defined(T3_PRACTICE_SELFTEST)
        {   /* A scripted pad 1 for the emulator check (no key injection): open the menu, change rows, close, fight. */
            uint32_t frame;
            static const struct {uint32_t at;uint16_t pressed,held;} STEPS[]={
                /* the first pause opens MODE SELECT: FREE, then the dummy to CROUCH, counters, freeze signal, replay MANUAL */
                {240,SAT_PAD_START,0},{250,SAT_PAD_A,0},{255,SAT_PAD_DOWN,0},{260,SAT_PAD_DOWN,0},{270,SAT_PAD_RIGHT,0},{275,SAT_PAD_RIGHT,0},{280,SAT_PAD_RIGHT,0},{283,SAT_PAD_RIGHT,0},{286,SAT_PAD_RIGHT,0},{288,SAT_PAD_RIGHT,0},{290,SAT_PAD_DOWN,0},{300,SAT_PAD_RIGHT,0},
                {320,SAT_PAD_DOWN,0},{330,SAT_PAD_DOWN,0},{340,SAT_PAD_RIGHT,0},{345,SAT_PAD_DOWN,0},{348,SAT_PAD_RIGHT,0},{351,SAT_PAD_RIGHT,0},{354,SAT_PAD_RIGHT,0},{357,SAT_PAD_RIGHT,0},{360,SAT_PAD_START,0},{600,SAT_PAD_Z,0},
                /* the dummy back to STAND, then the recorder chord as the menu closes */
                {720,SAT_PAD_START,0},{730,SAT_PAD_UP,0},{740,SAT_PAD_UP,0},{750,SAT_PAD_UP,0},{755,SAT_PAD_UP,0},{760,SAT_PAD_LEFT,0},{765,SAT_PAD_LEFT,0},{770,SAT_PAD_LEFT,0},{775,SAT_PAD_LEFT,0},{780,SAT_PAD_LEFT,0},{785,SAT_PAD_LEFT,0},{790,SAT_PAD_START,0},{850,SAT_PAD_Z,0},{880,SAT_PAD_X,0},{890,SAT_PAD_X,0},{920,SAT_PAD_Z,0},{960,SAT_PAD_Z,0},
                /* RETURN TO MODE SELECT, VS CPU (HARD, a later stage) */
                {1000,SAT_PAD_START,0},{1010,SAT_PAD_DOWN,0},{1020,SAT_PAD_DOWN,0},{1030,SAT_PAD_DOWN,0},{1040,SAT_PAD_DOWN,0},{1050,SAT_PAD_DOWN,0},
                {1070,SAT_PAD_A,0},{1080,SAT_PAD_DOWN,0},{1090,SAT_PAD_A,0},{1100,SAT_PAD_DOWN,0},{1110,SAT_PAD_DOWN,0},{1120,SAT_PAD_RIGHT,0},{1130,SAT_PAD_DOWN,0},{1140,SAT_PAD_RIGHT,0},{1170,SAT_PAD_START,0},
                /* COMBO TRAINING */
                {1400,SAT_PAD_START,0},{1405,SAT_PAD_DOWN,0},{1410,SAT_PAD_DOWN,0},{1415,SAT_PAD_DOWN,0},{1420,SAT_PAD_DOWN,0},
                {1430,SAT_PAD_A,0},{1440,SAT_PAD_DOWN,0},{1450,SAT_PAD_A,0},{1470,SAT_PAD_START,0},
                {1520,SAT_PAD_Z,0},{1700,SAT_PAD_Z,0},
                /* FREE, the dummy on CONTROLLER, the command list (both columns when pad 2 is connected) */
                {1750,SAT_PAD_START,0},{1755,SAT_PAD_DOWN,0},{1760,SAT_PAD_DOWN,0},{1765,SAT_PAD_DOWN,0},{1770,SAT_PAD_DOWN,0},
                {1775,SAT_PAD_DOWN,0},{1780,SAT_PAD_DOWN,0},{1785,SAT_PAD_DOWN,0},{1790,SAT_PAD_A,0},{1795,SAT_PAD_UP,0},
                {1800,SAT_PAD_UP,0},{1805,SAT_PAD_A,0},{1810,SAT_PAD_DOWN,0},{1815,SAT_PAD_DOWN,0},
                {1820,SAT_PAD_RIGHT,0},{1825,SAT_PAD_RIGHT,0},{1830,SAT_PAD_RIGHT,0},{1835,SAT_PAD_RIGHT,0},{1840,SAT_PAD_RIGHT,0},
                {1845,SAT_PAD_RIGHT,0},{1850,SAT_PAD_RIGHT,0},{1855,SAT_PAD_RIGHT,0},{1860,SAT_PAD_UP,0},{1865,SAT_PAD_A,0},
                {1900,SAT_PAD_DOWN,0},{1930,SAT_PAD_RIGHT,0},{1990,SAT_PAD_RIGHT,0}};
            frame=++g_selftest_frame;
            for(unsigned k=0;k<sizeof STEPS/sizeof STEPS[0];++k)if(frame==STEPS[k].at)pad0.pressed|=STEPS[k].pressed;
#if defined(T3_WALK_SELFTEST)
            if(frame>200u)pad0.held|=SAT_PAD_RIGHT;   /* walk forward for good: do the fighters stay in the arena? */
#endif
            if(frame>=790u && frame<792u)pad0.held|=SAT_PAD_L|SAT_PAD_R|SAT_PAD_Z;   /* the recorder chord as the menu closes */
            if(frame>=850u && frame<852u)pad0.held|=SAT_PAD_DOWN;                      /* Down + Select records */
            if(frame>=870u && frame<905u)pad0.held|=SAT_PAD_RIGHT;                     /* the recorded walk */
            if((frame>400u && frame<460u)) {   /* walk up a little and punch (this test disc has no arena wall) */
                pad0.held|=SAT_PAD_RIGHT;
                if(frame%24u==0u){pad0.pressed|=SAT_PAD_X;pad0.held|=SAT_PAD_X;}
            }
        }
#endif
#if defined(T3_FIGHTER_PACKS) && (!defined(T3_BOOT_FIGHTER_0) || defined(T3_BOOT_PRACTICE))
        if(g_practice) {
            /* START opens practice's pause menu (modes.md) instead of restarting; the fight stands still while it is open. */
            unsigned keys=0;
            if(pad0.pressed&SAT_PAD_UP)keys|=T3_PM_UP;
            if(pad0.pressed&SAT_PAD_DOWN)keys|=T3_PM_DOWN;
            if(pad0.pressed&SAT_PAD_LEFT)keys|=T3_PM_LEFT;
            if(pad0.pressed&SAT_PAD_RIGHT)keys|=T3_PM_RIGHT;
            if(pad0.pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z))keys|=T3_PM_OK;
            if(pad0.pressed&SAT_PAD_START)keys|=T3_PM_START;
            {
                uint32_t size;const uint8_t* blob=command_blob(&size);
                for(unsigned who=0;who<2u;++who)g_pmenu.command_count[who]=(uint16_t)(blob?t3_practice_command_count(blob,size,g_picks[who]):0u);
            }
            g_pmenu.combo_count[0]=(uint8_t)t3_move_probe_practice_combo_count(0u);
            g_pmenu.combo_count[1]=(uint8_t)t3_move_probe_practice_combo_count(1u);
            g_pmenu.command_two=(uint8_t)(g_pmenu.sub==T3_PM_SUB_FREE && g_pmenu.dummy==T3_DUMMY_CONTROLLER && pad1.connected &&
                g_pmenu.command_count[1]!=0u);
            g_pmenu.pressed2=0;
            if(pad1.pressed&SAT_PAD_UP)g_pmenu.pressed2|=T3_PM_UP;
            if(pad1.pressed&SAT_PAD_DOWN)g_pmenu.pressed2|=T3_PM_DOWN;
            if(pad1.pressed&SAT_PAD_LEFT)g_pmenu.pressed2|=T3_PM_LEFT;
            if(pad1.pressed&SAT_PAD_RIGHT)g_pmenu.pressed2|=T3_PM_RIGHT;
            const unsigned was_open=g_pmenu.open;
            const unsigned way=t3_practice_menu_step(&g_pmenu,keys);
            /* FREE's input recorder (S+0x87): on when the menu closes with this chord held (the original's L2+R2+L1+R1+circle). */
            if(was_open && !g_pmenu.open)
                g_pmenu.recorder=(uint8_t)(g_pmenu.sub==T3_PM_SUB_FREE &&
                    (pad0.held&(SAT_PAD_L|SAT_PAD_R|SAT_PAD_Z))==(SAT_PAD_L|SAT_PAD_R|SAT_PAD_Z));
            {   /* VS CPU makes the dummy a CPU fighter at the page's difficulty and level (AiReset) */
                const t3_practice_settings_t settings=practice_settings(&pad1);
                t3_move_probe_practice_apply(&settings);
            }
#if !defined(T3_BOOT_FIGHTER_0)
            if(way==T3_PM_CHARACTER_SELECT)restart_program(PHASE_SELECT);
            if(way==T3_PM_LEAVE)restart_program(PHASE_MENU);
#else
            (void)way;
#endif
            if(g_pmenu.open || was_open) {pad0.pressed=0;pad0.held=0;pad1.pressed=0;pad1.held=0;}
            pad0.pressed&=(uint16_t)~SAT_PAD_START;
        }
#endif
#if defined(T3_FIGHTER_PACKS) && (!defined(T3_BOOT_FIGHTER_0) || defined(T3_BOOT_PRACTICE)) && !defined(T3_BALL_PROGRAM)
        if(!g_practice && !(g_menu_flags&ARG_BALL)) {
            /* START from an active player pauses during a round (modes.md, "Pause"); while it is open the pausing pad
             * drives the menu and the fight stands still (ticks = 0 below). */
            /* the round in progress: RoundFlow state 1 (the READY countdown is state 0) */
            const unsigned in_round=!g_game.match_done && !g_game.round_done && !g_game.round_pause &&
                t3_move_probe_round_value(0)!=0 && t3_move_probe_round_value(1)==1;
            if(!g_pause.open) {
                if(in_round && ((pad0.pressed|pad1.pressed)&SAT_PAD_START)) {
                    t3_pause_menu_open(&g_pause,(pad0.pressed&SAT_PAD_START)?0u:1u);
                    g_pause_list.command_open=0;
                    pad0.pressed&=(uint16_t)~SAT_PAD_START;pad1.pressed&=(uint16_t)~SAT_PAD_START;
                }
            } else {
                const sat_pad_state_t* who=g_pause.who?&pad1:&pad0;
                unsigned keys=0,list=0;
                if(who->pressed&SAT_PAD_UP){keys|=T3_PAUSE_UP;list|=T3_PM_UP;}
                if(who->pressed&SAT_PAD_DOWN){keys|=T3_PAUSE_DOWN;list|=T3_PM_DOWN;}
                if(who->pressed&SAT_PAD_LEFT)list|=T3_PM_LEFT;
                if(who->pressed&SAT_PAD_RIGHT)list|=T3_PM_RIGHT;
                if(who->pressed&(SAT_PAD_A|SAT_PAD_B|SAT_PAD_C|SAT_PAD_X|SAT_PAD_Y|SAT_PAD_Z|SAT_PAD_START)) {
                    keys|=T3_PAUSE_OK;list|=T3_PM_OK;
                }
                if(g_pause.command) {
                    (void)t3_practice_menu_step(&g_pause_list,list);
                    if(!g_pause_list.command_open)t3_pause_menu_command_done(&g_pause);
                } else {
                    const unsigned way=t3_pause_menu_step(&g_pause,keys);
                    if(way==T3_PAUSE_COMMAND_LIST) {
                        uint32_t size;const uint8_t* blob=command_blob(&size);
                        g_pause_list.command_count[0]=(uint16_t)(blob?t3_practice_command_count(blob,size,g_picks[0]):0u);
                        g_pause_list.command_open=1;g_pause_list.command_cursor=0;g_pause_list.command_offset=0;
                    }
#if !defined(T3_BOOT_FIGHTER_0)
                    if(way==T3_PAUSE_LEAVE)restart_program(PHASE_MENU);
#else
                    (void)way;
#endif
                }
                pad0.pressed=pad0.held=pad1.pressed=pad1.held=0;
            }
        }
#endif
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
#if !defined(T3_BENCH)   /* the bench keeps its fight and then its page */
        if(g_demo && (pad0.pressed || pad1.pressed || g_game.match_done || ++g_demo_ticks>5400u))
            restart_program(PHASE_TITLE);
#endif
        if((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM && g_game.match_done && t3_move_probe_round_value(1)==9) {
#if defined(T3_SLAVE_SIMULATION)
            SAT_PANIC_IF_ERROR(t3_move_probe_simulation_sync(1));
#endif
            team_next_bout();
        }
#endif
#if defined(T3_OGRE_SCENE)
        if(SCENE_ON()) {
            /* Frame 192 starts a fade to white at 4 a frame; the script ends at 256 and holds the white two more
             * frames. START skips the scene. Then the fight reloads against True Ogre with the score kept. */
            const unsigned frame=t3_move_probe_scene_frame();
            static uint8_t music_started;
            if(frame>=2u && !music_started && !fight_music_off()) {   /* the script's music event at frame 2: track 5 */
                music_started=1;g_cdda_result=t3_stage_cdda_start(5u);
            }
            const int16_t white=(int16_t)(frame<192u?0:frame>=256u?255:(int)(frame-192u)*4);
            const sat_vdp2_color_offset_t offset={white,white,white};
            SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_set(SAT_VDP2_COLOR_OFFSET_A,&offset));
            SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_enable(SAT_VDP2_LAYER_ALL,SAT_VDP2_COLOR_OFFSET_A));
            if(frame>=258u || (pad0.pressed&SAT_PAD_START)) {
                SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_disable(SAT_VDP2_LAYER_ALL));
                g_picks[0]=g_scene_player;g_costumes[0]=g_scene_costume;
                restart_program(PHASE_SELECT);
            }
            pad0.pressed=pad1.pressed=0;
        } else
#endif
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
        if(g_ladder&LADDER_ON) {
            /* Port 2's player carries the run on: each side reads the other pad. */
            if((g_ladder&(LADDER_SWAP|LADDER_CHALLENGE))==LADDER_SWAP) {
                const sat_pad_state_t side0=pad1;
                pad1=pad0;pad0=side0;
            }
            /* The ladder has no START reset: START only answers CONTINUE? and skips the result. */
            ladder_step(&pad0,&pad1);
            pad0.pressed&=(uint16_t)~SAT_PAD_START;
            pad1.pressed&=(uint16_t)~SAT_PAD_START;
        }
#else
        {}   /* closes a preceding "else" when the ladder is not built (boot-to-fight builds) */
#endif
#if defined(T3_BALL_PROGRAM)
        if((pad0.pressed&SAT_PAD_START)&&!g_game.match_done) {   /* START: the pause menu (next iteration, outside a frame), then the fight goes on */
            g_how_to_pending=1;
            pad0.pressed&=~(uint32_t)SAT_PAD_START;
        }
#endif
        const int practice_again=g_practice && g_game.match_done;
#if defined(T3_ARCADE_CART) && defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
        const int retry=(g_ladder&LADDER_RETRY)!=0;
        g_ladder&=(uint8_t)~LADDER_RETRY;
#else
        const int retry=0;
#endif
#if defined(T3_BALL_PROGRAM)
        const int ball_reset=g_ball_reset;
        g_ball_reset=0;
#else
        const int ball_reset=0;
#endif
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
        const int survival_done=g_run_mode==T3_RUN_SURVIVAL && g_game.match_done && t3_move_probe_round_value(1)==9;
#else
        const int survival_done=0;
#endif
        if (((pad0.pressed & SAT_PAD_START) || practice_again || ball_reset || survival_done || retry)
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
            && !((g_menu_flags&(ARG_TEAM|ARG_BALL))==ARG_TEAM && g_game.match_done)
#endif
           ) {
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
            if(g_practice && !practice_again)restart_program(PHASE_SELECT);
#endif
#if defined(T3_SLAVE_SIMULATION)
            SAT_PANIC_IF_ERROR(t3_move_probe_simulation_sync(1));
            ++g_simulation_epoch;
#endif
#if defined(T3_FIGHTER_PACKS) && !defined(T3_BOOT_FIGHTER_0)
            /* A finished match goes back to the select screen. */
            if(g_game.match_done && !g_practice && g_run_mode) {
                const uint32_t now=sat_field_count();
                g_run_seconds=(uint16_t)(g_run_seconds+(now-g_run_mark)/60u);
                if(g_run_mode==T3_RUN_SURVIVAL)g_survival.frame_parity^=(uint8_t)(now&1u);
                const t3_run_step_t step=t3_run_after_match(g_run_mode,g_game.winner==0,g_wins);
                g_wins=step.wins;
                restart_program(step.finished?PHASE_RESULT:PHASE_SELECT);
            }
            if(g_game.match_done && !g_practice && !retry) {
                arcade_advance(g_game.winner);
                /* STAGE n counts wins, and FIGHT n in VS counts matches. */
                if((g_game.winner==0 || pad1.connected) && g_wins<255u)++g_wins;
                restart_program(PHASE_SELECT);
            }
#else
            if(g_game.match_done)arcade_advance(g_game.winner);
#endif
            t3_combat_events_reset();
            t3_match_reset(&g_game);
            choose_cpu(&pad1);
#if !defined(T3_REFERENCE_REPLAY)
            t3_move_probe_set_start_buttons(original_start_buttons(&pad0),original_start_buttons(&pad1));
#endif
            t3_move_probe_reset(g_game.round);
#if defined(T3_CAPTURE_INPUT_TAPE) || defined(T3_REPLAY_INPUT_TAPE)
            t3_input_tape_reset();
#endif
            SAT_PANIC_IF_ERROR(t3_characters_reset());
        }
        {
            t3_combat_event_t events[32];
            unsigned count=0;
            while(count<32u && t3_combat_events_pop(&events[count]))++count;
            t3_sfx_play_events(events,count);
#if defined(T3_ADX_MUSIC) && defined(T3_SLAVE_SIMULATION)
            if(g_adx_on)g_adx_due=1;   /* serviced in simulation_join while the Slave works, else after it */
            else
#elif defined(T3_ADX_MUSIC)
            if(g_adx_on)t3_adx_music_service();
            else
#endif
            if(!fight_music_off())t3_stage_cdda_mix();
            if(!SCENE_ON())t3_sfx_round_update();
            spark_events(events,count);
        }
#if defined(T3_SLOW_IMAGE_FIELDS)
        for(uint32_t slow=0;slow<T3_SLOW_IMAGE_FIELDS;++slow)SAT_PANIC_IF_ERROR(sat_wait_vblank());
#endif
        now = sat_field_count();
        elapsed = now - prev_frame;
#if defined(T3_PERF_SAMPLES)
        g_t3_perf_current.field=now;
        g_t3_perf_current.elapsed=elapsed;
#endif
        prev_frame = now;
        hz = sat_video_refresh_hz();
        ticks = t3_tick_clock_advance(&g_tick_clock,elapsed,hz,T3_HZ);
        if(g_practice && g_pmenu.open)ticks=0;
#if !defined(T3_BALL_PROGRAM)
        if(g_pause.open)ticks=0;   /* the fight stands still while its pause menu is open */
#endif
#if defined(T3_BENCH)
        if(g_bench_state==2u)ticks=0;   /* the page holds the last image */
#endif
#if defined(T3_RENDER_BENCH_TICK)
        if(g_game.total_ticks>=T3_RENDER_BENCH_TICK)ticks=0;
        else if(ticks>T3_RENDER_BENCH_TICK-g_game.total_ticks)
            ticks=T3_RENDER_BENCH_TICK-g_game.total_ticks;
#endif
#if defined(T3_NATIVE_WAIT_PROBE)
        const uint16_t native_sim_started=sat_time_frc();
#endif
        T3_PERF_START(simulation_started);
#if defined(T3_SLAVE_SIMULATION)
        const sat_pad_state_t simulation_pads[2]={pad0,pad1};
        const uint32_t deferred=g_game.total_ticks==0?0u:(ticks<DEFERRED_TICKS?ticks:DEFERRED_TICKS);
        const uint32_t leading=ticks-deferred;
        g_stage_deferred=(uint8_t)(deferred>6u?6u:deferred);
        sat_parallel_handle_t simulation_handle=0;
        if(leading) {
            T3_TL(t3_tl_phase(T3_TL_LEAD));
            SAT_PANIC_IF_ERROR(simulation_submit(simulation_pads,0,leading,&simulation_handle));
            SAT_PANIC_IF_ERROR(simulation_join(simulation_handle,leading));
        }
#else
        for (i = 0; i < ticks; ++i) {
            t3_input_t p1 = controller(&pad0, g_game.fighters[0].facing, 0u, !i);
            t3_input_t p2 = pad1.connected ?
                controller(&pad1, g_game.fighters[1].facing, 1u, !i) :
                (t3_move_probe_owned() ? (t3_input_t){0} : t3_cpu_input(&g_game, 1));
#if defined(T3_ENABLE_PSX_OWNED_MATCH)
            /* Practice: the dummy is scripted unless TRAINING DUMMY says CONTROLLER (the second pad). */
            if(g_practice && t3_move_probe_owned()){p1 = t3_move_probe_practice_p1(p1);p2 = t3_move_probe_practice_p2(p2);}
#endif
            if (i > 0u) {
                p1.pressed = 0; /* a press belongs to only one sim frame */
                if (pad1.connected) p2.pressed = 0;
            }
#if defined(T3_CAPTURE_INPUT_TAPE) || defined(T3_REPLAY_INPUT_TAPE)
            t3_input_tape_step(g_game.total_ticks,&p1,&p2);
#endif
            t3_sim_tick_begin(now,g_game.total_ticks);
            if(t3_move_probe_owned()) {
                SAT_PANIC_IF_ERROR(t3_move_probe_owned_step(p1,p2,&g_game));
            } else t3_match_step(&g_game,p1,p2);
            T3_SIM_START(bridge_started,T3_SIM_BRIDGE);
            t3_move_probe_tick(&g_game);
            if(g_practice)t3_move_probe_practice_tick(practice_pad_word(&pad0),i?0u:practice_pad_pressed(&pad0));
            t3_combat_events_tick(g_game.total_ticks);
            T3_SIM_END(bridge_started);
            SAT_PANIC_IF_ERROR(t3_characters_tick(&g_game));
            t3_sim_tick_end();
        }
#endif
        T3_TL(t3_tl_phase(T3_TL_LOGIC));
        SAT_PANIC_IF_ERROR(t3_cold_data_verify_slice());
        T3_PERF_ADD(simulation,simulation_started);
#if defined(T3_ENABLE_PSX_OWNED_MATCH) && defined(T3_FIGHTER_LIGHTING)
        if(g_practice) {   /* FREEZE SIGNAL: green while a fighter can act, red while it cannot (FUN_800B6CF4) */
            for(unsigned who=0;who<2u;++who) {
                uint8_t rgb[3];
                t3_practice_signal_colour(t3_move_probe_practice_state()->can_act[who],rgb);
                t3_fighter_light_back(who,g_pmenu.freeze_signal && !g_pmenu.open,rgb);
            }
        }
#endif
#if defined(T3_NATIVE_WAIT_PROBE)
        g_t3_native_sim_ticks=(uint16_t)(sat_time_frc()-native_sim_started);
#endif
#if defined(T3_PERF_SAMPLES)
        g_t3_perf_current.ticks=ticks;
#endif
        const uint32_t render_started_ms=sat_time_ms();
        T3_TL(t3_tl_phase(T3_TL_PREP));
#if defined(T3_NATIVE_WAIT_PROBE)
        const uint16_t native_prepare_started=sat_time_frc();
        g_t3_native_pre_ticks=(uint16_t)(native_prepare_started-native_loop_started);
        g_t3_prepare_started_frc=native_prepare_started;
#endif
#if defined(T3_SLAVE_SIMULATION) && defined(T3_FUSED_ACTOR_PREPARATION)
        g_prepare_handle=0;g_stage_on_worker=0;
        if(deferred) {
            g_prepare_job=(simulation_job_t){{pad0,pad1},leading,deferred,g_simulation_epoch,practice_settings(&pad1),
                                             practice_pad_word(&pad0),practice_pad_pressed(&pad0)};
            t3_characters_set_worker_start(start_prepare_simulation);
        }
#if defined(T3_MASTER_SKIN_PERCENT_SLOW)
        /* The Slave's chain is actor 1 and then the deferred ticks; with three
         * ticks it outlasts two fields while the Master waits at the join, so
         * the Master skins more of actor 1 (POST_VRAM_EXECUTION_TRACKER.md, N3). */
        t3_characters_set_master_skin_percent(deferred>=3u?T3_MASTER_SKIN_PERCENT_SLOW:T3_MASTER_SKIN_PERCENT);
#endif
#endif
        prepare_scene();
#if defined(T3_NATIVE_WAIT_PROBE)
        g_t3_native_prepare_ticks=(uint16_t)(sat_time_frc()-native_prepare_started);
#endif
#if defined(T3_SLAVE_SIMULATION)
#if defined(T3_FUSED_ACTOR_PREPARATION)
        t3_characters_set_worker_start(NULL);
        if(g_prepare_handle)simulation_handle=g_prepare_handle;
        else
#endif
        {
            capture_image_match();
            if(deferred)
                SAT_PANIC_IF_ERROR(simulation_submit(simulation_pads,leading,deferred,&simulation_handle));
        }
#endif
#if defined(T3_EFFECT_RING)
        uint32_t particle_prepare_frt=0u,mixed_ot_frt=0u,flush_frt=0u;
#endif
#if defined(T3_PARTICLE_PREPARE)
#if defined(T3_EFFECT_RING)
        const uint16_t particle_prepare_started_frc=sat_time_frc();
#endif
        SAT_PANIC_IF_ERROR(t3_particle_prepare_image());
#if defined(T3_EFFECT_RING)
        particle_prepare_frt=(uint16_t)(sat_time_frc()-particle_prepare_started_frc);
#endif
#if defined(T3_PARTICLE_TICK_AUDIT)
        if(g_t3_prepared_particles.visible && g_t3_particle_tick_audit_count<32u) {
            const unsigned i=g_t3_particle_tick_audit_count++;
            g_t3_particle_tick_audit[i][0]=g_game.total_ticks;
            g_t3_particle_tick_audit[i][1]=g_t3_prepared_particles.frame_counter;
            g_t3_particle_tick_audit[i][2]=g_t3_prepared_particles.visible;
        }
#endif
#if defined(T3_MIXED_OT_DIAGNOSTIC)
#if defined(T3_EFFECT_RING)
        const uint16_t mixed_ot_started_frc=sat_time_frc();
#endif
        SAT_PANIC_IF_ERROR(t3_characters_mixed_ot(&g_scene,g_t3_prepared_particles.draw,
                                                   g_t3_prepared_particles.count));
#if defined(T3_EFFECT_RING)
        mixed_ot_frt=(uint16_t)(sat_time_frc()-mixed_ot_started_frc);
#endif
#endif
#endif
#if defined(T3_NATIVE_WAIT_PROBE)
        const uint16_t native_flush_started=sat_time_frc();
#endif
#if defined(T3_FLIPBOOK_BURST)
        SAT_PANIC_IF_ERROR(t3_flipbook_burst_draw_behind());
#endif
#if defined(T3_EFFECT_RING)
        const uint16_t flush_started_frc=sat_time_frc();
#endif
        T3_POSE_HELP();
        T3_TL(t3_tl_phase(T3_TL_FLUSH));
        flush_scene();
        T3_POSE_HELP();
#if defined(T3_EFFECT_RING)
        flush_frt=(uint16_t)(sat_time_frc()-flush_started_frc);
#endif
#if defined(T3_OVERLAY_RESERVATION_SELFTEST)
        if(!g_t3_overlay_reservation_selftest[0] && g_game.total_ticks>=45u)
            SAT_PANIC_IF_ERROR(overlay_reservation_selftest());
        else
#endif
            SAT_PANIC_IF_ERROR(sat_vdp1_overlay_begin());
#if defined(T3_NATIVE_WAIT_PROBE)
        g_t3_native_flush_ticks=(uint16_t)(sat_time_frc()-native_flush_started);
        const uint16_t native_hud_started=sat_time_frc();
#endif
        T3_PERF_START(hud_started);
        T3_TL(t3_tl_phase(T3_TL_HUD));
#if defined(T3_FLIPBOOK_BURST)
        SAT_PANIC_IF_ERROR(t3_flipbook_burst_draw());
#endif
        if(T3_PERF_MODE!=1 && !SCENE_ON())draw_hud();
        T3_POSE_HELP();
#if defined(T3_VDP1_COVERAGE_PROBE)
        SAT_PANIC_IF_ERROR(t3_coverage_probe_draw());
#endif
#if defined(T3_SLAVE_SIMULATION)
        if(deferred) {
            T3_TL(t3_tl_phase(T3_TL_LIGHT));
#if defined(T3_NATIVE_WAIT_PROBE)
            const uint16_t native_join_started=sat_time_frc();
#endif
            if(g_stage_on_worker)stage_before_join();
#if defined(T3_FIGHTER_LIGHTING)
            /* The Master relights the fighters in slices for as long as the Slave still
             * simulates, or one small slice so that the light never stalls. */
            {
                unsigned slices=0u;
                while(sat_parallel_service()==SAT_OK && !sat_parallel_done(simulation_handle) &&
                      (T3_POSE_HELP(),t3_characters_relight(0)))++slices;
                if(!slices)(void)t3_characters_relight(1);
            }
#endif
            T3_TL(t3_tl_phase(T3_TL_JOIN));
            SAT_PANIC_IF_ERROR(simulation_join(simulation_handle,deferred));
            T3_TL(t3_tl_phase(T3_TL_POST));
            if(g_stage_on_worker) {
                SAT_PANIC_IF_ERROR(stage_sync());
                g_stage_on_worker=0;
            }
#if defined(T3_NATIVE_WAIT_PROBE)
            g_t3_native_join_ticks=(uint16_t)(sat_time_frc()-native_join_started);
#endif
            ++g_t3_slave_sim_frames;
            /* Diagnostics describe the latest committed core. The separate
             * pose tick identifies the older image and bounds its tick lag. */
            t3_move_probe_present();
        }
#if defined(T3_FIGHTER_LIGHTING)
        /* An image without a tick (a frozen scene) still moves the light on. */
        else (void)t3_characters_relight(1);
#endif
        g_t3_slave_sim_pose_lag=g_game.total_ticks-g_t3_slave_sim_pose_tick;
#if defined(T3_ADX_MUSIC)
        adx_service_due();   /* the Slave finished before the Master waited for it */
#endif
#endif
        T3_TL(t3_tl_phase(T3_TL_DIAG));
        if (T3_PERF_MODE!=1 && g_show_profiler) draw_profiler();
        T3_PERF_ADD(hud,hud_started);
#if defined(T3_NATIVE_WAIT_PROBE)
        const uint16_t native_post_started=sat_time_frc();
        g_t3_native_hud_ticks=(uint16_t)(native_post_started-native_hud_started);
#endif
        g_render_work_ms=sat_time_ms()-render_started_ms;
        T3_PERF_START(diagnostics_started);
        {
            const sat_pad_state_t pads[2] = {pad0, pad1};
            publish_diagnostics(work_started_ms, ticks, pads);
        }
        T3_PERF_ADD(diagnostics,diagnostics_started);
#if defined(T3_BENCH)
        bench_update();
#endif
#if defined(T3_EFFECT_RING)
        /* One record per effect image (an image with visible hit particles).
         * The commands and face counts are the ones just published. */
        if(g_t3_prepared_particles.visible) {
#if defined(T3_ORIGINAL_FIGHTER_PROJECTION)
            const uint32_t projections=g_t3_original_projected[0]+g_t3_original_projected[1];
#else
            const uint32_t projections=g_effect_prev_projection;
#endif
            uint32_t rec[EFFECT_RING_FIELDS];
            rec[0]=g_game.total_ticks;
            rec[1]=g_render_submissions;
            rec[2]=g_t3_prepared_particles.count;
            rec[3]=g_t3_prepared_particles.visible;
            rec[4]=g_t3_mixed_ot_faces_last;
            rec[5]=g_t3_mixed_ot_entries_last;
            rec[6]=mixed_ot_frt;
            rec[7]=g_t3_mixed_ot_frt[0];
            rec[8]=g_t3_mixed_ot_frt[1];
            rec[9]=g_t3_mixed_ot_frt[2];
            rec[10]=particle_prepare_frt;
            rec[11]=flush_frt;
            rec[12]=g_t3_diagnostics.commands_used;
            rec[13]=g_t3_diagnostics.faces_submitted;
            rec[14]=ticks;
            rec[15]=projections-g_effect_prev_projection;
            rec[16]=g_t3_mixed_ot_considered_last;
            rec[17]=g_t3_mixed_ot_depth_last;
            rec[18]=g_t3_mixed_ot_cover_particles_frt;
            rec[19]=g_t3_mixed_ot_compose_faces_frt;
            g_effect_prev_projection=projections;
            effect_ring_add(rec);
        }
#endif
        T3_PERF_START(present_started);
        T3_TL(t3_tl_phase(T3_TL_PRESENT));
        const uint32_t end_frame_started=sat_time_ms();
#if defined(T3_RATE_METER)
        const uint32_t meter_end_started=meter_ticks();
#endif
#if defined(T3_VDP2_FLOOR)
        SAT_PANIC_IF_ERROR(t3_stage_vdp2_present());
#if defined(T3_NATIVE_WAIT_PROBE)
        const uint16_t submit_started=sat_time_frc();
#endif
        SAT_PANIC_IF_ERROR(sat_end_frame());
#if defined(T3_NATIVE_WAIT_PROBE)
        g_t3_submit_ticks_last=(uint16_t)(sat_time_frc()-submit_started);
        g_t3_submit_ticks_sum+=g_t3_submit_ticks_last;
        ++g_t3_submit_ticks_count;
#endif
#else
        SAT_PANIC_IF_ERROR(sat_end_frame());
#endif
#if defined(T3_VS_SCREEN)
        /* The second submit waited for the first frame to go on screen. */
        static uint8_t frames_until_visible=2;
        if(frames_until_visible && !--frames_until_visible)SAT_PANIC_IF_ERROR(t3_vs_screen_release());
#endif
        g_end_frame_ms=sat_time_ms()-end_frame_started;
#if defined(T3_RATE_METER)
        {
            const uint32_t done=meter_ticks();
            g_t3_submit_field[sat_vdp1_list_serial()&3u]=sat_field_count();
            g_meter_end+=done-meter_end_started;
            g_meter_all+=done-meter_started;
            ++g_meter_images;
        }
#endif
        T3_TL(t3_tl_frame_end(elapsed,ticks));
#if defined(T3_OVERLAP_VDP1)
        if(overlapping_draw)++g_t3_vdp1_overlap_frames;
#endif
        T3_PERF_ADD(present,present_started);
        T3_PERF_ADD(work,work_started_ms);
        t3_perf_end();
        ++g_render_submissions;
#if defined(T3_NATIVE_WAIT_PROBE)
        {
            const uint16_t ended=sat_time_frc();
            g_t3_native_post_ticks=(uint16_t)(ended-native_post_started);
            const uint16_t duration=(uint16_t)(ended-native_loop_started);
            native_loop_started=ended;
            if(g_game.total_ticks>120u) {
                ++g_t3_hist[duration<7000u?0:duration<7465u?1:duration<8500u?2:3];
                const unsigned k=ticks>=3u?1u:ticks==2u?0u:2u;
                if(ticks>=1u) {
                    const uint32_t phases[6]={g_t3_native_pre_ticks,g_t3_native_prepare_ticks,
                        g_t3_native_flush_ticks,g_t3_native_hud_ticks,g_t3_native_join_ticks,
                        g_t3_native_post_ticks};
                    for(unsigned j=0;j<6;++j)g_t3_by_ticks[k][j]+=phases[j];
                    g_t3_dispatch_sum[k]+=g_t3_dispatch_ticks;
                    const uint32_t own=phases[1]+phases[2]+phases[3]-phases[4]+phases[5];
                    ++g_t3_own_hist[k][own<6000u?0:own<6500u?1:own<7000u?2:own<7465u?3:4];
                    g_t3_duration_sum[k]+=duration;
                    ++g_t3_by_ticks_n[k];
                }
            }
        }
#endif
    }
}
