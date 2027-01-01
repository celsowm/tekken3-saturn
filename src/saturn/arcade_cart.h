#ifndef T3_SATURN_ARCADE_CART_H
#define T3_SATURN_ARCADE_CART_H
#include "saturn/core.h"
#include "saturn/hud.h"
#include <stdint.h>

/* Mandatory 4 MiB cart for the arcade edition. The intro checks hardware before
 * playback. The fight program validates or fills the arena using its face store. */
int t3_arcade_cart_probe(void);
_Noreturn void t3_arcade_cart_error(sat_hud_t* hud);

/* Probe the cartridge and ensure the selected stage is resident. The face
 * store serves as a CD ring during boot. Other stages retain their slots. */
sat_result_t t3_arcade_cart_prepare(unsigned stage,void* scratch,uint32_t capacity);
/* Returns the cart offset and byte size of `stage` (0-12) when present. */
sat_result_t t3_arcade_cart_stage_info(unsigned stage,uint32_t* offset,uint32_t* size);
/* Reads `bytes` from the cart arena at `offset` into Work RAM `out`. */
sat_result_t t3_arcade_cart_read(uint32_t offset,void* out,uint32_t bytes);

/* Diagnostics for Ymir/Mednafen probes:
 * status: 0 untried, 1 cached stage, 2 loaded from disc, 3 no cart,
 *         4 image failure, 5 one MiB cart, 6 hardware check failed.
 * timing: the ASR0 value accepted (or last tried). */
extern volatile uint32_t g_t3_arcade_cart_status,g_t3_arcade_cart_timing;
extern volatile uint32_t g_t3_arcade_cart_saroo,g_t3_arcade_cart_reads,g_t3_arcade_cart_stage_mask;
#endif
