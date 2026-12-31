// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <string.h>
#include "check.h"
#include "latency.h"

#define US 1000ULL
#define MS 1000000ULL

static void expect_lines(const struct lat *l, const char *l0, const char *l1)
{
	char s[2][17];

	lat_render(l, s);
	CHECK(strcmp(s[0], l0) == 0);
	CHECK(strcmp(s[1], l1) == 0);
	if (strcmp(s[0], l0) || strcmp(s[1], l1))
		fprintf(stderr, "  got \"%s\" / \"%s\"\n", s[0], s[1]);
}

static void test_lat_empty(void)
{
	struct lat l;

	lat_init(&l);
	CHECK_EQ(lat_avg_ns(&l), 0);
	expect_lines(&l, "NUT->LCD     n=0", "Bam UP/DOWN/OK");
}

static void test_lat_average_and_max(void)
{
	struct lat l;
	int i;

	lat_init(&l);
	lat_add(&l, 4100 * US);
	for (i = 0; i < 36; i++)
		lat_add(&l, 2870 * US);
	CHECK_EQ(l.n, 37);
	CHECK_EQ(l.max_ns, 4100 * US);
	expect_lines(&l, "NUT->LCD    n=37", "TB 2.9 MAX 4.1ms");
}

static void two(uint64_t a, uint64_t b, const char *want)
{
	struct lat l;

	/* a is the average wanted, b the maximum: the other sample is 2a - b */
	lat_init(&l);
	lat_add(&l, 2 * a - b);
	lat_add(&l, b);
	expect_lines(&l, "NUT->LCD     n=2", want);
}

static void test_lat_width(void)
{
	two(24100 * US, 31000 * US, "TB 24.1 MAX 31.0");
	two(9500 * US, 12000 * US, "TB 9.5 MAX 12.0");
	two(300 * MS, 456 * MS, "TB 300 MAX 456ms");
	two(20000 * MS, 20000 * MS, "TB 9999 MAX 9999");
}

static void test_lat_large_count(void)
{
	struct lat l = { .n = 1234567890, .sum_ns = 1234567890, .max_ns = 1 };

	expect_lines(&l, "NUT->LCD n=99999", "TB 0.0 MAX 0.0ms");
}

static void test_lat_u64_max_no_overflow(void)
{
	struct lat l;

	lat_init(&l);
	lat_add(&l, UINT64_MAX);
	lat_add(&l, UINT64_MAX);
	lat_add(&l, 0);
	lat_add(&l, UINT64_MAX);
	CHECK_EQ(l.max_ns, UINT64_MAX);
	CHECK(lat_avg_ns(&l) == (uint64_t)(((unsigned __int128)UINT64_MAX * 3) / 4));
}

static void test_lat_count_saturates(void)
{
	struct lat l = { .n = UINT_MAX, .sum_ns = UINT_MAX, .max_ns = 1 };

	lat_add(&l, 500);
	CHECK_EQ(l.n, UINT_MAX);
	CHECK(lat_avg_ns(&l) <= l.max_ns);
}

int main(void)
{
	RUN(test_lat_empty);
	RUN(test_lat_average_and_max);
	RUN(test_lat_width);
	RUN(test_lat_large_count);
	RUN(test_lat_u64_max_no_overflow);
	RUN(test_lat_count_saturates);
	return check_failures;
}
