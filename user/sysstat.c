// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "sysstat.h"

/* part * 100 / whole without overflow, in 0..100 (I8). Callers ensure whole > 0. */
static int pct_of(unsigned long long part, unsigned long long whole)
{
	unsigned long long q;

	if (part >= whole)
		return 100;
	if (part <= ULLONG_MAX / 100)
		q = part * 100 / whole;
	else
		q = part / (whole / 100);	/* whole > part > ULLONG_MAX/100, so whole/100 > 0 */
	return (int)q;
}

static const char *find_line(const char *text, const char *prefix)
{
	size_t len = strlen(prefix);
	const char *line = text;

	while (line && strncmp(line, prefix, len)) {
		line = strchr(line, '\n');
		if (line)
			line++;
	}
	return line;
}

int sysstat_sum_cpu(const unsigned long long v[8], struct cpu_sample *out)
{
	unsigned long long total = 0;
	int i;

	for (i = 0; i < 8; i++) {
		if (v[i] > ULLONG_MAX - total)
			return -1;
		total += v[i];
	}
	/* user nice system idle iowait irq softirq steal */
	out->total = total;
	out->busy = total - v[3] - v[4];
	return 0;
}

int parse_proc_stat(const char *text, struct cpu_sample *out)
{
	unsigned long long v[8];
	const char *line = find_line(text, "cpu ");

	if (!line || sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
			    &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) != 8)
		return -1;
	return sysstat_sum_cpu(v, out);
}

int cpu_percent(const struct cpu_sample *prev, const struct cpu_sample *cur)
{
	if (!prev || cur->total <= prev->total || cur->busy < prev->busy)
		return 0;
	return pct_of(cur->busy - prev->busy, cur->total - prev->total);
}

static int meminfo_field(const char *text, const char *name, unsigned long long *val)
{
	const char *p = find_line(text, name);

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
