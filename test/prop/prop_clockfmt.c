// SPDX-License-Identifier: GPL-2.0
/* P12: any struct tm (including negative fields, INT_MIN, INT_MAX) renders cleanly in <= 16 cells with no '-'. */
#include <limits.h>
#include <string.h>
#include "clockfmt.h"
#include "prop.h"

static int any_int(void)
{
	switch (prop_below(5)) {
	case 0:
		return INT_MIN;
	case 1:
		return INT_MAX;
	case 2:
		return INT_MAX - 1900 + (int)prop_below(10) - 5;
	case 3:
		return (int)prop_below(400) - 200;
	default:
		return (int)prop_rand();
	}
}

int main(void)
{
	prop_init("prop_clockfmt");
	PROP_FOR_EACH_ITER {
		struct tm t = {
			.tm_sec = any_int(),
			.tm_min = any_int(),
			.tm_hour = any_int(),
			.tm_mday = any_int(),
			.tm_mon = any_int(),
			.tm_year = any_int(),
		};
		char l[2][17];

		memset(l, 'x', sizeof(l));
		clock_render(&t, l);
		PROP_ASSERT(memchr(l[0], '\0', 17) && memchr(l[1], '\0', 17));
		PROP_ASSERT(strlen(l[0]) == 12 && strlen(l[1]) == 13);
		PROP_ASSERT(!strchr(l[0], '-') && !strchr(l[1], '-'));
	}
	return 0;
}
