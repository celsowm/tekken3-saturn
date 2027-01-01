/* The boot intro (INTRO.BIN): the LibSaturn logo movie, then the original's opening movie.
 *
 * Both are movie files played by LibSaturn's sat_movie_play (saturn/movie.h): Cinepak pictures and IMA ADPCM sound
 * read from the disc once, decoded by the SH-2s, shown on a 15-bit VDP2 bitmap flipped in VBlank. LSINTRO.MOV is
 * LibSaturn's own (share/libsaturn/assets/movies/libsaturn_intro.mov); INTRO.MOV is made from the owner's disc by
 * scripts/pack_intro_video.py. Either may be missing. START ends the whole intro; the title program (MENU.BIN)
 * follows. main.c starts this program only when the disc has it.
 *
 * After the tenth arcade fight main.c starts it again with PHASE_ENDING: it then plays the winner's ending,
 * ENDnn.MOV (scripts/pack_ending_movies.py), and hands the same argument to MENU.BIN for the closing screen. */
#include <stdint.h>

#include "saturn/dma.h"
#include "saturn/app.h"
#include "saturn/audio.h"
#include "saturn/exec.h"
#if defined(T3_MOVIE_DIAGNOSTICS) && !defined(T3_HW_DIAGNOSTICS)
#include "saturn/hud.h"
#endif
#ifdef T3_HW_DIAGNOSTICS
/* The hardware diagnostic disc: its pages first, and every movie's report on a VDP2 page (hw_diag.c). */
#include "hw_diag.h"
/* Both call sites have a `skipped` flag in scope; the report prints it (a START press ends a movie with status 0). */
#define movie_report(name, status, stats) t3_hw_diag_movie_report(name, status, stats, skipped)
#endif
#include "saturn/input.h"
#include "saturn/movie.h"
#include "saturn/saturn.h"
#include "saturn/vdp2_color_offset.h"
#include "saturn/video.h"
#include "arcade_ladder.h"
#if defined(T3_ARCADE_CART)
#include "arcade_cart.h"
#endif
#include "boot_arg.h"
#include "disc.h"
#include "trace.h"

enum { SCREEN_W = 320, SCREEN_H = 224, FADE_IN_FIELDS = 10, FADE_OUT_FIELDS = 20 };

static sat_movie_player_t g_player;

#if defined(T3_MOVIE_DIAGNOSTICS) && !defined(T3_HW_DIAGNOSTICS)
static sat_ascii_font_t g_movie_font;
static sat_hud_t g_movie_hud;

/* This page deliberately appears after EACH movie, including the identical LibSaturn example
 * LSINTRO.MOV. Photograph it on SAROO and compare HASH/PACKETS with the Mac's expected-hashes.txt.
 * An unmodified player cannot prove that the bytes from the CD interface matched the file. */
