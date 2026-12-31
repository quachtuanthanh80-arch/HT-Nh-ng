// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <string.h>
#include "check.h"
#include "clockfmt.h"

static void test_clock_render(void)
{
	struct tm t = { .tm_year = 2026 - 1900, .tm_mon = 11, .tm_mday = 14,
			.tm_hour = 9, .tm_min = 5, .tm_sec = 7 };
	char l[2][17];

	clock_render(&t, l);
	CHECK(strcmp(l[0], "    09:05:07") == 0);
	CHECK(strcmp(l[1], "   14/12/2026") == 0);
}

static void test_clock_render_negative_and_max(void)
{
	struct tm neg = { .tm_year = -2500, .tm_mon = -5, .tm_mday = -4,
			  .tm_hour = -1, .tm_min = -2, .tm_sec = -3 };
	struct tm hi = { .tm_year = INT_MAX, .tm_mon = INT_MAX, .tm_mday = INT_MAX,
			 .tm_hour = INT_MAX, .tm_min = INT_MAX, .tm_sec = INT_MAX };
	char l[2][17];

	clock_render(&neg, l);
	CHECK(strcmp(l[0], "    00:00:00") == 0);
	CHECK(strcmp(l[1], "   00/01/0000") == 0);
	clock_render(&hi, l);
	CHECK(strlen(l[0]) == 12 && !strchr(l[0], '-'));
	CHECK(strlen(l[1]) == 13 && !strchr(l[1], '-'));
}

int main(void)
{
	RUN(test_clock_render);
	RUN(test_clock_render_negative_and_max);
	return check_failures;
}
