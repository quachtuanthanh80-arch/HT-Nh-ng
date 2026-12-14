// SPDX-License-Identifier: GPL-2.0
/*
 * I10: for any int percent and cells <= 16, bar_render writes exactly `cells`
 * bytes, all inside the buffer, each ' ' or a glyph code 1..5.
 */
#include "bars.h"

int nondet_int(void);
unsigned int nondet_uint(void);

void i10_bar_render(void)
{
	char buf[16];
	unsigned int cells = nondet_uint(), i;
	int percent = nondet_int();

	__CPROVER_assume(cells <= 16);
	for (i = 0; i < 16; i++)
		buf[i] = 'x';
	bar_render(buf, cells, percent);
	for (i = 0; i < 16; i++) {
		if (i < cells)
			__CPROVER_assert(buf[i] == ' ' || (buf[i] >= 1 && buf[i] <= 5), "I10 cell value");
		else
			__CPROVER_assert(buf[i] == 'x', "I10 nothing written past cells");
	}
}
