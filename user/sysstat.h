/* SPDX-License-Identifier: GPL-2.0 */
/* CPU and RAM usage from /proc text. Pure functions: callers read the files. */
#ifndef SYSSTAT_H
#define SYSSTAT_H

struct cpu_sample {
	unsigned long long busy;	/* total - idle - iowait */
	unsigned long long total;	/* user..steal */
};

/* Sums 8 /proc/stat CPU fields with overflow check. Returns 0, or -1 on overflow. */
int sysstat_sum_cpu(const unsigned long long v[8], struct cpu_sample *out);
/* Parses the first "cpu " line. Returns 0, or -1 if it is missing or short. */
int parse_proc_stat(const char *text, struct cpu_sample *out);
/* 0..100 over the interval; 0 when prev is NULL or the counters did not advance. */
int cpu_percent(const struct cpu_sample *prev, const struct cpu_sample *cur);
/* (MemTotal - MemAvailable) * 100 / MemTotal. Returns 0, or -1 if a field is missing or MemTotal is 0. */
int parse_meminfo(const char *text, int *percent);

#endif
