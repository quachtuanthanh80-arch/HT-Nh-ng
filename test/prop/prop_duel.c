// SPDX-License-Identifier: GPL-2.0
/*
 * P5: for random rounds, recording the two presses in either order gives the
 * same result; a player who pressed before "BAM!" was shown never wins; the
 * winner of a fair round has the smaller time stamp; every line fits 16 cells.
 */
#include <string.h>

#include "duel.h"
#include "prop.h"

#define MS 1000000ULL
#define SHOWN (10000 * MS)

static void play(struct duel *d, int first, const uint64_t ts[2], const int pressed[2])
{
	int second = !first;

	duel_init(d);
	duel_start(d, 1000 * MS, 1000 * MS, 2000);
	duel_tick(d, 9000 * MS);
	duel_shown(d, SHOWN);
	if (pressed[first])
		duel_press(d, first, ts[first]);
	if (pressed[second])
		duel_press(d, second, ts[second]);
	duel_tick(d, SHOWN + 20000 * MS);
}

int main(void)
{
	prop_init("prop_duel");
	PROP_FOR_EACH_ITER {
		struct duel ab, ba;
		char l[2][17];
		uint64_t ts[2];
		int pressed[2], i;

		for (i = 0; i < 2; i++) {
			/* from 2 s before "BAM!" to 6 s after it, often close together */
			ts[i] = SHOWN - 2000 * MS + prop_below(8000 * MS);
			if (i == 1 && prop_below(2))
				ts[1] = ts[0] + prop_below(5) - 2;
			pressed[i] = prop_below(8) != 0;
		}
		play(&ab, 0, ts, pressed);
		play(&ba, 1, ts, pressed);
		PROP_ASSERT(ab.st == D_DONE && ba.st == D_DONE);
		PROP_ASSERT(ab.res == ba.res);
		PROP_ASSERT(ab.res != DR_NONE);
		if (ab.res == DR_WIN || ab.res == DR_FOUL) {
			int w = ab.winner, o = !w;

			PROP_ASSERT(ba.winner == w);
			if (ab.res == DR_WIN) {
				PROP_ASSERT(pressed[w] && ts[w] >= SHOWN);
				PROP_ASSERT(!pressed[o] || ts[w] < ts[o]);
			} else {
				PROP_ASSERT(pressed[o] && ts[o] < SHOWN);
				PROP_ASSERT(!pressed[w] || ts[w] >= ts[o]);
			}
		}
		memset(l, 'x', sizeof(l));
		duel_render(&ab, l);
		PROP_ASSERT(memchr(l[0], '\0', 17) && memchr(l[1], '\0', 17));
	}
	return 0;
}
