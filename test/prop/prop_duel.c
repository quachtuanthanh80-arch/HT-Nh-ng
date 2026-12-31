// SPDX-License-Identifier: GPL-2.0
/*
 * P5: for random rounds (including simultaneous fouls and timestamps near
 * UINT64_MAX), recording presses in either order or swapping players gives
 * symmetric results; a foul never wins; invalid who is ignored; lines fit 16 cells.
 */
#include <limits.h>
#include <string.h>

#include "duel.h"
#include "prop.h"

#define MS 1000000ULL

static void play(struct duel *d, int first, uint64_t base, uint64_t shown,
		 const uint64_t ts[2], const int pressed[2], uint64_t tick_ns)
{
	int second = !first;

	duel_init(d);
	duel_start(d, base, base, 2000);
	duel_tick(d, base + 2000 * MS);
	duel_shown(d, shown);
	duel_press(d, -1, shown);
	duel_press(d, 2, shown);
	if (pressed[first])
		duel_press(d, first, ts[first]);
	if (pressed[second])
		duel_press(d, second, ts[second]);
	duel_tick(d, tick_ns);
}

int main(void)
{
	prop_init("prop_duel");
	PROP_FOR_EACH_ITER {
		struct duel ab, ba, sw;
		char l[2][17];
		uint64_t base, shown, tick_ns, ts[2], sw_ts[2];
		int pressed[2], sw_pressed[2], i;

		if (prop_below(8) == 0) {
			base = UINT64_MAX - 10000 * MS;
			shown = base + 3000 * MS;
			tick_ns = UINT64_MAX;
		} else {
			base = 1000 * MS;
			shown = 10000 * MS;
			tick_ns = shown + 20000 * MS;
		}
		for (i = 0; i < 2; i++) {
			/* from 2 s before "BAM!" to 6 s after it, often close or equal */
			ts[i] = shown - 2000 * MS + prop_below(8000 * MS);
			if (i == 1 && prop_below(2))
				ts[1] = ts[0] + prop_below(5) - 2;
			pressed[i] = prop_below(8) != 0;
		}
		sw_ts[0] = ts[1];
		sw_ts[1] = ts[0];
		sw_pressed[0] = pressed[1];
		sw_pressed[1] = pressed[0];

		play(&ab, 0, base, shown, ts, pressed, tick_ns);
		play(&ba, 1, base, shown, ts, pressed, tick_ns);
		play(&sw, 0, base, shown, sw_ts, sw_pressed, tick_ns);
		PROP_ASSERT(ab.st == D_DONE && ba.st == D_DONE && sw.st == D_DONE);
		PROP_ASSERT(ab.res == ba.res && ab.res == sw.res);
		PROP_ASSERT(ab.res != DR_NONE);
		if (ab.res == DR_BOTH_FOUL) {
			PROP_ASSERT(pressed[0] && pressed[1]);
			PROP_ASSERT(ts[0] < shown && ts[0] == ts[1]);
		} else if (ab.res == DR_WIN || ab.res == DR_FOUL) {
			int w = ab.winner, o = !w;

			PROP_ASSERT(ba.winner == w && sw.winner == o);
			if (ab.res == DR_WIN) {
				PROP_ASSERT(pressed[w] && ts[w] >= shown);
				PROP_ASSERT(!pressed[o] || ts[w] < ts[o]);
			} else {
				PROP_ASSERT(pressed[o] && ts[o] < shown);
				PROP_ASSERT(!pressed[w] || ts[w] > ts[o]);
			}
		}
		memset(l, 'x', sizeof(l));
		duel_render(&ab, l);
		PROP_ASSERT(memchr(l[0], '\0', 17) && memchr(l[1], '\0', 17));
	}
	return 0;
}
