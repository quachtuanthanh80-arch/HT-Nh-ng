// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>
#include <string.h>

#include "duel.h"

#define NS_PER_MS 1000000ULL

void duel_init(struct duel *d)
{
	memset(d, 0, sizeof(*d));
	d->st = D_IDLE;
}

void duel_start(struct duel *d, uint64_t event_ns, uint64_t now_ns, unsigned int rand_ms)
{
	if (d->st != D_IDLE && d->st != D_DONE)
		return;
	duel_init(d);
	d->st = D_WAITING;
	d->start_ns = event_ns;
	d->go_at_ns = now_ns + rand_ms * NS_PER_MS;
	d->shown_ns = UINT64_MAX;
}

void duel_press(struct duel *d, int who, uint64_t event_ns)
{
	if (d->st == D_IDLE || d->st == D_DONE || event_ns < d->start_ns || d->pressed[who])
		return;
	d->pressed[who] = 1;
	d->press_ns[who] = event_ns;
}

static void finish(struct duel *d, enum duel_result res, int winner)
{
	d->st = D_DONE;
	d->res = res;
	d->winner = winner;
}

/* The player with the earliest press before "BAM!" was shown, or -1. */
static int find_foul(const struct duel *d)
{
	int foul = -1, i;

	for (i = 0; i < 2; i++)
		if (d->pressed[i] && d->press_ns[i] < d->shown_ns &&
		    (foul < 0 || d->press_ns[i] < d->press_ns[foul]))
			foul = i;
	return foul;
}

/* Ends a running round when both players pressed or the time is up. */
static void judge(struct duel *d, uint64_t now_ns)
{
	uint64_t limit = d->shown_ns + DUEL_NOBODY_NS;
	int in_time[2], first, i;

	for (i = 0; i < 2; i++)
		in_time[i] = d->pressed[i] && d->press_ns[i] <= limit;
	if (!in_time[0] && !in_time[1]) {
		if (now_ns > limit)
			finish(d, DR_NOBODY, 0);
		return;
	}
	first = !in_time[0] || (in_time[1] && d->press_ns[1] < d->press_ns[0]);
	if (in_time[!first] && d->press_ns[0] == d->press_ns[1])
		finish(d, DR_TIE, first);
	else if (in_time[!first] || now_ns > d->press_ns[first] + DUEL_SECOND_NS)
		finish(d, DR_WIN, first);
}

void duel_tick(struct duel *d, uint64_t now_ns)
{
	int foul;

	if (d->st == D_IDLE || d->st == D_DONE)
		return;
	foul = find_foul(d);
	if (foul >= 0) {
		if (now_ns >= d->press_ns[foul] + DUEL_FOUL_GRACE_NS)
			finish(d, DR_FOUL, !foul);
	} else if (d->st == D_WAITING && now_ns >= d->go_at_ns) {
		d->st = D_GO_DUE;
	} else if (d->st == D_GO) {
		judge(d, now_ns);
	}
}

void duel_shown(struct duel *d, uint64_t shown_ns)
{
	if (d->st == D_GO_DUE) {
		d->shown_ns = shown_ns;
		d->st = D_GO;
	}
}

static unsigned int reaction_ms(const struct duel *d)
{
	return (unsigned int)((d->press_ns[d->winner] - d->shown_ns) / NS_PER_MS);
}

/* The slower player's line: the gap, or that no press came within a second. */
static void render_loser(const struct duel *d, char line[17])
{
	int loser = !d->winner;
	uint64_t gap = d->press_ns[loser] - d->press_ns[d->winner];
	unsigned int tenth_ms = (unsigned int)(gap / 100000);
	char name = (char)('A' + loser);

	if (!d->pressed[loser] || gap > DUEL_SECOND_NS)
		snprintf(line, 17, "%c khong bam", name);
	else if (tenth_ms < 100)
		snprintf(line, 17, "%c cham hon %u.%ums", name, tenth_ms / 10, tenth_ms % 10);
	else if (tenth_ms < 1000)
		snprintf(line, 17, "%c cham hon %u ms", name, tenth_ms / 10);
	else
		snprintf(line, 17, "%c cham hon %u.%u s", name, tenth_ms / 10000,
			 tenth_ms / 1000 % 10);
}

void duel_render(const struct duel *d, char lines[2][17])
{
	char winner = (char)('A' + d->winner), loser = (char)('A' + !d->winner);

	lines[1][0] = '\0';
	switch (d->st) {
	case D_IDLE:
		snprintf(lines[0], 17, "A:UP     B:DOWN");
		snprintf(lines[1], 17, "OK: bat dau");
		return;
	case D_WAITING:
	case D_GO_DUE:
		snprintf(lines[0], 17, "San sang...");
		return;
	case D_GO:
		snprintf(lines[0], 17, "BAM!");
		return;
	case D_DONE:
		break;
	}
	switch (d->res) {
	case DR_WIN:
		snprintf(lines[0], 17, "%c thang!%5u ms", winner, reaction_ms(d));
		render_loser(d, lines[1]);
		break;
	case DR_FOUL:
		snprintf(lines[0], 17, "%c som qua!", loser);
		snprintf(lines[1], 17, "%c thang!", winner);
		break;
	case DR_TIE:
		snprintf(lines[0], 17, "Hoa! %8u ms", reaction_ms(d));
		snprintf(lines[1], 17, "OK: choi lai");
		break;
	default:
		snprintf(lines[0], 17, "Khong ai bam");
		snprintf(lines[1], 17, "OK: choi lai");
		break;
	}
}
