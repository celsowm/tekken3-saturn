/* The hardware diagnostic disc (T3_HW_DIAGNOSTICS). See docs/HW_DIAGNOSTIC_DISC.md.
 *
 * A player's console showed corrupt movies and a fight with only its VDP2 backdrop, which no emulator
 * reproduces. These pages measure what a photograph can carry back:
 *  - the system page: video standard, VBlank rate, cache state, and a VDP1 test (a red box and VDP1 text)
 *    that the player either sees or does not;
 *  - the CD page: six disc files read with four read strategies, every sector compared with DIAGSUM.BIN
 *    (scripts/make_disc_checksums.py). A damaged sector is described: does it equal a neighbouring sector
 *    (a misplaced read), and how many 16-bit words repeat the word before them (a data port that did not
 *    advance, the SAROO FIFO fault LibSaturn 4eb0270e addresses);
 *  - after each movie, its packet count and signature next to the expected ones.
 * Everything is written on an NBG0 bitmap by the CPU, so the pages stay readable when the VDP1 draws nothing. */
#include "hw_diag.h"

#include <stdint.h>

#include "saturn/app.h"
#include "saturn/color.h"
#include "saturn/font.h"
#include "saturn/hud.h"
#include "saturn/input.h"
#include "saturn/saturn.h"
#include "saturn/sh2.h"
#include "saturn/time.h"
#include "saturn/vdp1.h"
#include "saturn/vdp2.h"
#include "saturn/vdp2_color_offset.h"
#include "saturn/vdp2_layers.h"
#include "saturn/video.h"
#include "version.h"

enum {
    STRIDE = 512, SCREEN_LINES = 224, COLUMNS = 40, ROWS = 28,
    SECTOR = 2048, CHUNK_SECTORS = 16,
    SUM_HEADER = 20, SUM_FILE = 32, SUM_SECTOR = 8, SUM_MOVIE = 24, SUM_MAX = 32768,
    MAX_FILES = 16, MAX_MOVIES = 4, SHIFT_RANGE = 8, NO_SHIFT = 99,
    FILE_TIMEOUT_MS = 20000, WAIT_FLAG_MS = 2000
};

#define WHITE  SAT_RGB555(31, 31, 31)
#define GREY   SAT_RGB555(20, 20, 20)
#define GREEN  SAT_RGB555(8, 31, 8)
#define RED    SAT_RGB555(31, 6, 6)
#define YELLOW SAT_RGB555(31, 31, 4)
#define CYAN   SAT_RGB555(8, 31, 31)

#define VRAM ((volatile uint16_t*)0x25E00000u)
#define CD_HIRQ (*(volatile uint16_t*)SAT_CD_BLOCK_HIRQ)
#define CD_DTR16 (*(volatile uint16_t*)SAT_CD_BLOCK_DTR)
#define CD_DTR32 (*(volatile uint32_t*)SAT_CD_BLOCK_DTR32)

/* ------------------------------------------------------------------ text on the NBG0 bitmap */

static int g_row;

static void con_char(int column, int row, char c, uint16_t color) {
    const uint8_t* rows = sat_font_ascii_8x8_rows(c);
    if (column < 0 || column >= COLUMNS || row < 0 || row >= ROWS) return;
    for (int y = 0; y < 8; ++y) {
        const uint8_t bits = rows != 0 ? rows[y] : 0u;
        volatile uint16_t* out = VRAM + (row * 8 + y) * STRIDE + column * 8;
        for (int x = 0; x < 8; ++x) out[x] = ((bits >> (7 - x)) & 1u) != 0u ? color : 0u;
    }
}

static void con_text(int column, int row, const char* text, uint16_t color) {
    for (; *text != 0 && column < COLUMNS; ++text, ++column) con_char(column, row, *text, color);
}

static void con_line(const char* text, uint16_t color) {
    con_text(1, g_row++, text, color);
}

static void con_clear(void) {
    for (uint32_t i = 0; i < (uint32_t)STRIDE * SCREEN_LINES; ++i) VRAM[i] = 0u;
    g_row = 1;
}

