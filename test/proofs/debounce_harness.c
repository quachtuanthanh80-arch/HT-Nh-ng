// SPDX-License-Identifier: GPL-2.0
/*
 * I3: on-time debounce_timeout(d, now, L) sets reported = L; if level matched
 *     reported it closes the window, otherwise it emits and opens a new 20 ms
 *     window. Early or already-closed timeout is a no-op.
 * I4: every emit (edge or timeout) changes the reported level, so emitted
 *     levels strictly alternate.
 * I15: stale edges (now < window_end_ns) are always rejected, and every emit
 *     (edge or timeout) sets window_end_ns = now + 20 ms so consecutive emits
 *     on the same button are always >= 20 ms apart under A1 (now < 2^63).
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
	struct debounce orig = d;
	bool level = nondet_bool(), emitted;
	u64 now = nondet_u64();

	__CPROVER_assume(now < (1ULL << 63));
	emitted = debounce_timeout(&d, now, level);
	if (!orig.window_open || now < orig.window_end_ns) {
		__CPROVER_assert(!emitted, "I3 early/closed timeout does not emit");
		__CPROVER_assert(d.reported == orig.reported && d.window_open == orig.window_open &&
				 d.window_end_ns == orig.window_end_ns, "I3 early/closed no-op");
	} else if (level == orig.reported) {
		__CPROVER_assert(!emitted && !d.window_open, "I3 settled closes window");
		__CPROVER_assert(d.reported == level && d.window_end_ns == now, "I3 settled state");
	} else {
		__CPROVER_assert(emitted && d.reported == level, "I3 timeout emits new level");
		__CPROVER_assert(d.window_open && d.window_end_ns == now + EMSY_DEBOUNCE_NS,
				 "I3 timeout emit opens 20 ms window");
	}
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
		emitted = debounce_timeout(&d, now, level);
	__CPROVER_assert(!emitted || (level != before && d.reported == level), "I4 emit flips level");
	__CPROVER_assert(emitted || d.reported == before, "I4 no emit, no change");
}

void i15_debounce_interval_and_stale(void)
{
	struct debounce d = any_state();
	u64 end0 = d.window_end_ns, now = nondet_u64();
	bool level = nondet_bool(), emitted;

	__CPROVER_assume(now < (1ULL << 63));
	if (nondet_bool())
		emitted = debounce_edge(&d, now, level);
	else
		emitted = debounce_timeout(&d, now, level);
	__CPROVER_assert(!(now < end0) || !emitted, "I15 stale/in-window never emits");
	if (emitted) {
		__CPROVER_assert(now >= end0, "I15 emit >= previous window_end_ns");
		__CPROVER_assert(d.window_open && d.window_end_ns == now + EMSY_DEBOUNCE_NS,
				 "I15 emit opens fresh 20 ms window");
	}
}
