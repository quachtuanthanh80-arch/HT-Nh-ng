/* SPDX-License-Identifier: GPL-2.0 */
#ifndef CLOCKFMT_H
#define CLOCKFMT_H
#include <time.h>

struct clock_parts {
	unsigned int hour;
	unsigned int min;
	unsigned int sec;
	unsigned int mday;
	unsigned int mon;
	unsigned int year;
};

/* Normalizes arbitrary struct tm into non-negative display digits without overflow (I18). */
void clock_normalize(const struct tm *t, struct clock_parts *out);
/* "    HH:MM:SS" / "   DD/MM/YYYY" */
void clock_render(const struct tm *t, char lines[2][17]);

#endif
