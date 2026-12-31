// SPDX-License-Identifier: GPL-2.0
/* P9: exact average never overflows or exceeds max for full 64-bit samples; n saturates at UINT_MAX. */
#include <limits.h>
#include <string.h>

#include "latency.h"
#include "prop.h"

int main(void)
{
	prop_init("prop_latency");
	PROP_FOR_EACH_ITER {
		struct lat l;
		unsigned __int128 ref_sum = 0;
		char s[2][17];
		int n = (int)prop_below(20), i;

		lat_init(&l);
		for (i = 0; i < n; i++) {
			uint64_t v = prop_below(8) == 0 ? UINT64_MAX : prop_rand() >> prop_below(64);

			lat_add(&l, v);
			ref_sum += v;
		}
		PROP_ASSERT(l.n == (unsigned int)n);
		if (n) {
			uint64_t avg = lat_avg_ns(&l);

			PROP_ASSERT(avg == (uint64_t)(ref_sum / (unsigned int)n));
			PROP_ASSERT(avg <= l.max_ns);
		} else {
			PROP_ASSERT(lat_avg_ns(&l) == 0);
		}
		memset(s, 'x', sizeof(s));
		lat_render(&l, s);
		PROP_ASSERT(memchr(s[0], '\0', 17) && memchr(s[1], '\0', 17));
	}
	return 0;
}
