/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Two-player reaction duel: after a random wait "BAM!" is shown and the first
 * player to press wins. The winner is decided by the time stamps the driver
 * takes in its hard IRQ, never by the order the events were read: each button
 * has its own IRQ thread, so two close presses may be queued in either order.
 * All times are CLOCK_MONOTONIC nanoseconds.
 */
#ifndef DUEL_H
#define DUEL_H
#include <stdint.h>

#define DUEL_FOUL_GRACE_NS 50000000ULL	/* lets the other player's earlier press arrive */
#define DUEL_SECOND_NS 1000000000ULL	/* how long the slower player may still press */
#define DUEL_NOBODY_NS 5000000000ULL	/* no press this long after "BAM!": round cancelled */

enum duel_state { D_IDLE, D_WAITING, D_GO_DUE, D_GO, D_DONE };
enum duel_result { DR_NONE, DR_WIN, DR_FOUL, DR_BOTH_FOUL, DR_TIE, DR_NOBODY };

/* player 0 is A, player 1 is B */
struct duel {
	enum duel_state st;
	enum duel_result res;
	int winner;
	uint64_t start_ns;
	uint64_t start_now_ns;
	uint64_t wait_ns;
	uint64_t shown_ns;	/* UINT64_MAX until "BAM!" is on the screen */
	uint64_t press_ns[2];
	int pressed[2];
};

void duel_init(struct duel *d);
/* OK pressed at event_ns. Ignored while a round is running. rand_ms in [2000, 4999]. */
void duel_start(struct duel *d, uint64_t event_ns, uint64_t now_ns, unsigned int rand_ms);
/* Records the player's first press of the round; duel_tick judges it. */
void duel_press(struct duel *d, int who, uint64_t event_ns);
/* Call after every queued press was recorded. WAITING -> GO_DUE: the caller then shows "BAM!". */
void duel_tick(struct duel *d, uint64_t now_ns);
/* "BAM!" is on the screen since shown_ns: GO_DUE -> GO */
void duel_shown(struct duel *d, uint64_t shown_ns);
void duel_render(const struct duel *d, char lines[2][17]);

#endif
