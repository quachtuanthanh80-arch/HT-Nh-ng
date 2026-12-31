// SPDX-License-Identifier: GPL-2.0
/*
 * P2: for any sequence of edges (including stale timestamps < now) and
 * timeouts (early, on-time, or already closed), emitted levels strictly
 * alternate (I4), ALL consecutive emits are >= 20 ms apart with monotonic
 * timestamps (I12/I13), and a final on-time timeout settles reported == level
 * (opening a new 20 ms window if it emitted).
 */
#include "prop.h"
#include "emsy_debounce.h"

#define MS 1000000ULL

int main(void)
{
	prop_init("prop_debounce");
	PROP_FOR_EACH_ITER {
		struct debounce d = { .reported = false };
		bool level = false, have_emit = false, last_emit = false;
		u64 now = prop_below(1000) * MS, last_emit_ns = 0;
		int n = (int)prop_below(40), i;

		for (i = 0; i < n; i++) {
			if (prop_below(3) == 0) {
				u64 t = now + prop_below(40 * MS);

				now = t;
				level = prop_below(2);
				if (debounce_timeout(&d, t, level)) {
					PROP_ASSERT(!have_emit || last_emit != level);
					PROP_ASSERT(!have_emit || t >= last_emit_ns + EMSY_DEBOUNCE_NS);
					have_emit = true;
					last_emit = level;
					last_emit_ns = t;
				}
			} else {
				u64 ts = now;

				if (prop_below(5) == 0 && ts > 0)
					ts -= prop_below(ts < 40 * MS ? ts : 40 * MS);
				else
					now += prop_below(50 * MS), ts = now;
				level = prop_below(2);
				if (debounce_edge(&d, ts, level)) {
					PROP_ASSERT(!have_emit || last_emit != level);
					PROP_ASSERT(!have_emit || ts >= last_emit_ns + EMSY_DEBOUNCE_NS);
					have_emit = true;
					last_emit = level;
					last_emit_ns = ts;
				}
			}
		}
		if (d.window_open) {
			u64 end = d.window_end_ns;

			if (end > now)
				now = end;
			if (debounce_timeout(&d, now, level)) {
				PROP_ASSERT(!have_emit || last_emit != level);
				PROP_ASSERT(!have_emit || now >= last_emit_ns + EMSY_DEBOUNCE_NS);
			}
			PROP_ASSERT(d.reported == level);
		}
	}
	return 0;
}
