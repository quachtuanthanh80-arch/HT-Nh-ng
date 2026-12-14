// SPDX-License-Identifier: GPL-2.0
/* P3: the ring behaves like an unbounded queue that keeps only its newest 32 entries. */
#include "prop.h"
#include "emsy_ring.h"

#define MAXOPS 200

int main(void)
{
	prop_init("prop_ring");
	PROP_FOR_EACH_ITER {
		struct emsy_ring r = { .head = 0 };
		u64 model[MAXOPS];
		unsigned mhead = 0, mtail = 0, i, ops = (unsigned)prop_below(MAXOPS);
		u64 next = 1;

		for (i = 0; i < ops; i++) {
			struct emsy_btn_event e = { 0 }, out;

			if (prop_below(3)) {
				e.timestamp_ns = next;
				emsy_ring_push(&r, &e);
				model[mtail++] = next++;
				if (mtail - mhead > EMSY_RING_SIZE)
					mhead++;
			} else {
				bool got = emsy_ring_pop(&r, &out);

				PROP_ASSERT(got == (mtail > mhead));
				if (got)
					PROP_ASSERT(out.timestamp_ns == model[mhead++]);
			}
			PROP_ASSERT(r.count == mtail - mhead);
			PROP_ASSERT(r.head < EMSY_RING_SIZE);
		}
	}
	return 0;
}
