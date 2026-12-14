/* SPDX-License-Identifier: GPL-2.0 */
/* Lets the pure logic files compile both in the kernel and on the host. */
#ifndef EMSY_TYPES_H
#define EMSY_TYPES_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
typedef __UINT8_TYPE__ u8;
typedef __UINT32_TYPE__ u32;
typedef __UINT64_TYPE__ u64;
#endif

#endif /* EMSY_TYPES_H */
