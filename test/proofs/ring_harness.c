// SPDX-License-Identifier: GPL-2.0
/*
 * I5: count <= 32 and head < 32 are preserved by push and pop; pop on an
 * empty ring returns false and changes nothing.
 */
#include "emsy_ring.h"

u32 nondet_u32(void);
bool nondet_bool(void);

void i5_ring_bounds(void)
{
	struct emsy_ring r;
	struct emsy_btn_event e = { 0 }, out;
	u32 head0, count0;

	r.head = nondet_u32();
	r.count = nondet_u32();
	__CPROVER_assume(r.head < EMSY_RING_SIZE && r.count <= EMSY_RING_SIZE);
	head0 = r.head;
	count0 = r.count;
	if (nondet_bool()) {
		emsy_ring_push(&r, &e);
		__CPROVER_assert(r.count == (count0 < EMSY_RING_SIZE ? count0 + 1 : EMSY_RING_SIZE),
				 "I5 push count");
	} else {
		bool got = emsy_ring_pop(&r, &out);

		__CPROVER_assert(got == (count0 > 0), "I5 pop result");
		__CPROVER_assert(got || (r.head == head0 && r.count == 0), "I5 empty pop is a no-op");
	}
	__CPROVER_assert(r.head < EMSY_RING_SIZE && r.count <= EMSY_RING_SIZE, "I5 bounds kept");
}
