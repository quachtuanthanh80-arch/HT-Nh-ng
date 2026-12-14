// SPDX-License-Identifier: GPL-2.0
/*
 * P2: for any edge sequence followed by the window timeout at the final level,
 * the reported level equals the final level (no stuck button), emitted levels
 * strictly alternate, and two edge-emits are never closer than the window.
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
		u64 now = prop_below(1000) * MS, last_edge_emit = 0;
		int n = (int)prop_below(30), i;
		int have_edge_emit = 0;

		for (i = 0; i < n; i++) {
			now += prop_below(50 * MS);
			level = prop_below(2);
			if (debounce_edge(&d, now, level)) {
				PROP_ASSERT(!have_emit || last_emit != level);
				PROP_ASSERT(!have_edge_emit || now - last_edge_emit >= EMSY_DEBOUNCE_NS);
				have_emit = true;
				last_emit = level;
				have_edge_emit = 1;
				last_edge_emit = now;
			}
		}
		if (debounce_timeout(&d, level))
			PROP_ASSERT(!have_emit || last_emit != level);
		PROP_ASSERT(d.reported == level);
		PROP_ASSERT(!d.window_open);
	}
	return 0;
}
