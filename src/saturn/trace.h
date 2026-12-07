#ifndef T3_TRACE_H
#define T3_TRACE_H
#include <stdint.h>
#ifdef T3_TRACE
void saturn_debug_trace(const char* text, int32_t value);
void saturn_debug_trace_reset(void);
void saturn_debug_probe_start(void);
void saturn_debug_probe_stop(void);
#define T3TRACE(t, v) saturn_debug_trace((t), (int32_t)(v))
#else
#define T3TRACE(t, v) ((void)0)
#endif
#endif
