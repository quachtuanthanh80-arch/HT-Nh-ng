// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "sysstat.h"

/* part * 100 / whole without overflow, clamped to 0..100 (I8). Callers ensure whole > 0. */
static int pct_of(unsigned long long part, unsigned long long whole)
{
	unsigned long long q;

	if (part >= whole)
		return 100;
	if (part <= ULLONG_MAX / 100)
		q = part * 100 / whole;
	else
		q = part / (whole / 100);	/* whole > part > ULLONG_MAX/100, so whole/100 > 0 */
	return q > 100 ? 100 : (int)q;
}

int parse_proc_stat(const char *text, struct cpu_sample *out)
{
	unsigned long long v[8];
	const char *line = text;

	while (line && strncmp(line, "cpu ", 4)) {
		line = strchr(line, '\n');
		if (line)
			line++;
	}
	if (!line || sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
			    &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) != 8)
		return -1;
	/* user nice system idle iowait irq softirq steal */
	out->total = v[0] + v[1] + v[2] + v[3] + v[4] + v[5] + v[6] + v[7];
	out->busy = out->total - v[3] - v[4];
	return 0;
}

int cpu_percent(const struct cpu_sample *prev, const struct cpu_sample *cur)
{
	if (!prev || cur->total <= prev->total || cur->busy < prev->busy)
		return 0;
	return pct_of(cur->busy - prev->busy, cur->total - prev->total);
}

static int meminfo_field(const char *text, const char *name, unsigned long long *val)
{
	const char *p = strstr(text, name);

	return p && sscanf(p + strlen(name), " %llu", val) == 1 ? 0 : -1;
}

int parse_meminfo(const char *text, int *percent)
{
	unsigned long long total, avail;

	if (meminfo_field(text, "MemTotal:", &total) || meminfo_field(text, "MemAvailable:", &avail) ||
	    !total)
		return -1;
	*percent = avail >= total ? 0 : pct_of(total - avail, total);
	return 0;
}
