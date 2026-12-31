// SPDX-License-Identifier: GPL-2.0
/* P4: lit fifths never decrease with percent; bar_glyph has no UB for any level; res_render fits 16 cells. */
#include <string.h>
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
		unsigned int level = (unsigned int)prop_rand();
		int a = (int)prop_below(260) - 80, b = a + (int)prop_below(120);
		unsigned char rows[8];
		char ba[16], bb[16], lines[2][17];
		unsigned int i;

		if (prop_below(2))
			level %= 10;
		bar_glyph(level, rows);
		for (i = 0; i < 8; i++)
			PROP_ASSERT(rows[i] <= 0x1F && rows[i] == rows[0]);

		bar_render(ba, cells, a);
		bar_render(bb, cells, b);
		PROP_ASSERT(lit(ba, cells) <= lit(bb, cells));

		memset(lines, 'x', sizeof(lines));
		res_render(a, b, lines);
		PROP_ASSERT(strlen(lines[0]) == 16 && strlen(lines[1]) == 16);
	}
	return 0;
}
