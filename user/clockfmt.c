// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>

#include "clockfmt.h"

static unsigned int clamp_mod100(int v)
{
	return v < 0 ? 0u : (unsigned int)v % 100u;
}

void clock_normalize(const struct tm *t, struct clock_parts *out)
{
	long long year = (long long)t->tm_year + 1900LL;

	out->hour = clamp_mod100(t->tm_hour);
	out->min = clamp_mod100(t->tm_min);
	out->sec = clamp_mod100(t->tm_sec);
	out->mday = clamp_mod100(t->tm_mday);
	out->mon = ((t->tm_mon < 0 ? 0u : (unsigned int)t->tm_mon) + 1u) % 100u;
	out->year = year < 0 ? 0u : (unsigned int)(year % 10000LL);
}

void clock_render(const struct tm *t, char lines[2][17])
{
	struct clock_parts p;

	clock_normalize(t, &p);
	snprintf(lines[0], 17, "    %02u:%02u:%02u", p.hour, p.min, p.sec);
	snprintf(lines[1], 17, "   %02u/%02u/%04u", p.mday, p.mon, p.year);
}
