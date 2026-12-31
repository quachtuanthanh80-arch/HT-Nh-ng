// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <string.h>
#include "check.h"
#include "duel.h"

#define MS 1000000ULL
#define A 0
#define B 1
#define SHOWN (5000 * MS)

static char l[2][17];

/* A round whose "BAM!" is on screen since SHOWN. */
static void at_go(struct duel *d)
{
	duel_init(d);
	duel_start(d, 1000 * MS, 1001 * MS, 3000);
	duel_tick(d, 4001 * MS);
	duel_shown(d, SHOWN);
}

/* A round that is still waiting for "BAM!" (due at 4001 ms). */
static void waiting(struct duel *d)
{
	duel_init(d);
	duel_start(d, 1000 * MS, 1001 * MS, 3000);
}

static void expect_lines(const struct duel *d, const char *l0, const char *l1)
{
	duel_render(d, l);
	CHECK(strcmp(l[0], l0) == 0);
	CHECK(strcmp(l[1], l1) == 0);
	if (strcmp(l[0], l0) || strcmp(l[1], l1))
		fprintf(stderr, "  got \"%s\" / \"%s\"\n", l[0], l[1]);
}

static void test_duel_states_until_go(void)
{
	struct duel d;

	duel_init(&d);
	CHECK_EQ(d.st, D_IDLE);
	expect_lines(&d, "A:UP     B:DOWN", "OK: bat dau");
	duel_start(&d, 1000 * MS, 1001 * MS, 3000);
	CHECK_EQ(d.st, D_WAITING);
	expect_lines(&d, "San sang...", "");
	duel_tick(&d, 4000 * MS);
	CHECK_EQ(d.st, D_WAITING);
	duel_tick(&d, 4001 * MS);
	CHECK_EQ(d.st, D_GO_DUE);
	expect_lines(&d, "San sang...", "");
	duel_shown(&d, SHOWN);
	CHECK_EQ(d.st, D_GO);
	expect_lines(&d, "BAM!", "");
}

static void test_duel_a_wins(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_press(&d, B, SHOWN + 226 * MS);
	duel_tick(&d, SHOWN + 230 * MS);
	CHECK_EQ(d.st, D_DONE);
	CHECK_EQ(d.res, DR_WIN);
	CHECK_EQ(d.winner, A);
	expect_lines(&d, "A thang!  214 ms", "B cham hon 12 ms");
}

static void test_duel_read_order_irrelevant(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, B, SHOWN + 226 * MS);
	duel_tick(&d, SHOWN + 227 * MS);
	CHECK_EQ(d.st, D_GO);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_tick(&d, SHOWN + 230 * MS);
	expect_lines(&d, "A thang!  214 ms", "B cham hon 12 ms");
}

static void test_duel_foul_while_waiting(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, B, 2000 * MS);
	duel_tick(&d, 2050 * MS);
	CHECK_EQ(d.st, D_DONE);
	CHECK_EQ(d.res, DR_FOUL);
	CHECK_EQ(d.winner, A);
	expect_lines(&d, "B som qua!", "A thang!");
}

static void test_duel_foul_stamped_before_shown(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN - 1);
	duel_press(&d, B, SHOWN + 300 * MS);
	duel_tick(&d, SHOWN + 301 * MS);
	expect_lines(&d, "A som qua!", "B thang!");
}

static void test_duel_press_exactly_at_shown_is_valid(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN);
	duel_press(&d, B, SHOWN + 50 * MS);
	duel_tick(&d, SHOWN + 60 * MS);
	expect_lines(&d, "A thang!    0 ms", "B cham hon 50 ms");
}

/* The later event may be read first: the other player's earlier foul must still lose. */
static void test_duel_both_foul_earliest_loses(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, B, 2000 * MS + 100);
	duel_tick(&d, 2010 * MS);
	CHECK_EQ(d.st, D_WAITING);
	duel_press(&d, A, 2000 * MS);
	duel_tick(&d, 2060 * MS);
	expect_lines(&d, "A som qua!", "B thang!");
}

static void test_duel_no_go_after_foul(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, A, 4000 * MS);
	duel_tick(&d, 4001 * MS);
	CHECK_EQ(d.st, D_WAITING);
	duel_tick(&d, 4050 * MS);
	expect_lines(&d, "A som qua!", "B thang!");
}

