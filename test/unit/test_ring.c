// SPDX-License-Identifier: GPL-2.0
#include "check.h"
#include "emsy_ring.h"

static struct emsy_btn_event ev(u64 ts)
{
	struct emsy_btn_event e = { .timestamp_ns = ts, .button = 1, .pressed = 1 };
	return e;
}

static void test_ring_fifo(void)
{
	struct emsy_ring r = { 0 };
	struct emsy_btn_event out;
	u64 i;

	for (i = 1; i <= 3; i++) {
		struct emsy_btn_event e = ev(i);

		emsy_ring_push(&r, &e);
	}
	for (i = 1; i <= 3; i++) {
		CHECK(emsy_ring_pop(&r, &out));
		CHECK_EQ(out.timestamp_ns, i);
	}
	CHECK(!emsy_ring_pop(&r, &out));
}

static void test_ring_overwrite(void)
{
	struct emsy_ring r = { 0 };
	struct emsy_btn_event out;
	u64 i;

	for (i = 0; i < 40; i++) {
		struct emsy_btn_event e = ev(i);

		emsy_ring_push(&r, &e);
	}
	for (i = 8; i < 40; i++) {
		CHECK(emsy_ring_pop(&r, &out));
		CHECK_EQ(out.timestamp_ns, i);
	}
	CHECK(!emsy_ring_pop(&r, &out));
}

int main(void)
{
	RUN(test_ring_fifo);
	RUN(test_ring_overwrite);
	return check_failures;
}
