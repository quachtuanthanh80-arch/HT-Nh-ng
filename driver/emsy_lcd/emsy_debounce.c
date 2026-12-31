// SPDX-License-Identifier: GPL-2.0
/*
 * The first edge that changes the level is reported at once; edges inside
 * the following 20 ms (or stale edges older than window_end_ns) are ignored,
 * and the level is re-read when the window closes so a tap shorter than the
 * window still yields its release. A timeout emit opens a fresh 20 ms window.
 */
#include "emsy_debounce.h"

bool debounce_edge(struct debounce *d, u64 now_ns, bool level)
{
	if (now_ns < d->window_end_ns)
		return false;
	if (level == d->reported)
		return false;
	d->reported = level;
	d->window_open = true;
	d->window_end_ns = now_ns + EMSY_DEBOUNCE_NS;
	return true;
}

bool debounce_timeout(struct debounce *d, u64 now_ns, bool level)
{
	if (!d->window_open || now_ns < d->window_end_ns)
		return false;
	if (level == d->reported) {
		d->window_open = false;
		d->window_end_ns = now_ns;
		return false;
	}
	d->reported = level;
	d->window_open = true;
	d->window_end_ns = now_ns + EMSY_DEBOUNCE_NS;
	return true;
}
