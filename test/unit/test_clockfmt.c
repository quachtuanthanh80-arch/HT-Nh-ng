// SPDX-License-Identifier: GPL-2.0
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

int main(void)
{
	RUN(test_clock_render);
	return check_failures;
}
