// SPDX-License-Identifier: GPL-2.0
#include "emsy_ring.h"

void emsy_ring_push(struct emsy_ring *r, const struct emsy_btn_event *e)
{
	r->buf[(r->head + r->count) % EMSY_RING_SIZE] = *e;
	if (r->count < EMSY_RING_SIZE)
		r->count++;
	else
		r->head = (r->head + 1) % EMSY_RING_SIZE;
}

bool emsy_ring_pop(struct emsy_ring *r, struct emsy_btn_event *out)
{
	if (!r->count)
		return false;
	*out = r->buf[r->head];
	r->head = (r->head + 1) % EMSY_RING_SIZE;
	r->count--;
	return true;
}
