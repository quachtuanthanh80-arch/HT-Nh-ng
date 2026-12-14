// SPDX-License-Identifier: GPL-2.0
#include <string.h>
#include "check.h"
#include "reaction.h"

#define MS 1000000ULL

static void test_react_flow(void)
{
	struct react r;
	char l[2][17];

	react_init(&r);
	react_render(&r, l);
	CHECK(strcmp(l[0], "Do phan xa") == 0);
	CHECK(strcmp(l[1], "OK: bat dau") == 0);
	react_ok(&r, 0, 3000, 0);
	CHECK_EQ(r.st, R_WAITING);
	react_render(&r, l);
	CHECK(strcmp(l[0], "San sang...") == 0);
	react_tick(&r, 2999 * MS);
	CHECK_EQ(r.st, R_WAITING);
	react_tick(&r, 3000 * MS);
	CHECK_EQ(r.st, R_GO_DUE);
	react_shown(&r, 3001 * MS);
	CHECK_EQ(r.st, R_GO);
	react_render(&r, l);
	CHECK(strcmp(l[0], "BAM!") == 0);
	react_ok(&r, 3300 * MS, 2000, 3251 * MS);
	CHECK_EQ(r.st, R_RESULT);
	CHECK_EQ(r.last_ms, 250);
	CHECK_EQ(r.best_ms, 250);
	react_render(&r, l);
	CHECK(strcmp(l[0], "250 ms") == 0);
	CHECK(strcmp(l[1], "Ky luc: 250 ms") == 0);
}

static void test_react_early(void)
{
	struct react r;
	char l[2][17];

	react_init(&r);
	react_ok(&r, 0, 3000, 0);
	react_ok(&r, 1000 * MS, 2000, 1000 * MS);
	CHECK_EQ(r.st, R_EARLY);
	CHECK_EQ(r.best_ms, 0);
	react_render(&r, l);
	CHECK(strcmp(l[0], "Som qua!") == 0);
	CHECK(strcmp(l[1], "OK: thu lai") == 0);
	react_ok(&r, 2000 * MS, 2500, 2000 * MS);
	CHECK_EQ(r.st, R_WAITING);
	CHECK_EQ(r.go_at_ns, 4500 * MS);
}

static void test_react_press_before_shown_is_early(void)
{
	struct react r;

	react_init(&r);
	react_ok(&r, 0, 3000, 0);
	react_tick(&r, 4000 * MS);
	react_shown(&r, 5000 * MS);
	react_ok(&r, 5001 * MS, 2000, 4990 * MS);
	CHECK_EQ(r.st, R_EARLY);
	CHECK_EQ(r.last_ms, 0);
}

static void test_react_best_keeps_min(void)
{
	static const unsigned int times[] = { 300, 280, 400 };
	struct react r;
	unsigned int i;
	uint64_t t = 0;

	react_init(&r);
	for (i = 0; i < 3; i++) {
		react_ok(&r, t, 2000, t);
		react_tick(&r, t + 2000 * MS);
		react_shown(&r, t + 2000 * MS);
		react_ok(&r, t + 3000 * MS, 2000, t + 2000 * MS + times[i] * MS);
		t += 10000 * MS;
	}
	CHECK_EQ(r.last_ms, 400);
	CHECK_EQ(r.best_ms, 280);
}

int main(void)
{
	RUN(test_react_flow);
	RUN(test_react_early);
	RUN(test_react_press_before_shown_is_early);
	RUN(test_react_best_keeps_min);
	return check_failures;
}
