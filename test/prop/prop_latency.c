// SPDX-License-Identifier: GPL-2.0
/* P9: the average never exceeds the maximum and both lines fit 16 cells, for any samples. */
#include <string.h>

#include "latency.h"
#include "prop.h"

int main(void)
{
	prop_init("prop_latency");
	PROP_FOR_EACH_ITER {
		struct lat l;
		char s[2][17];
		int n = (int)prop_below(20), i;

		lat_init(&l);
		for (i = 0; i < n; i++)
			lat_add(&l, prop_rand() >> (10 + prop_below(50)));
		PROP_ASSERT(l.n == (unsigned int)n);
		if (n)
			PROP_ASSERT(l.sum_ns / l.n <= l.max_ns);
		memset(s, 'x', sizeof(s));
		lat_render(&l, s);
		PROP_ASSERT(memchr(s[0], '\0', 17) && memchr(s[1], '\0', 17));
	}
	return 0;
}