static void movie_report(const char* name, sat_result_t status, const sat_movie_stats_t* stats) {
    SAT_PANIC_IF_ERROR(sat_vdp2_color_offset_disable(SAT_VDP2_LAYER_ALL));
    SAT_PANIC_IF_ERROR(sat_hud_init_default(&g_movie_hud, &g_movie_font));
    for (;;) {
        sat_pad_state_t pad = {0};
        SAT_PANIC_IF_ERROR(sat_app_frame_begin(SAT_COLOR_BLACK, SAT_COLOR_BLACK, &pad));
        sat_hud_reset_cursor(&g_movie_hud, 8, 22);
        (void)sat_hud_text(&g_movie_hud, name, 8, 4);
        (void)sat_hud_line(&g_movie_hud, "STATUS", (uint32_t)(status < 0 ? -status : status));
        (void)sat_hud_line(&g_movie_hud, "PACKETS", stats->packets_checked);
        (void)sat_hud_line(&g_movie_hud, "HASH", stats->packet_hash);
        (void)sat_hud_line(&g_movie_hud, "CD ERR", stats->cd_errors);
        (void)sat_hud_line(&g_movie_hud, "PKT ERR", stats->packet_errors);
        (void)sat_hud_line(&g_movie_hud, "VIDEO ERR", stats->video_errors);
        (void)sat_hud_line(&g_movie_hud, "AUDIO ERR", stats->audio_errors);
        (void)sat_hud_line(&g_movie_hud, "ERR FRAME", stats->last_error_frame);
        (void)sat_hud_line(&g_movie_hud, "ERR CODE", (uint32_t)(stats->last_error_code < 0
                                                     ? -stats->last_error_code : stats->last_error_code));
        (void)sat_hud_line(&g_movie_hud, "STARVED", stats->starved_fields);
        (void)sat_hud_line(&g_movie_hud, "SKIPPED", stats->frames_skipped);
        (void)sat_hud_line(&g_movie_hud, "RING LOW", stats->ring_low_sectors);
        (void)sat_hud_line(&g_movie_hud, "WORK MAX US", stats->work_max_us);
        (void)sat_hud_text(&g_movie_hud, "START NEXT", 8, 202);
        SAT_PANIC_IF_ERROR(sat_app_frame_end());
        if ((pad.pressed & SAT_PAD_START) != 0u) {
            /* sat_movie_play checks HELD, not PRESSED; do not carry this START into the next clip. */
            do {
                SAT_PANIC_IF_ERROR(sat_wait_vblank());
                SAT_PANIC_IF_ERROR(sat_input_poll());
            } while (((sat_pad_held_port(0) | sat_pad_held_port(1)) & SAT_PAD_START) != 0u);
            break;
        }
    }
}
#endif

/* The ending's file, ENDnn.MOV for movie n of t3_arcade_ending (ending.ovl's lookup table). */
static void ending_name(unsigned movie, char name[10]) {
    const char text[10] = {'E', 'N', 'D', (char)('0' + movie / 10u % 10u), (char)('0' + movie % 10u),
                           '.', 'M', 'O', 'V', 0};
    __builtin_memcpy(name, text, sizeof text);
}

#ifndef T3_TEST_SKIP_INTRO
#define T3_TEST_SKIP_INTRO 0
#endif

/* Each movie picture reaches VDP2 VRAM through CPU stores, not SCU DMA: on a SAROO the DMA path showed static
 * for the whole intro while two emulators played it correctly (docs/HW_DIAGNOSTIC_DISC.md). Set to 0 for DMA. */
#ifndef T3_MOVIE_CPU_COPY
#define T3_MOVIE_CPU_COPY 1
#endif

