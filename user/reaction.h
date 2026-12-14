/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Reaction test: OK starts a random wait, then "BAM!" is shown; the time from
 * the moment it was shown to the press timestamp (taken in the driver's hard
 * IRQ) is the reaction time. All times are CLOCK_MONOTONIC nanoseconds.
 */
#ifndef REACTION_H
#define REACTION_H
#include <stdint.h>

enum react_state { R_IDLE, R_WAITING, R_GO_DUE, R_GO, R_RESULT, R_EARLY };

struct react {
	enum react_state st;
	uint64_t go_at_ns;
	uint64_t shown_ns;
	unsigned int last_ms;
	unsigned int best_ms;	/* 0 = no result yet */
};

void react_init(struct react *r);
/* OK pressed at event_ns; now_ns is the current time, rand_ms in [2000, 4999]. */
void react_ok(struct react *r, uint64_t now_ns, unsigned int rand_ms, uint64_t event_ns);
/* WAITING and now >= go_at -> GO_DUE (the caller then shows "BAM!") */
void react_tick(struct react *r, uint64_t now_ns);
/* "BAM!" is on the screen since shown_ns: GO_DUE -> GO */
void react_shown(struct react *r, uint64_t shown_ns);
void react_render(const struct react *r, char lines[2][17]);

#endif
