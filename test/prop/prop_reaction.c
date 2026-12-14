// SPDX-License-Identifier: GPL-2.0
/*
 * P5: for random sequences of OK presses, ticks and "shown" calls,
 * last_ms only changes on a press stamped at or after the shown time,
 * best_ms is the minimum of all results, and GO is never reached without react_shown.
 */
#include "prop.h"
#include "reaction.h"

#define MS 1000000ULL

int main(void)
{
	prop_init("prop_reaction");
	PROP_FOR_EACH_ITER {
		struct react r;
		uint64_t now = 0;
		unsigned int best = 0;
		int steps = (int)prop_below(60), i;

		react_init(&r);
		for (i = 0; i < steps; i++) {
			struct react before = r;

			now += prop_below(3000) * MS;
			switch (prop_below(3)) {
			case 0: {
				/* press stamped a little before or after "now" */
				uint64_t ev = now >= 50 * MS ? now - 50 * MS + prop_below(100 * MS) : now;

				react_ok(&r, now, 2000 + (unsigned int)prop_below(3000), ev);
				if (before.st == R_GO && r.st == R_RESULT) {
					PROP_ASSERT(ev >= before.shown_ns);
					PROP_ASSERT(r.last_ms == (ev - before.shown_ns) / MS);
					if (!best || r.last_ms < best)
						best = r.last_ms;
				} else {
					PROP_ASSERT(r.last_ms == before.last_ms);
				}
				break;
			}
			case 1:
				react_tick(&r, now);
				PROP_ASSERT(r.st != R_GO || before.st == R_GO);
				break;
			default:
				react_shown(&r, now);
				PROP_ASSERT(r.st != R_GO || before.st == R_GO_DUE || before.st == R_GO);
				break;
			}
			PROP_ASSERT(r.best_ms == best);
		}
	}
	return 0;
}