int main(void) {
    static const char* const kMovies[] = {"LSINTRO.MOV", "INTRO.MOV"};
    sat_video_config_t video = {SCREEN_W, SCREEN_H, SAT_VIDEO_AUTO, 0};
    sat_cdfs_volume_t* volume;
    sat_cd_block_t* block;
    const sat_movie_play_options_t options = {SAT_PAD_START, FADE_IN_FIELDS, FADE_OUT_FIELDS, 0, T3_MOVIE_CPU_COPY, {0, 0}};

    SAT_PANIC_IF_ERROR(sat_init(&video));
#if defined(T3_ARCADE_CART)
    if(!t3_arcade_cart_probe()) {
        sat_ascii_font_t font={0};
        sat_hud_t hud={0};
        SAT_PANIC_IF_ERROR(sat_hud_init_default(&hud,&font));
        t3_arcade_cart_error(&hud);
    }
#endif
#if defined(T3_NO_SCU_DMA)
    sat_dma_set_enabled(0);   /* TEMPORARY: a console test showed SCU DMA writes landing wrong */
#endif
#ifdef T3_TRACE
    saturn_debug_trace_reset();
#endif
    SAT_PANIC_IF_ERROR(sat_audio_init());
    SAT_PANIC_IF_ERROR(t3_disc_volume(&volume));
    SAT_PANIC_IF_ERROR(t3_disc_block(&block));
    uint8_t arg[SAT_EXEC_ARG_MAX];
    uint32_t arg_bytes = 0;
    if (sat_exec_arg(arg, sizeof arg, &arg_bytes) == SAT_OK && arg_bytes == BOOT_ARG_BYTES &&
        arg[ARG_PHASE] == PHASE_THEATER) {
        /* THEATER: the one movie the menu chose, then the menu's page again with the same argument. */
        char name[10];
        uint8_t skipped = 0;
        const unsigned movie = arg[ARG_PICK0] & ARG_PICK_ID;
        ending_name(movie, name);
        (void)sat_movie_play(&g_player, volume, block, movie == THEATER_OPENING ? "INTRO.MOV" : name, &options, &skipped, 0);
        SAT_PANIC_IF_ERROR(sat_exec(volume, "MENU.BIN", arg, BOOT_ARG_BYTES));
        for (;;) {}
    }
    if (sat_exec_arg(arg, sizeof arg, &arg_bytes) == SAT_OK && arg_bytes == BOOT_ARG_BYTES &&
        arg[ARG_PHASE] == PHASE_ENDING) {
        char name[10];
        uint8_t skipped = 0;
        const unsigned character = arg[ARG_PICK0] & ARG_PICK_ID, costume = arg[ARG_PICK0] >> ARG_COSTUME_SHIFT;
        const unsigned movie = t3_arcade_ending(character, costume);
        ending_name(movie, name);
#if defined(T3_MOVIE_DIAGNOSTICS) || defined(T3_HW_DIAGNOSTICS)
        sat_movie_stats_t movie_stats = {0};
        sat_result_t movie_status = sat_movie_play(&g_player, volume, block, name, &options,
                                                   &skipped, &movie_stats);
        movie_report(name, movie_status, &movie_stats);
#else
        sat_result_t movie_status = sat_movie_play(&g_player, volume, block, name, &options, &skipped, 0);
#endif
        if (movie_status == SAT_ERR_NOT_FOUND && movie != t3_arcade_ending(character, 0u)) {
            /* A disc without the costume's ending plays the character's own. */
            ending_name(t3_arcade_ending(character, 0u), name);
            (void)sat_movie_play(&g_player, volume, block, name, &options, &skipped, 0);
        }
        SAT_PANIC_IF_ERROR(sat_exec(volume, "MENU.BIN", arg, BOOT_ARG_BYTES));
        for (;;) {}
    }
#ifdef T3_HW_SOUND_TEST
    t3_hw_sound_run(volume, block, &g_player, &options);
#elif defined(T3_HW_DIAGNOSTICS)
    t3_hw_diag_run(volume, block);
#endif
    /* T3_TEST_SKIP_INTRO (measurement builds): the disc keeps both movies, the cold boot goes to the title. */
    for (unsigned i = 0; !T3_TEST_SKIP_INTRO && i < sizeof kMovies / sizeof kMovies[0]; ++i) {
        sat_cdfs_file_t file;
        uint8_t skipped = 0;
        if (sat_cdfs_lookup(volume, kMovies[i], &file) != SAT_OK) continue;
#if defined(T3_HW_DIAGNOSTICS)
        /* Every movie plays and reports, whatever the one before it did. */
        sat_movie_stats_t movie_stats = {0};
        const sat_result_t movie_status = sat_movie_play(&g_player, volume, block, kMovies[i],
                                                         &options, &skipped, &movie_stats);
        movie_report(kMovies[i], movie_status, &movie_stats);
        continue;
#elif defined(T3_MOVIE_DIAGNOSTICS)
        sat_movie_stats_t movie_stats = {0};
        const sat_result_t movie_status = sat_movie_play(&g_player, volume, block, kMovies[i],
                                                         &options, &skipped, &movie_stats);
        movie_report(kMovies[i], movie_status, &movie_stats);
        if (movie_status != SAT_OK) break;
#else
        const sat_result_t movie_status = sat_movie_play(&g_player, volume, block, kMovies[i],
                                                         &options, &skipped, 0);
        if (movie_status != SAT_OK) break;
#endif
#ifdef T3_TRACE
        if (skipped) saturn_debug_trace("INTRO GOT SKIP", (int32_t)i);
#endif
        if (skipped) break;
    }
    T3TRACE("EXEC MENU.BIN", 0);
    const uint8_t title[BOOT_ARG_BYTES] = {PHASE_TITLE, 0, 1};
    SAT_PANIC_IF_ERROR(sat_exec(volume, "MENU.BIN", title, sizeof title));
    for (;;) {}
}