/* Shows the bitmap above everything; black dots (bit 15 clear) are transparent, so a VDP1 test drawn beside
 * the text shows through. */
static void con_show(void) {
    (void)sat_vdp2_color_offset_disable(SAT_VDP2_LAYER_ALL);
    con_clear();
    sat_vdp2_layer_config_t layer;
    sat_vdp2_layer_config_default(SAT_VDP2_NBG0, &layer);
    layer.bitmap = 1u;
    layer.bitmap_size = SAT_VDP2_BITMAP_512X256;
    layer.color_mode = SAT_VDP2_COLOR_MODE_32768;
    layer.priority = 7u;
    layer.transparent = 1u;
    for (unsigned i = 0; i < 4u; ++i) layer.plane_address[i] = 0u;
    SAT_PANIC_IF_ERROR(sat_vdp2_layer_configure(&layer));
    SAT_PANIC_IF_ERROR(sat_vdp2_back_color_set(SAT_COLOR_BLACK));
    SAT_PANIC_IF_ERROR(sat_vdp2_layers_commit());
}

static void con_hide(void) {
    con_clear();
    (void)sat_vdp2_layer_release(SAT_VDP2_NBG0);
    (void)sat_vdp2_layers_commit();
}

/* A tiny string builder: no printf in this program. */
typedef struct {
    char text[COLUMNS + 1];
    int length;
} line_t;

static void put(line_t* line, const char* text) {
    while (*text != 0 && line->length < COLUMNS) line->text[line->length++] = *text++;
    line->text[line->length] = 0;
}

static void put_u32(line_t* line, uint32_t value) {
    char digits[11];
    int n = 0;
    do { digits[n++] = (char)('0' + value % 10u); value /= 10u; } while (value != 0u);
    while (n > 0 && line->length < COLUMNS) line->text[line->length++] = digits[--n];
    line->text[line->length] = 0;
}

static void put_hex(line_t* line, uint32_t value, int digits) {
    static const char hex[] = "0123456789ABCDEF";
    for (int shift = (digits - 1) * 4; shift >= 0 && line->length < COLUMNS; shift -= 4)
        line->text[line->length++] = hex[(value >> shift) & 15u];
    line->text[line->length] = 0;
}

static void put_signed(line_t* line, int value) {
    put(line, value < 0 ? "-" : "+");
    put_u32(line, (uint32_t)(value < 0 ? -value : value));
}

static void put_label(line_t* line, const char* label, uint32_t value) {
    put(line, label);
    put(line, " ");
    put_u32(line, value);
}

static line_t line_of(const char* text) {
    line_t line = {{0}, 0};
    put(&line, text);
    return line;
}

/* ------------------------------------------------------------------ frames and the pad */

static sat_ascii_font_t g_font;
static sat_hud_t g_hud;
static uint8_t g_hud_ready;

/* Shows frames until START is pressed and released. With `vdp1_test`, each frame draws the VDP1 test at the right
 * of the screen, where the text leaves room. */
static void wait_start(int vdp1_test) {
    for (;;) {
        sat_pad_state_t pad = {0};
        SAT_PANIC_IF_ERROR(sat_app_frame_begin(SAT_COLOR_BLACK, SAT_COLOR_BLACK, &pad));
        if (vdp1_test) {
            (void)sat_draw_rect_screen(248, 40, 56, 40, RED);
            if (g_hud_ready) (void)sat_hud_text(&g_hud, "VDP1 OK", 248, 88);
        }
        SAT_PANIC_IF_ERROR(sat_app_frame_end());
        if ((pad.pressed & SAT_PAD_START) != 0u) break;
    }
    do {
        SAT_PANIC_IF_ERROR(sat_wait_vblank());
        SAT_PANIC_IF_ERROR(sat_input_poll());
    } while (((sat_pad_held_port(0) | sat_pad_held_port(1)) & SAT_PAD_START) != 0u);
}

/* ------------------------------------------------------------------ CRC-32 (zlib's) */

