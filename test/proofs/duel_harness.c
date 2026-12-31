// SPDX-License-Identifier: GPL-2.0
/*
 * I22: for all 64-bit timestamps (including near UINT64_MAX), duel gives the
 * same result regardless of read order, is symmetric under swapping A/B
 * (including DR_BOTH_FOUL), never overflows/underflows, never lets a foul win,
 * and ensures reaction_ms's precondition (pressed[winner] && press_ns >= shown_ns)
 * whenever res is DR_WIN or DR_TIE.
 * I23: duel_press ignores any who outside {0, 1} with zero out-of-bounds access.
 */
#include <stdbool.h>
#include "duel.h"

bool nondet_bool(void);
int nondet_int(void);
uint64_t nondet_u64(void);
unsigned int nondet_uint(void);

static void run_round(struct duel *d, int first, uint64_t start_ns, uint64_t shown_ns,
		      const uint64_t ts[2], const bool pressed[2], uint64_t tick_ns)
{
	int second = !first;

	duel_init(d);
	duel_start(d, start_ns, start_ns, 2000);
	duel_tick(d, shown_ns);
	duel_shown(d, shown_ns);
	if (pressed[first])
		duel_press(d, first, ts[first]);
	if (pressed[second])
		duel_press(d, second, ts[second]);
	duel_tick(d, tick_ns);
}

void i22_duel_fairness(void)
{
	struct duel ab, ba, sw;
	uint64_t start_ns = nondet_u64(), shown_ns = nondet_u64(), tick_ns = nondet_u64();
	uint64_t ts[2] = { nondet_u64(), nondet_u64() };
	uint64_t sw_ts[2] = { ts[1], ts[0] };
	bool pressed[2] = { nondet_bool(), nondet_bool() };
	bool sw_pressed[2] = { pressed[1], pressed[0] };

	__CPROVER_assume(shown_ns >= start_ns && shown_ns - start_ns >= 2000000000ULL);
	run_round(&ab, 0, start_ns, shown_ns, ts, pressed, tick_ns);
	run_round(&ba, 1, start_ns, shown_ns, ts, pressed, tick_ns);
	run_round(&sw, 0, start_ns, shown_ns, sw_ts, sw_pressed, tick_ns);

	__CPROVER_assert(ab.st == ba.st && ab.st == sw.st, "I22 state symmetry");
	__CPROVER_assert(ab.res == ba.res && ab.res == sw.res, "I22 result symmetry");
	if (ab.st == D_DONE) {
		if (ab.res == DR_BOTH_FOUL) {
			__CPROVER_assert(ab.pressed[0] && ab.pressed[1], "I22 both foul pressed");
			__CPROVER_assert(ab.press_ns[0] < shown_ns && ab.press_ns[0] == ab.press_ns[1],
					 "I22 both foul same ns");
		} else if (ab.res == DR_FOUL) {
			int w = ab.winner, o = !w;

			__CPROVER_assert(ba.winner == w && sw.winner == o, "I22 foul symmetry");
			__CPROVER_assert(ab.pressed[o] && ab.press_ns[o] < shown_ns, "I22 foul before shown");
			__CPROVER_assert(!ab.pressed[w] || ab.press_ns[w] > ab.press_ns[o],
					 "I22 earliest foul loses");
		} else if (ab.res == DR_WIN || ab.res == DR_TIE) {
			int w = ab.winner, o = !w;

			__CPROVER_assert(ab.pressed[w] && ab.press_ns[w] >= shown_ns,
					 "I22 reaction_ms precondition");
			__CPROVER_assert(ab.press_ns[w] - shown_ns <= DUEL_NOBODY_NS,
					 "I22 winner in time");
			if (ab.res == DR_WIN) {
				__CPROVER_assert(ba.winner == w && sw.winner == o, "I22 win symmetry");
				__CPROVER_assert(!ab.pressed[o] || ab.press_ns[o] > ab.press_ns[w],
						 "I22 faster wins");
			}
		}
	}
}

void i23_duel_who_bounds(void)
{
	struct duel d;
	int who = nondet_int();
	uint64_t ts = nondet_u64();

	duel_init(&d);
	duel_start(&d, 0, 0, 2000);
	duel_press(&d, who, ts);
	if (who != 0 && who != 1)
		__CPROVER_assert(!d.pressed[0] && !d.pressed[1], "I23 invalid who ignored");
}
