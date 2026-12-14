// SPDX-License-Identifier: GPL-2.0
#include <string.h>
#include "check.h"
#include "screen.h"

static void test_screen_diff_identical(void)
{
	char a[2][17] = { "hello", "world" };
	struct lcd_write w[SCREEN_MAX_WRITES];

	CHECK_EQ(screen_diff(a, a, w), 0);
}

static void test_screen_diff_single_char(void)
{
	char a[2][17] = { "    09:05:07", "x" }, b[2][17] = { "    09:05:08", "x" };
	struct lcd_write w[SCREEN_MAX_WRITES];

	CHECK_EQ(screen_diff(a, b, w), 1);
	CHECK_EQ(w[0].row, 0);
	CHECK_EQ(w[0].col, 11);
	CHECK_EQ(w[0].len, 1);
	CHECK_EQ(w[0].text[0], '8');
}

static void test_screen_diff_merges_small_gaps(void)
{
	char a[2][17] = { "abcdefgh", "" }, b[2][17] = { "XbcXefgX", "" };
	struct lcd_write w[SCREEN_MAX_WRITES];

	/* gap of 2 merges, gap of 3 does not */
	CHECK_EQ(screen_diff(a, b, w), 2);
	CHECK_EQ(w[0].col, 0);
	CHECK_EQ(w[0].len, 4);
	CHECK_EQ(w[1].col, 7);
	CHECK_EQ(w[1].len, 1);
}

static void test_screen_diff_padding(void)
{
	char a[2][17] = { "abc", "" }, b[2][17] = { "a", "" };
	struct lcd_write w[SCREEN_MAX_WRITES];

	CHECK_EQ(screen_diff(a, b, w), 1);
	CHECK_EQ(w[0].col, 1);
	CHECK_EQ(w[0].len, 2);
	CHECK(memcmp(w[0].text, "  ", 2) == 0);
}

static void test_screen_apply(void)
{
	char a[2][17] = { "abc", "" }, b[2][17] = { "a", "zz" };
	struct lcd_write w[SCREEN_MAX_WRITES];
	int n = screen_diff(a, b, w);

	screen_apply(a, w, n);
	CHECK(strcmp(a[0], "a               ") == 0);
	CHECK(strcmp(a[1], "zz              ") == 0);
}

int main(void)
{
	RUN(test_screen_diff_identical);
	RUN(test_screen_diff_single_char);
	RUN(test_screen_diff_merges_small_gaps);
	RUN(test_screen_diff_padding);
	RUN(test_screen_apply);
	return check_failures;
}