static uint32_t g_crc_table[256];

static void crc_init(void) {
    for (uint32_t n = 0; n < 256u; ++n) {
        uint32_t c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1u) != 0u ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        g_crc_table[n] = c;
    }
}

static uint32_t crc32(const uint8_t* data, uint32_t bytes) {
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < bytes; ++i) c = g_crc_table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* ------------------------------------------------------------------ DIAGSUM.BIN */

static uint8_t g_sum[SUM_MAX] __attribute__((aligned(4)));
static uint32_t g_files, g_sectors, g_movies, g_sum_tries;
static uint8_t g_sum_ok;

static uint32_t be32(const uint8_t* p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static const uint8_t* sum_file(uint32_t i) { return g_sum + SUM_HEADER + i * SUM_FILE; }
static const uint8_t* sum_sector(uint32_t i) { return g_sum + SUM_HEADER + g_files * SUM_FILE + i * SUM_SECTOR; }
static const uint8_t* sum_movie(uint32_t i) {
    return g_sum + SUM_HEADER + g_files * SUM_FILE + g_sectors * SUM_SECTOR + i * SUM_MOVIE;
}

static void load_sums(sat_cdfs_volume_t* volume) {
    sat_cdfs_file_t file;
    g_sum_ok = 0;
    if (sat_cdfs_lookup(volume, "DIAGSUM.BIN", &file) != SAT_OK || file.size < SUM_HEADER + 4u || file.size > SUM_MAX)
        return;
    for (g_sum_tries = 1; g_sum_tries <= 3u && !g_sum_ok; ++g_sum_tries) {
        uint32_t read = 0;
        if (sat_cdfs_read_at(volume, &file, 0, g_sum, file.size, &read) != SAT_OK || read != file.size) continue;
        if (be32(g_sum) != 0x54334453u || be32(g_sum + 4) != 0x554D3031u) continue;   /* 'T3DSUM01' */
        if (crc32(g_sum, file.size - 4u) != be32(g_sum + file.size - 4u)) continue;
        g_files = be32(g_sum + 8);
        g_sectors = be32(g_sum + 12);
        g_movies = be32(g_sum + 16);
        if (g_files > MAX_FILES || g_movies > MAX_MOVIES ||
            SUM_HEADER + g_files * SUM_FILE + g_sectors * SUM_SECTOR + g_movies * SUM_MOVIE + 4u != file.size) continue;
        g_sum_ok = 1;
    }
    if (g_sum_ok) --g_sum_tries;
}

/* ------------------------------------------------------------------ the read strategies */

typedef struct {
    const char* name;
    uint8_t raw;        /* 0: LibSaturn's sat_cd_block_read_sectors, as the game reads */
    uint8_t wide;       /* 32-bit data port reads, else 16-bit */
    uint8_t per_command;/* sectors asked of one Get Then Delete Sector Data */
    uint8_t settle;     /* wait about 0.3 ms after DRDY before reading the port */
} strategy_t;

static const strategy_t kStrategies[] = {
    {"A GAME (LIBSATURN)", 0, 1, 1, 0},
    {"B 1 SECTOR, 16-BIT", 1, 0, 1, 0},
    {"C 1 SECTOR, 32-BIT, WAIT", 1, 1, 1, 1},
    {"D 16 SECTORS, 32-BIT", 1, 1, 16, 0},
};
enum { STRATEGIES = sizeof kStrategies / sizeof kStrategies[0] };

typedef struct {
    uint32_t ms, checked, bad, bad_files, timeouts;
    sat_result_t error;
    int first_file, first_sector, shift;
    uint32_t repeats_seen, repeats_expected;
} outcome_t;

static uint8_t g_buffer[CHUNK_SECTORS * SECTOR] __attribute__((aligned(4)));

static uint32_t repeated_words(const uint8_t* data, uint32_t bytes) {
    uint32_t n = 0;
    for (uint32_t i = 2; i + 1u < bytes; i += 2u)
        if (data[i] == data[i - 2u] && data[i + 1u] == data[i - 1u]) ++n;
    return n;
}

/* Compares sector `index` (within file `file`) with the table. */
static void check_sector(outcome_t* out, uint32_t file, uint32_t index, const uint8_t* data, uint8_t* file_bad) {
    const uint8_t* entry = sum_file(file);
    const uint32_t size = be32(entry + 16), first = be32(entry + 24), count = be32(entry + 28);
    const uint32_t bytes = (index + 1u) * SECTOR <= size ? SECTOR : size - index * SECTOR;
    const uint32_t crc = crc32(data, bytes);
    ++out->checked;
    if (crc == be32(sum_sector(first + index))) return;
    ++out->bad;
    *file_bad = 1;
    if (out->first_file >= 0) return;
    out->first_file = (int)file;
    out->first_sector = (int)index;
    out->repeats_seen = repeated_words(data, bytes);
    out->repeats_expected = (uint32_t)(sum_sector(first + index)[4] << 8 | sum_sector(first + index)[5]);
    for (int d = -SHIFT_RANGE; d <= SHIFT_RANGE; ++d) {
        const int other = (int)index + d;
        if (d == 0 || other < 0 || other >= (int)count) continue;
        if (be32(sum_sector(first + (uint32_t)other)) == crc) { out->shift = d; break; }
    }
}

static sat_result_t command(sat_cd_block_t* block, uint16_t c1, uint16_t c2, uint16_t c3, uint16_t c4,
                            uint16_t* out_cr4) {
    const uint16_t words[4] = {c1, c2, c3, c4};
    uint16_t answer[4] = {0, 0, 0, 0};
    SAT_TRY(sat_cd_block_command(block, words, answer));
    if ((answer[0] >> 8) == 0xFFu) return SAT_ERR_IO;
    if (out_cr4 != 0) *out_cr4 = answer[3];
    return SAT_OK;
}

static sat_result_t wait_flag(uint16_t flag, uint32_t ms) {
    const uint32_t start = sat_time_ms();
    while ((CD_HIRQ & flag) == 0u)
        if (sat_time_ms() - start >= ms) return SAT_ERR_TIMEOUT;
    return SAT_OK;
}

/* The same start as LibSaturn's start_play: selectors reset, then Play from `lba` for `sectors`. */
static sat_result_t raw_start(sat_cd_block_t* block, uint32_t lba, uint32_t sectors) {
    static const uint16_t kSetup[3] = {0x6000u, 0x4800u, 0x3000u};
    for (unsigned i = 0; i < 3u; ++i) {
        CD_HIRQ = (uint16_t)~SAT_CD_BLOCK_HIRQ_ESEL;
        SAT_TRY(command(block, kSetup[i], 0, 0, 0, 0));
        SAT_TRY(wait_flag(SAT_CD_BLOCK_HIRQ_ESEL, WAIT_FLAG_MS));
    }
    CD_HIRQ = (uint16_t)~(SAT_CD_BLOCK_HIRQ_PEND | SAT_CD_BLOCK_HIRQ_CSCT);
    const uint32_t fad = lba + 150u;
    return command(block, (uint16_t)(0x1080u | (fad >> 16 & 0xFFu)), (uint16_t)fad,
                   (uint16_t)(0x0080u | (sectors >> 16 & 0xFFu)), (uint16_t)sectors, 0);
}

static sat_result_t raw_take(sat_cd_block_t* block, const strategy_t* s, uint8_t* destination, uint32_t take) {
    CD_HIRQ = (uint16_t)~SAT_CD_BLOCK_HIRQ_DRDY;
    SAT_TRY(command(block, 0x6300u, 0, 0, (uint16_t)take, 0));
    SAT_TRY(wait_flag(SAT_CD_BLOCK_HIRQ_DRDY, WAIT_FLAG_MS));
    if (s->settle)
        for (volatile uint32_t i = 0; i < 2000u; ++i) {}
    const uint32_t bytes = take * SECTOR;
    if (s->wide) {
        uint32_t* out = (uint32_t*)destination;
        for (uint32_t i = 0; i < bytes / 4u; ++i) out[i] = CD_DTR32;
    } else {
        uint16_t* out = (uint16_t*)destination;
        for (uint32_t i = 0; i < bytes / 2u; ++i) out[i] = CD_DTR16;
    }
    return command(block, 0x0600u, 0, 0, 0, 0);
}

static sat_result_t read_file_raw(sat_cd_block_t* block, const strategy_t* s, const sat_cdfs_file_t* file,
                                  uint32_t index, outcome_t* out, uint8_t* file_bad) {
    const uint32_t sectors = (file->size + SECTOR - 1u) / SECTOR;
    SAT_TRY(raw_start(block, file->extent_lba, sectors));
    const uint32_t start = sat_time_ms();
    uint32_t done = 0;
    while (done < sectors) {
        uint16_t ready = 0;
        SAT_TRY(command(block, 0x5100u, 0, 0, 0, &ready));
        if (ready == 0u) {
            if (sat_time_ms() - start >= FILE_TIMEOUT_MS) return SAT_ERR_TIMEOUT;
            CD_HIRQ = (uint16_t)~SAT_CD_BLOCK_HIRQ_CSCT;
            (void)wait_flag(SAT_CD_BLOCK_HIRQ_CSCT, 50u);
            continue;
        }
        uint32_t take = ready;
        if (take > sectors - done) take = sectors - done;
        if (take > s->per_command) take = s->per_command;
        if (take > CHUNK_SECTORS) take = CHUNK_SECTORS;
        SAT_TRY(raw_take(block, s, g_buffer, take));
        for (uint32_t i = 0; i < take; ++i) check_sector(out, index, done + i, g_buffer + i * SECTOR, file_bad);
        done += take;
    }
    return SAT_OK;
}

static sat_result_t read_file_library(sat_cd_block_t* block, const sat_cdfs_file_t* file, uint32_t index,
                                      outcome_t* out, uint8_t* file_bad) {
    const uint32_t sectors = (file->size + SECTOR - 1u) / SECTOR;
    for (uint32_t done = 0; done < sectors;) {
        uint32_t take = sectors - done;
        if (take > CHUNK_SECTORS) take = CHUNK_SECTORS;
        SAT_TRY(sat_cd_block_read_sectors(block, file->extent_lba + done, take, g_buffer));
        for (uint32_t i = 0; i < take; ++i) check_sector(out, index, done + i, g_buffer + i * SECTOR, file_bad);
        done += take;
    }
    return SAT_OK;
}

static void run_strategy(sat_cdfs_volume_t* volume, sat_cd_block_t* block, const strategy_t* s, outcome_t* out) {
    *out = (outcome_t){0, 0, 0, 0, 0, SAT_OK, -1, -1, NO_SHIFT, 0, 0};
    const uint32_t start = sat_time_ms();
    for (uint32_t f = 0; f < g_files; ++f) {
        char name[17];
        for (int i = 0; i < 16; ++i) name[i] = (char)sum_file(f)[i];
        name[16] = 0;
        sat_cdfs_file_t file;
        sat_result_t status = sat_cdfs_lookup(volume, name, &file);
        uint8_t file_bad = 0;
        if (status == SAT_OK && file.size != be32(sum_file(f) + 16)) status = SAT_ERR_IO;
        if (status == SAT_OK)
            status = s->raw ? read_file_raw(block, s, &file, f, out, &file_bad)
                            : read_file_library(block, &file, f, out, &file_bad);
        if (status != SAT_OK) {
            if (out->error == SAT_OK) out->error = status;
            if (status == SAT_ERR_TIMEOUT) ++out->timeouts;
            file_bad = 1;
        }
        out->bad_files += file_bad;
    }
    out->ms = sat_time_ms() - start;
}

/* ------------------------------------------------------------------ pages */

static void system_page(void) {
    con_show();
    con_line("TEKKEN 3 SATURN " T3_VERSION " HW DIAGNOSTIC", YELLOW);
    con_line("PHOTOGRAPH EVERY PAGE", YELLOW);
    ++g_row;
    line_t line = line_of(sat_video_is_pal() ? "VIDEO PAL " : "VIDEO NTSC ");
    put_label(&line, "HZ", sat_video_refresh_hz());
    con_line(line.text, WHITE);
    uint32_t start = sat_time_ms(), vblanks = 0;
    while (sat_time_ms() - start < 1000u) {
        if (sat_wait_vblank() != SAT_OK) break;
        ++vblanks;
    }
    line = line_of("VBLANKS IN 1 S");
    put(&line, " ");
    put_u32(&line, vblanks);
    con_line(line.text, vblanks > 45u && vblanks < 65u ? WHITE : RED);
    line = line_of("CACHE M START ");
    put_hex(&line, sat_sh2_cache_control_at_start(0), 2);
    put(&line, " NOW ");
    put_hex(&line, sat_sh2_cache_control(), 2);
    con_line(line.text, WHITE);
    line = line_of("CACHE S START ");
    put_hex(&line, sat_sh2_cache_control_at_start(1), 2);
    con_line(line.text, WHITE);
    if (g_sum_ok) {
        line = line_of("DIAGSUM OK, TRIES ");
        put_u32(&line, g_sum_tries);
        con_line(line.text, g_sum_tries == 1u ? GREEN : YELLOW);
    } else {
        con_line("DIAGSUM UNREADABLE", RED);
    }
    ++g_row;
    con_line("VDP1 TEST, RIGHT SIDE:", CYAN);
    con_line(" RED BOX + 'VDP1 OK' TEXT", CYAN);
    con_line(" BOTH SEEN = VDP1 DRAWS", CYAN);
    con_line(" BOX ONLY = NO VDP1 TEXTURES", CYAN);
    con_line(" NOTHING = VDP1 DRAWS NOTHING", CYAN);
    g_row = ROWS - 2;
    con_line(g_sum_ok ? "START: CD TEST (ABOUT 2 MINUTES)" : "START: CONTINUE", YELLOW);
    wait_start(1);
}

static void report_strategy(const strategy_t* s, const outcome_t* o) {
    line_t line = line_of(s->name);
    put(&line, " ");
    put_u32(&line, o->ms);
    put(&line, "MS");
    con_line(line.text, o->bad == 0u && o->error == SAT_OK ? GREEN : RED);
    line = line_of("  BAD ");
    put_u32(&line, o->bad);
    put(&line, "/");
    put_u32(&line, o->checked);
    put(&line, " FILES ");
    put_u32(&line, o->bad_files);
    put(&line, "/");
    put_u32(&line, g_files);
    if (o->error != SAT_OK) {
        put(&line, " ERR ");
        put_signed(&line, (int)o->error);
    }
    con_line(line.text, WHITE);
    if (o->first_file < 0) return;
    line = line_of("  ");
    char name[13];
    for (int i = 0; i < 12; ++i) name[i] = (char)sum_file((uint32_t)o->first_file)[i];
    name[12] = 0;
    put(&line, name);
    put(&line, " S");
    put_u32(&line, (uint32_t)o->first_sector);
    if (o->shift != NO_SHIFT) {
        put(&line, " SHIFT");
        put_signed(&line, o->shift);
    }
    put(&line, " REP ");
    put_u32(&line, o->repeats_seen);
    put(&line, "/");
    put_u32(&line, o->repeats_expected);
    con_line(line.text, WHITE);
}

static void cd_page(sat_cdfs_volume_t* volume, sat_cd_block_t* block) {
    static outcome_t outcomes[STRATEGIES];
    con_show();
    con_line("CD READ TEST", YELLOW);
    line_t line = line_of("FILES ");
    put_u32(&line, g_files);
    put(&line, " SECTORS ");
    put_u32(&line, g_sectors);
    put(&line, " PER STRATEGY");
    con_line(line.text, WHITE);
    for (unsigned i = 0; i < STRATEGIES; ++i) {
        const int row = g_row;
        line = line_of(kStrategies[i].name);
        put(&line, " ...");
        con_line(line.text, GREY);
        (void)sat_wait_vblank();
        run_strategy(volume, block, &kStrategies[i], &outcomes[i]);
        for (int c = 0; c < COLUMNS; ++c) con_char(c, row, ' ', 0);
        g_row = row;
        report_strategy(&kStrategies[i], &outcomes[i]);
    }
    ++g_row;
    con_line("BAD=SECTORS WRONG  S=FIRST BAD SECTOR", GREY);
    con_line("SHIFT=EQUALS A NEIGHBOUR SECTOR", GREY);
    con_line("REP=REPEATED WORDS SEEN/EXPECTED", GREY);
    g_row = ROWS - 2;
    con_line("START: MOVIES", YELLOW);
    wait_start(0);
}

void t3_hw_diag_run(sat_cdfs_volume_t* volume, sat_cd_block_t* block) {
    crc_init();
    g_hud_ready = sat_hud_init_default(&g_hud, &g_font) == SAT_OK;
    load_sums(volume);
    system_page();
    if (g_sum_ok) cd_page(volume, block);
    con_hide();
}

void t3_hw_diag_movie_report(const char* name, sat_result_t status, const sat_movie_stats_t* stats, uint8_t skipped) {
    uint32_t packets = 0, hash = 0;
    int known = 0;
    for (uint32_t i = 0; g_sum_ok && i < g_movies; ++i) {
        const uint8_t* m = sum_movie(i);
        int same = 1;
        for (int c = 0; c < 16 && same; ++c) {
            if ((char)m[c] != name[c]) same = 0;
            if (name[c] == 0) break;
        }
        if (same) { packets = be32(m + 16); hash = be32(m + 20); known = 1; break; }
    }
    con_show();
    line_t line = line_of("MOVIE ");
    put(&line, name);
    con_line(line.text, YELLOW);
    ++g_row;
    line = line_of("STATUS ");
    put_signed(&line, (int)status);
    con_line(line.text, status == SAT_OK ? GREEN : RED);
    line = line_of("PACKETS ");
    put_u32(&line, stats->packets_checked);
    if (known) { put(&line, " EXPECTED "); put_u32(&line, packets); }
    con_line(line.text, WHITE);
    line = line_of("HASH ");
    put_hex(&line, stats->packet_hash, 8);
    if (known) { put(&line, " EXPECTED "); put_hex(&line, hash, 8); }
    con_line(line.text, WHITE);
    if (known) {
        const int match = stats->packets_checked == packets && stats->packet_hash == hash;
        con_line(match ? "DATA MATCHES THE DISC" : "DATA DIFFERS FROM THE DISC", match ? GREEN : RED);
    }
    line = line_of("ENDED BY START ");
    put(&line, skipped != 0u ? "YES" : "NO");
    con_line(line.text, skipped != 0u ? YELLOW : WHITE);
    ++g_row;
    static const char* const kLabels[] = {"CD ERR", "PKT ERR", "VIDEO ERR", "AUDIO ERR", "ERR FRAME", "ERR CODE",
                                          "STARVED", "SKIPPED", "RING LOW", "WORK MAX US"};
    const uint32_t values[] = {stats->cd_errors, stats->packet_errors, stats->video_errors, stats->audio_errors,
                               stats->last_error_frame,
                               (uint32_t)(stats->last_error_code < 0 ? -stats->last_error_code
                                                                     : stats->last_error_code),
                               stats->starved_fields, stats->frames_skipped, stats->ring_low_sectors,
                               stats->work_max_us};
    for (unsigned i = 0; i < sizeof values / sizeof values[0]; ++i) {
        line = line_of(kLabels[i]);
        put(&line, " ");
        put_u32(&line, values[i]);
        con_line(line.text, WHITE);
    }
    g_row = ROWS - 2;
    con_line("START: CONTINUE", YELLOW);
    wait_start(0);
    con_hide();
}
