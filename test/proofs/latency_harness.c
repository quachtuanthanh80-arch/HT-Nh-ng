// SPDX-License-Identifier: GPL-2.0
/*
 * I19:
 * - i19_latency_add (inductive): from any n0 in [0, UINT_MAX] and
 *   sum_ns <= n0 * UINT64_MAX (written without a 128x128 multiply as
 *   ((__uint128)n0 << 64) - n0), lat_add never overflows n or sum_ns,
 *   updates max_ns accurately, preserves sum_ns <= n * UINT64_MAX, and leaves
 *   state untouched when n0 == UINT_MAX.
 * - i19_latency_avg: verifies lat_avg_ns for n = 0, 1, 2 across full 64-bit
 *   inputs (including UINT64_MAX + UINT64_MAX crossing into 128 bits) with zero
 *   division or conversion overflow and avg <= max_ns.
 * Combined with the algebraic fact sum <= n * max => floor(sum / n) <= max,
 * avg <= max holds for every sequence of 64-bit samples.
 */
#include <limits.h>
#include "latency.h"

unsigned int nondet_uint(void);
uint64_t nondet_u64(void);

void i19_latency_add(void)
{
	struct lat l;
	unsigned int n0 = nondet_uint();
	uint64_t lo = nondet_u64(), hi = nondet_u64();
	uint64_t max0 = nondet_u64(), ns = nondet_u64();
	unsigned __int128 sum0 = ((unsigned __int128)hi << 64) | lo;

	l.n = n0;
	l.sum_ns = sum0;
	l.max_ns = max0;
	__CPROVER_assume(l.sum_ns <= (((unsigned __int128)l.n << 64) - l.n));

	lat_add(&l, ns);
	if (n0 == UINT_MAX) {
		__CPROVER_assert(l.n == UINT_MAX, "I19 count saturates");
		__CPROVER_assert(l.sum_ns == sum0 && l.max_ns == max0, "I19 saturated add is no-op");
	} else {
		__CPROVER_assert(l.n == n0 + 1, "I19 count increments");
		__CPROVER_assert(l.sum_ns == sum0 + ns, "I19 exact sum");
		__CPROVER_assert(l.max_ns == (ns > max0 ? ns : max0), "I19 exact max");
	}
	__CPROVER_assert(l.sum_ns <= (((unsigned __int128)l.n << 64) - l.n), "I19 sum <= n * UINT64_MAX");
}

void i19_latency_avg(void)
{
	struct lat l;
	uint64_t a = nondet_u64(), b = nondet_u64();

	lat_init(&l);
	__CPROVER_assert(lat_avg_ns(&l) == 0, "I19 empty avg is 0");
	lat_add(&l, a);
	__CPROVER_assert(lat_avg_ns(&l) == a && lat_avg_ns(&l) <= l.max_ns, "I19 n=1 avg");
	lat_add(&l, b);
	__CPROVER_assert(lat_avg_ns(&l) <= l.max_ns, "I19 n=2 avg <= max");
}
