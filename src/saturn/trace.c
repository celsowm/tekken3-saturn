/* TEMPORARY (T3_TRACE): prints each step after a skipped movie on screen, to find where a SAROO console stops.
 * It writes VDP2 registers and VRAM directly, so a line shows whatever state the program left the display in. */
#include <stdint.h>
#include "saturn/font.h"

#define REG(o) (*(volatile uint16_t*)(0x25F80000u + (o)))
#define VRAM ((volatile uint16_t*)0x25E00000u)
/* The next row, kept in VRAM past the picture so that it survives sat_exec. */
#define ROW (*(volatile uint16_t*)0x25E78000u)

enum { STRIDE = 512, LINES = 224, COLS = 40, ROWS = 28 };

static void show(void) {
    static const uint16_t kRegs[][2] = {
        {0x00E, 0x1000}, {0x010, 0x4444}, {0x012, 0x4444}, {0x014, 0x4444}, {0x016, 0x4444},
        {0x018, 0xFFFF}, {0x01A, 0xFFFF}, {0x01C, 0xFFFF}, {0x01E, 0xFFFF}, {0x022, 0}, {0x028, 0x0032},
        {0x02C, 0}, {0x03C, 0}, {0x070, 0}, {0x072, 0}, {0x074, 0}, {0x076, 0}, {0x078, 1}, {0x07A, 0},
        {0x07C, 1}, {0x07E, 0}, {0x098, 0}, {0x0D0, 0}, {0x0E0, 0}, {0x0EC, 0}, {0x0F0, 0}, {0x0F2, 0},
        {0x0F4, 0}, {0x0F6, 0}, {0x0F8, 7}, {0x0FA, 0}, {0x0FC, 0}, {0x110, 0}, {0x020, 0x0101},
        {0x000, 0x8000}};
    for (unsigned i = 0; i < sizeof kRegs / sizeof kRegs[0]; ++i) REG(kRegs[i][0]) = kRegs[i][1];
}

static void put_char(int column, int row, char c) {
    const uint8_t* rows = sat_font_ascii_8x8_rows(c >= 'a' && c <= 'z' ? (char)(c - 32) : c);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            VRAM[(row * 8 + y) * STRIDE + column * 8 + x] =
                rows != 0 && ((rows[y] >> (7 - x)) & 1u) != 0u ? 0xFFFFu : 0x8000u;
}

void saturn_debug_trace_reset(void) {
    for (uint32_t i = 0; i < (uint32_t)STRIDE * LINES; ++i) VRAM[i] = 0x8000u;
    ROW = 0;
}

/* One 20-column cell: the label, then the value in decimal or as eight hex digits. */
static void cell(int row, int left, const char* text, uint32_t value, int hex) {
    char digits[12];
    int n = 0, column = 0;
    const int negative = !hex && (int32_t)value < 0;
    uint32_t magnitude = negative ? 0u - value : value;
    do { digits[n++] = "0123456789ABCDEF"[magnitude % (hex ? 16u : 10u)]; magnitude /= hex ? 16u : 10u; }
    while (magnitude != 0u || (hex && n < 8));
    if (negative) digits[n++] = '-';
    while (*text != 0 && column < COLS / 2 - n - 1) put_char(left + column++, row, *text++);
    put_char(left + column++, row, ' ');
    while (n > 0) put_char(left + column++, row, digits[--n]);
    while (column < COLS / 2) put_char(left + column++, row, ' ');
}

static void next(const char* text, uint32_t value, int hex) {
    /* Two columns of 28 rows; wraps around when full. */
    const unsigned at = ROW % (2u * ROWS);
    cell((int)(at % ROWS), (int)(at / ROWS) * (COLS / 2), text, value, hex);
    ROW = (uint16_t)(at + 1u);
    show();
}

void saturn_debug_trace(const char* text, int32_t value) { next(text, (uint32_t)value, 0); }

/* ---- the SAROO probe: its save state, then where the CPU is, once a second, while the save library runs ---- */

#define U32(a) (*(volatile uint32_t*)(a))
#define U16(a) (*(volatile uint16_t*)(a))

uint32_t t3_probe_chain;
static uint32_t g_ticks;
extern void t3_probe_isr(void);

void t3_probe_tick(uint32_t pc, uint32_t pr) {
    if (g_ticks++ % 60u != 0u) return;
    cell(23, 0, "SECONDS", g_ticks / 60u, 0);
    cell(24, 0, "PC", pc, 1);
    cell(25, 0, "PR", pr, 1);
    cell(26, 0, "SSCMD", U16(0x25897010u), 1);
    cell(27, 0, "SSARG", U16(0x25897014u), 1);
    show();
}

/* Reads the interrupted PC and PR, then runs the handler that was there. */
__asm__(
    "  .text\n  .align 2\n  .global _t3_probe_isr\n_t3_probe_isr:\n"
    "  mov.l r0,@-r15\n  mov.l r1,@-r15\n  mov.l r2,@-r15\n  mov.l r3,@-r15\n"
    "  mov.l r4,@-r15\n  mov.l r5,@-r15\n  mov.l r6,@-r15\n  mov.l r7,@-r15\n"
    "  sts.l pr,@-r15\n  sts.l mach,@-r15\n  sts.l macl,@-r15\n"
    "  sts pr,r5\n  mov.l @(44,r15),r4\n  mov.l 1f,r0\n  jsr @r0\n  nop\n"
    "  lds.l @r15+,macl\n  lds.l @r15+,mach\n  lds.l @r15+,pr\n"
    "  mov.l @r15+,r7\n  mov.l @r15+,r6\n  mov.l @r15+,r5\n  mov.l @r15+,r4\n"
    "  mov.l @r15+,r3\n  mov.l @r15+,r2\n  mov.l @r15+,r1\n"
    "  mov.l 2f,r0\n  mov.l @r0,r0\n  jmp @r0\n  mov.l @r15+,r0\n"
    "  .align 2\n1: .long _t3_probe_tick\n2: .long _t3_probe_chain\n");

static volatile uint32_t* vblank_vector(void) {
    uint32_t vbr;
    __asm__ volatile("stc vbr,%0" : "=r"(vbr));
    return (volatile uint32_t*)(vbr + 0x40u * 4u);
}

void saturn_debug_probe_start(void) {
    /* The addresses are the SAROO V0.9 firmware's (SAROO/ssfirm.bin), read through the uncached mirror.
     * CODE is bup_init's first long (2F862F96), SAVE and MEMS are "Saro" (5361726F). Read, apply the A-bus
     * timing the firmware itself uses (Firm_Saturn/crt0.S, game_load.c: ASR0, AREF), read again. */
    saturn_debug_trace_reset();
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 1) {
            U32(0x25FE00B0u) = 0x38803880u;
            U32(0x25FE00B8u) = 0x13u;
            next("TIMING SET", 1u, 0);
        }
        next("CODE", U32(0x220084DCu), 1);
        next("SAVE", U32(0x220A4000u), 1);
        next("MEMS", U32(0x220B4000u), 1);
        next("CODE", U32(0x220084DCu), 1);
    }
    next("SSCMD", U16(0x25897010u), 1);
    g_ticks = 0;
    t3_probe_chain = *vblank_vector();
    *vblank_vector() = (uint32_t)t3_probe_isr;
}

void saturn_debug_probe_stop(void) { *vblank_vector() = t3_probe_chain; }
