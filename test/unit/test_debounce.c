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
	CHECK(!debounce_timeout(&d, 10 * MS, false));
	CHECK(d.window_open);
	CHECK(!debounce_timeout(&d, 20 * MS, true));
	CHECK(!d.window_open);
	CHECK(!debounce_timeout(&d, 25 * MS, false));
	CHECK(debounce_edge(&d, 100 * MS, false));
	CHECK(!d.reported);
}

static void test_debounce_short_tap(void)
{
	struct debounce d = { .reported = false };

	CHECK(debounce_edge(&d, 0, true));
	CHECK(!debounce_edge(&d, 5 * MS, false));
	CHECK(debounce_timeout(&d, 20 * MS, false));
	CHECK(!d.reported);
	CHECK(d.window_open);
	/* bounce 1 ms after timeout release is suppressed by the new 20 ms window */
	CHECK(!debounce_edge(&d, 21 * MS, true));
	CHECK(!d.reported);
	/* real press held until the new window expires still emits */
	CHECK(debounce_timeout(&d, 40 * MS, true));
	CHECK(d.reported);
	CHECK(d.window_open);
	CHECK(!debounce_timeout(&d, 60 * MS, true));
	CHECK(!d.window_open);
}

static void test_debounce_stale_and_edge_at_expiry(void)
{
	struct debounce d = { .reported = false };

	CHECK(debounce_edge(&d, 10 * MS, true));
	CHECK(!debounce_timeout(&d, 30 * MS, true));
	CHECK(!d.window_open);
	/* stale IRQ delayed until after settle closed the window is rejected */
	CHECK(!debounce_edge(&d, 25 * MS, false));
	CHECK(d.reported);
	/* edge arriving exactly at expiry while window_open is still true is accepted */
	CHECK(debounce_edge(&d, 30 * MS, false));
	CHECK(!d.reported);
	CHECK(d.window_open);
	CHECK(debounce_edge(&d, 50 * MS, true));
	CHECK(d.reported);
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
	RUN(test_debounce_stale_and_edge_at_expiry);
	RUN(test_debounce_same_level_ignored);
	return check_failures;
}
