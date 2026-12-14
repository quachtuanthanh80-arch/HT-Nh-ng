// SPDX-License-Identifier: GPL-2.0
#include "check.h"
#include "emsy_debounce.h"

#define MS 1000000ULL

static void test_debounce_press_release(void)
{
	struct debounce d = { .reported = false };

	CHECK(debounce_edge(&d, 0, true));
	CHECK(!debounce_edge(&d, 5 * MS, false));
	CHECK(!debounce_edge(&d, 8 * MS, true));
	CHECK(!debounce_timeout(&d, true));
	CHECK(debounce_edge(&d, 100 * MS, false));
	CHECK(!d.reported);
}

static void test_debounce_short_tap(void)
{
	struct debounce d = { .reported = false };

	CHECK(debounce_edge(&d, 0, true));
	CHECK(!debounce_edge(&d, 5 * MS, false));
	CHECK(debounce_timeout(&d, false));
	CHECK(!d.reported);
	CHECK(!d.window_open);
}

static void test_debounce_same_level_ignored(void)
{
	struct debounce d = { .reported = false };

	CHECK(!debounce_edge(&d, 0, false));
	CHECK(!d.window_open);
}

int main(void)
{
	RUN(test_debounce_press_release);
	RUN(test_debounce_short_tap);
	RUN(test_debounce_same_level_ignored);
	return check_failures;
}
