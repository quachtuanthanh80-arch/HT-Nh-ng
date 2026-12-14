// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>
#include <string.h>

#include "reaction.h"

void react_init(struct react *r)
{
	memset(r, 0, sizeof(*r));
	r->st = R_IDLE;
}

void react_ok(struct react *r, uint64_t now_ns, unsigned int rand_ms, uint64_t event_ns)
{
	switch (r->st) {
	case R_IDLE:
	case R_RESULT:
	case R_EARLY:
		r->st = R_WAITING;
		r->go_at_ns = now_ns + (uint64_t)rand_ms * 1000000ULL;
		break;
	case R_WAITING:
	case R_GO_DUE:
		r->st = R_EARLY;
		break;
	case R_GO:
		/* a press stamped before "BAM!" was on screen is early, never negative */
		if (event_ns < r->shown_ns) {
			r->st = R_EARLY;
			break;
		}
		r->last_ms = (unsigned int)((event_ns - r->shown_ns) / 1000000ULL);
		if (!r->best_ms || r->last_ms < r->best_ms)
			r->best_ms = r->last_ms;
		r->st = R_RESULT;
		break;
	}
}

void react_tick(struct react *r, uint64_t now_ns)
{
	if (r->st == R_WAITING && now_ns >= r->go_at_ns)
		r->st = R_GO_DUE;
}

void react_shown(struct react *r, uint64_t shown_ns)
{
	if (r->st == R_GO_DUE) {
		r->shown_ns = shown_ns;
		r->st = R_GO;
	}
}

void react_render(const struct react *r, char lines[2][17])
{
	lines[1][0] = '\0';
	switch (r->st) {
	case R_IDLE:
		snprintf(lines[0], 17, "Do phan xa");
		snprintf(lines[1], 17, "OK: bat dau");
		break;
	case R_WAITING:
	case R_GO_DUE:
		snprintf(lines[0], 17, "San sang...");
		break;
	case R_GO:
		snprintf(lines[0], 17, "BAM!");
		break;
	case R_RESULT:
		snprintf(lines[0], 17, "%u ms", r->last_ms);
		snprintf(lines[1], 17, "Ky luc: %u ms", r->best_ms);
		break;
	case R_EARLY:
		snprintf(lines[0], 17, "Som qua!");
		snprintf(lines[1], 17, "OK: thu lai");
		break;
	}
}