static void test_duel_solo(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_tick(&d, SHOWN + 1213 * MS);
	CHECK_EQ(d.st, D_GO);
	duel_tick(&d, SHOWN + 1215 * MS);
	expect_lines(&d, "A thang!  214 ms", "B khong bam");
}

static void test_duel_late_second(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, B, SHOWN + 200 * MS);
	duel_press(&d, A, SHOWN + 1201 * MS);
	duel_tick(&d, SHOWN + 1300 * MS);
	expect_lines(&d, "B thang!  200 ms", "A khong bam");
}

static void test_duel_nobody(void)
{
	struct duel d;

	at_go(&d);
	duel_tick(&d, SHOWN + 5000 * MS);
	CHECK_EQ(d.st, D_GO);
	duel_tick(&d, SHOWN + 5001 * MS);
	CHECK_EQ(d.res, DR_NOBODY);
	expect_lines(&d, "Khong ai bam", "OK: choi lai");
}

static void test_duel_press_after_five_seconds_is_nobody(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 5001 * MS);
	duel_tick(&d, SHOWN + 5002 * MS);
	expect_lines(&d, "Khong ai bam", "OK: choi lai");
}

static void test_duel_tie(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_press(&d, B, SHOWN + 214 * MS);
	duel_tick(&d, SHOWN + 220 * MS);
	CHECK_EQ(d.res, DR_TIE);
	expect_lines(&d, "Hoa!      214 ms", "OK: choi lai");
}

static void test_duel_first_press_counts(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_press(&d, A, SHOWN + 400 * MS);
	duel_press(&d, B, SHOWN + 300 * MS);
	duel_tick(&d, SHOWN + 410 * MS);
	expect_lines(&d, "A thang!  214 ms", "B cham hon 86 ms");
}

/* Presses outside a round must not become fouls of the next one. */
static void test_duel_stale_presses_dropped(void)
{
	struct duel d;

	duel_init(&d);
	duel_press(&d, A, 900 * MS);
	duel_start(&d, 1000 * MS, 1001 * MS, 3000);
	duel_press(&d, B, 999 * MS);
	duel_tick(&d, 1100 * MS);
	CHECK_EQ(d.st, D_WAITING);
	CHECK_EQ(d.pressed[A], 0);
	CHECK_EQ(d.pressed[B], 0);
}

static void gap(uint64_t ns, const char *want)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 200 * MS);
	duel_press(&d, B, SHOWN + 200 * MS + ns);
	duel_tick(&d, SHOWN + 1200 * MS);
	expect_lines(&d, "A thang!  200 ms", want);
}

static void test_duel_gap_format(void)
{
	gap(1, "B cham hon 0.0ms");
	gap(3400000, "B cham hon 3.4ms");
	gap(9999999, "B cham hon 9.9ms");
	gap(10 * MS, "B cham hon 10 ms");
	gap(99 * MS, "B cham hon 99 ms");
	gap(100 * MS, "B cham hon 0.1 s");
	gap(400 * MS, "B cham hon 0.4 s");
	gap(1000 * MS, "B cham hon 1.0 s");
}

static void test_duel_restart(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, B, 2000 * MS);
	duel_tick(&d, 2050 * MS);
	duel_start(&d, 6000 * MS, 6001 * MS, 2500);
	CHECK_EQ(d.st, D_WAITING);
	CHECK_EQ(d.res, DR_NONE);
	CHECK_EQ(d.pressed[B], 0);
	CHECK_EQ(d.start_now_ns, 6001 * MS);
	CHECK_EQ(d.wait_ns, 2500 * MS);
}

static void test_duel_ignores_ok_while_running(void)
{
	struct duel d;

	waiting(&d);
	duel_start(&d, 2000 * MS, 2001 * MS, 4000);
	CHECK_EQ(d.start_now_ns, 1001 * MS);
	CHECK_EQ(d.wait_ns, 3000 * MS);
	at_go(&d);
	duel_start(&d, SHOWN + 1, SHOWN + 1, 4000);
	CHECK_EQ(d.st, D_GO);
}

static void test_duel_shown_only_when_due(void)
{
	struct duel d;

	waiting(&d);
	duel_shown(&d, 2000 * MS);
	CHECK_EQ(d.st, D_WAITING);
}

