#ifndef T3_PSX_LE_H
#define T3_PSX_LE_H
#include <stdint.h>

/* Reads of the original's little-endian tables (trig, IK blob, rsqrt window,
 * spline weights) at an even offset from their start. The build aligns those
 * tables to 4 bytes (scripts/build_local_divmot_assets.py) and each validator
 * rejects an odd base on the SH-2 (T3_PSX_LE_ALIGNED), so there a read is one
 * mov.w and a swap.b instead of two byte loads, two zero-extends and an OR. */
#if defined(__sh__)
#define T3_PSX_LE_ALIGNED(p) ((((uintptr_t)(p))&1u)==0u)
static inline int16_t t3_psx_le16(const uint8_t* p) {
    uint16_t w;
    __builtin_memcpy(&w,__builtin_assume_aligned(p,2),2);
    return (int16_t)__builtin_bswap16(w);
}
#else
#define T3_PSX_LE_ALIGNED(p) 1
static inline int16_t t3_psx_le16(const uint8_t* p) {
    const uint16_t w=(uint16_t)(p[0]|((uint16_t)p[1]<<8));
    return (int16_t)(w<0x8000u?(int32_t)w:(int32_t)w-65536);
}
#endif
static inline int32_t t3_psx_le32(const uint8_t* p) {
    const uint32_t lo=(uint16_t)t3_psx_le16(p),hi=(uint16_t)t3_psx_le16(p+2);
    const uint32_t u=(hi<<16)|lo;
    return u<0x80000000u?(int32_t)u:(int32_t)(u-0x80000000u)-0x7FFFFFFF-1;
}
#endif
