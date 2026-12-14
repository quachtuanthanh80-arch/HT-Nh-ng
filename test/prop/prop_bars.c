// SPDX-License-Identifier: GPL-2.0
/* P4: the number of lit fifths never decreases as the percentage grows. */
#include "prop.h"
#include "bars.h"

static unsigned int lit(const char *b, unsigned int cells)
{
	unsigned int i, u = 0;

	for (i = 0; i < cells; i++)
		u += b[i] == ' ' ? 0 : (unsigned int)b[i];
	return u;
}

int main(void)
{
	prop_init("prop_bars");
	PROP_FOR_EACH_ITER {
		unsigned int cells = 1 + (unsigned int)prop_below(16);
		int a = (int)prop_below(260) - 80, b = a + (int)prop_below(120);
		char ba[16], bb[16];

		bar_render(ba, cells, a);
		bar_render(bb, cells, b);
		PROP_ASSERT(lit(ba, cells) <= lit(bb, cells));
	}
	return 0;
}
