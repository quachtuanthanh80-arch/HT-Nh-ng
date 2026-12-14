/* SPDX-License-Identifier: GPL-2.0 */
/* Pure debounce decisions for one button. */
#ifndef EMSY_DEBOUNCE_H
#define EMSY_DEBOUNCE_H

#include "emsy_types.h"

#define EMSY_DEBOUNCE_NS (20ULL * 1000 * 1000)

struct debounce {
	bool reported;		/* last level sent to userspace (true = pressed) */
	bool window_open;	/* edges are ignored until window_end_ns */
	u64 window_end_ns;
};

/* An edge was seen; returns true if an event with pressed = level must be emitted. */
bool debounce_edge(struct debounce *d, u64 now_ns, bool level);
/* The window expired; returns true if the settled level must be emitted. */
bool debounce_timeout(struct debounce *d, bool level);

#endif /* EMSY_DEBOUNCE_H */
