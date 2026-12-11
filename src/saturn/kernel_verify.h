#ifndef T3_KERNEL_VERIFY_H
#define T3_KERNEL_VERIFY_H
#include <stdint.h>
/* Cases per kernel of the boot fuzz (kernel_verify.c). */
#define T3_KERNEL_VERIFY_PRODUCTS 262144u
#define T3_KERNEL_VERIFY_COMPOSES 16384u
void t3_kernel_verify_fuzz(void);
#endif
