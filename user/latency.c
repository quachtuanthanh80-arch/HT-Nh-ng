// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "latency.h"

#define COUNT_MAX 99999

void lat_init(struct lat *l)
{
	memset(l, 0, sizeof(*l));
}

void lat_add(struct lat *l, uint64_t ns)
{
	if (l->n == UINT_MAX)
		return;
	l->n++;
	l->sum_ns += ns;
	if (ns > l->max_ns)
		l->max_ns = ns;
}

uint64_t lat_avg_ns(const struct lat *l)
{
	if (!l->n)
		return 0;
	return (uint64_t)(l->sum_ns / l->n);
}

/* At most 4 characters: one decimal below 100 ms, whole ms above, capped at 9999. */
static void format_ms(char out[8], uint64_t ns)
{
	uint64_t tenths = ns / 100000;

	if (tenths < 1000)
		snprintf(out, 8, "%u.%u", (unsigned int)tenths / 10, (unsigned int)tenths % 10);
	else
		snprintf(out, 8, "%u", tenths < 99990 ? (unsigned int)tenths / 10 : 9999);
}

void lat_render(const struct lat *l, char lines[2][17])
{
	char count[9], avg[8], max[8];

	snprintf(count, sizeof(count), "n=%u", l->n < COUNT_MAX ? l->n : COUNT_MAX);
	snprintf(lines[0], 17, "NUT->LCD%8s", count);
	if (!l->n) {
		snprintf(lines[1], 17, "Bam UP/DOWN/OK");
		return;
	}
	format_ms(avg, lat_avg_ns(l));
	format_ms(max, l->max_ns);
	snprintf(lines[1], 17, "TB %.4s MAX %.4s", avg, max);
	if (strlen(lines[1]) <= 14) /* otherwise the numbers need the unit's two cells */
		strcat(lines[1], "ms");
}
