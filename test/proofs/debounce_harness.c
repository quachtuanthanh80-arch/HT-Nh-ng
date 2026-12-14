// SPDX-License-Identifier: GPL-2.0
/*
 * I3: after debounce_timeout(d, L) the reported level is L and the window is closed.
 * I4: every emit (edge or timeout) changes the reported level, so emitted
 *     levels strictly alternate.
 * Assumption A1: now_ns < 2^63 (ktime_get_ns counts from boot; 292 years),
 *     so now_ns + 20 ms cannot overflow.
 */
#include "emsy_debounce.h"

bool nondet_bool(void);
u64 nondet_u64(void);

static struct debounce any_state(void)
{
	struct debounce d = { nondet_bool(), nondet_bool(), nondet_u64() };
	return d;
}

void i3_timeout_settles(void)
{
	struct debounce d = any_state();
	bool level = nondet_bool();

	debounce_timeout(&d, level);
	__CPROVER_assert(d.reported == level, "I3 reported == settled level");
	__CPROVER_assert(!d.window_open, "I3 window closed");
}

void i4_emits_alternate(void)
{
	struct debounce d = any_state();
	bool before = d.reported, level = nondet_bool(), emitted;
	u64 now = nondet_u64();

	__CPROVER_assume(now < (1ULL << 63));
	if (nondet_bool())
		emitted = debounce_edge(&d, now, level);
	else
		emitted = debounce_timeout(&d, level);
	__CPROVER_assert(!emitted || (level != before && d.reported == level), "I4 emit flips level");
	__CPROVER_assert(emitted || d.reported == before, "I4 no emit, no change");
}