/* The menu keeps ticking: a finished result must stay on the screen. */
static void test_duel_result_stays(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN + 214 * MS);
	duel_press(&d, B, SHOWN + 226 * MS);
	duel_tick(&d, SHOWN + 230 * MS);
	duel_press(&d, A, SHOWN + 900 * MS);
	duel_tick(&d, SHOWN + 60000 * MS);
	expect_lines(&d, "A thang!  214 ms", "B cham hon 12 ms");
}

static void test_duel_both_foul_same_ns(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, B, 2000 * MS);
	duel_press(&d, A, 2000 * MS);
	duel_tick(&d, 2010 * MS);
	CHECK_EQ(d.st, D_WAITING);
	duel_tick(&d, 2050 * MS);
	CHECK_EQ(d.st, D_DONE);
	expect_lines(&d, "Ca hai som qua!", "OK: choi lai");
}

static void test_duel_both_foul_same_ns_at_go(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, A, SHOWN - 10 * MS);
	duel_press(&d, B, SHOWN - 10 * MS);
	duel_tick(&d, SHOWN + 100 * MS);
	CHECK_EQ(d.st, D_DONE);
	expect_lines(&d, "Ca hai som qua!", "OK: choi lai");
}

static void test_duel_both_foul_a_first_b_later(void)
{
	struct duel d;

	waiting(&d);
	duel_press(&d, A, 2000 * MS);
	duel_press(&d, B, 2001 * MS);
	duel_tick(&d, 2050 * MS);
	expect_lines(&d, "A som qua!", "B thang!");
}

static void test_duel_invalid_who_ignored(void)
{
	struct duel d;

	at_go(&d);
	duel_press(&d, -1, SHOWN + 10 * MS);
	duel_press(&d, 2, SHOWN + 10 * MS);
	CHECK_EQ(d.pressed[A], 0);
	CHECK_EQ(d.pressed[B], 0);
}

static void test_duel_tick_while_idle(void)
{
	struct duel d;

	duel_init(&d);
	duel_tick(&d, 5000 * MS);
	CHECK_EQ(d.st, D_IDLE);
}

static void test_duel_near_u64_max(void)
{
	struct duel d;

	duel_init(&d);
	duel_start(&d, UINT64_MAX - 1500 * MS, UINT64_MAX - 1000 * MS, 2000);
	duel_tick(&d, UINT64_MAX - 2000 * MS);
	duel_tick(&d, UINT64_MAX);
	CHECK_EQ(d.st, D_WAITING);

	duel_init(&d);
	duel_start(&d, UINT64_MAX - 3000 * MS, UINT64_MAX - 3000 * MS, 2000);
	duel_tick(&d, UINT64_MAX - 1000 * MS);
	CHECK_EQ(d.st, D_GO_DUE);
	duel_shown(&d, UINT64_MAX - 100 * MS);
	duel_tick(&d, UINT64_MAX - 200 * MS);
	duel_press(&d, A, UINT64_MAX - 50 * MS);
	duel_tick(&d, UINT64_MAX);
	CHECK_EQ(d.st, D_GO);
}

int main(void)
{
	RUN(test_duel_states_until_go);
	RUN(test_duel_a_wins);
	RUN(test_duel_read_order_irrelevant);
	RUN(test_duel_foul_while_waiting);
	RUN(test_duel_foul_stamped_before_shown);
	RUN(test_duel_press_exactly_at_shown_is_valid);
	RUN(test_duel_both_foul_earliest_loses);
	RUN(test_duel_both_foul_same_ns);
	RUN(test_duel_both_foul_same_ns_at_go);
	RUN(test_duel_both_foul_a_first_b_later);
	RUN(test_duel_no_go_after_foul);
	RUN(test_duel_solo);
	RUN(test_duel_late_second);
	RUN(test_duel_nobody);
	RUN(test_duel_press_after_five_seconds_is_nobody);
	RUN(test_duel_tie);
	RUN(test_duel_first_press_counts);
	RUN(test_duel_stale_presses_dropped);
	RUN(test_duel_invalid_who_ignored);
	RUN(test_duel_tick_while_idle);
	RUN(test_duel_near_u64_max);
	RUN(test_duel_gap_format);
	RUN(test_duel_restart);
	RUN(test_duel_ignores_ok_while_running);
	RUN(test_duel_shown_only_when_due);
	RUN(test_duel_result_stays);
	return check_failures;
}
