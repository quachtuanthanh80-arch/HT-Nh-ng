// SPDX-License-Identifier: GPL-2.0
/*
 * I8: for every pair of 64-bit samples cpu_percent returns 0..100 with no
 * overflow and no division by zero (CBMC checks both on every operation).
 */
#include <stddef.h>
#include "sysstat.h"

unsigned long long nondet_ull(void);

void i8_cpu_percent(void)
{
	struct cpu_sample a = { nondet_ull(), nondet_ull() }, b = { nondet_ull(), nondet_ull() };
	int p = cpu_percent(&a, &b);

	__CPROVER_assert(p >= 0 && p <= 100, "I8 percent in range");
	__CPROVER_assert(cpu_percent(NULL, &b) == 0, "I8 no previous sample -> 0");
}
