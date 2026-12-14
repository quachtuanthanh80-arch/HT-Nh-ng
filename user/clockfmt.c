// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>

#include "clockfmt.h"

void clock_render(const struct tm *t, char lines[2][17])
{
	snprintf(lines[0], 17, "    %02d:%02d:%02d", t->tm_hour % 100, t->tm_min % 100, t->tm_sec % 100);
	snprintf(lines[1], 17, "   %02d/%02d/%04d", t->tm_mday % 100, (t->tm_mon + 1) % 100,
		 (t->tm_year + 1900) % 10000);
}
