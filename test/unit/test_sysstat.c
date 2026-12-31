// SPDX-License-Identifier: GPL-2.0
#include "check.h"
#include "sysstat.h"

static void test_parse_proc_stat(void)
{
	struct cpu_sample s;

	CHECK_EQ(parse_proc_stat("cpu  10 0 10 70 10 0 0 0 0 0\ncpu0 1 2 3 4 5 6 7 8 9 0\n", &s), 0);
	CHECK_EQ(s.total, 100);
	CHECK_EQ(s.busy, 20);
	CHECK_EQ(parse_proc_stat("intr 5\ncpu  1 2 3 4 0 0 0 0\n", &s), 0);
	CHECK_EQ(s.total, 10);
	CHECK_EQ(s.busy, 6);
	CHECK_EQ(parse_proc_stat("Xcpu  1 2 3 4 0 0 0 0\n", &s), -1);
	CHECK_EQ(parse_proc_stat("intr 5", &s), -1);
	CHECK_EQ(parse_proc_stat("cpu  1 2\n", &s), -1);
	CHECK_EQ(parse_proc_stat("cpu  18446744073709551615 1 0 0 0 0 0 0\n", &s), -1);
}

static void test_cpu_percent(void)
{
	struct cpu_sample a = { 20, 100 }, b = { 70, 200 };

	CHECK_EQ(cpu_percent(&a, &b), 50);
}

static void test_cpu_percent_zero_delta(void)
{
	struct cpu_sample a = { 20, 100 }, b = { 10, 200 };

	CHECK_EQ(cpu_percent(&a, &a), 0);
	CHECK_EQ(cpu_percent(&a, &b), 0);
	CHECK_EQ(cpu_percent(NULL, &a), 0);
}

static void test_cpu_percent_all_busy(void)
{
	struct cpu_sample a = { 0, 100 }, b = { 100, 200 };
	struct cpu_sample c = { 0, 100 }, d = { 150, 200 };

	CHECK_EQ(cpu_percent(&a, &b), 100);
	CHECK_EQ(cpu_percent(&c, &d), 100);
}

static void test_cpu_percent_huge_counters(void)
{
	/* deltas above ULLONG_MAX / 100 must not overflow */
	struct cpu_sample a = { 0, 0 }, b = { 200000000000000000ULL, 400000000000000000ULL };

	CHECK_EQ(cpu_percent(&a, &b), 50);
}

static void test_parse_meminfo(void)
{
	int pct = -7;

	CHECK_EQ(parse_meminfo("MemTotal:  1000 kB\nMemFree: 10 kB\nMemAvailable:   250 kB\n", &pct), 0);
	CHECK_EQ(pct, 75);
	CHECK_EQ(parse_meminfo("XMemTotal: 1 kB\nMemTotal: 1000 kB\nXMemAvailable: 999 kB\nMemAvailable: 250 kB",
			       &pct), 0);
	CHECK_EQ(pct, 75);
	CHECK_EQ(parse_meminfo("MemTotal: 1000 kB\nMemAvailable: 1200 kB\n", &pct), 0);
	CHECK_EQ(pct, 0);
	CHECK_EQ(parse_meminfo("MemTotal:  1000 kB\nMemFree: 10 kB\n", &pct), -1);
	CHECK_EQ(parse_meminfo("MemTotal: abc\nMemAvailable: 10\n", &pct), -1);
	CHECK_EQ(parse_meminfo("MemTotal: 0 kB\nMemAvailable: 0 kB\n", &pct), -1);
}

int main(void)
{
	RUN(test_parse_proc_stat);
	RUN(test_cpu_percent);
	RUN(test_cpu_percent_zero_delta);
	RUN(test_cpu_percent_all_busy);
	RUN(test_cpu_percent_huge_counters);
	RUN(test_parse_meminfo);
	return check_failures;
}
