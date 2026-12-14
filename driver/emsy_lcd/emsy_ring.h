/* SPDX-License-Identifier: GPL-2.0 */
/* Fixed-size button event queue; a full queue drops its oldest event. */
#ifndef EMSY_RING_H
#define EMSY_RING_H

#include "emsy_types.h"
#include "emsy_lcd.h"

#define EMSY_RING_SIZE 32

struct emsy_ring {
	struct emsy_btn_event buf[EMSY_RING_SIZE];
	u32 head;	/* index of the oldest event */
	u32 count;
};

void emsy_ring_push(struct emsy_ring *r, const struct emsy_btn_event *e);
bool emsy_ring_pop(struct emsy_ring *r, struct emsy_btn_event *out);

#endif /* EMSY_RING_H */
