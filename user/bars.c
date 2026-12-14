// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>
#include <string.h>

#include "bars.h"

#define BAR_CELLS 8

void bar_glyph(unsigned int level, unsigned char rows[8])
{
	/* leftmost `level` of the 5 columns: bit 4 is the leftmost pixel */
	unsigned char row = (unsigned char)((0x1F << (5 - level)) & 0x1F);

	memset(rows, row, 8);
}

void bar_render(char *out, unsigned int cells, int percent)
{
	unsigned int units, i;

	if (percent < 0)
		percent = 0;
	if (percent > 100)
		percent = 100;
	units = (unsigned int)percent * cells * 5 / 100;
	for (i = 0; i < cells; i++) {
		if (units >= (i + 1) * 5)
			out[i] = BAR_FULL;
		else if (units > i * 5)
			out[i] = (char)(units - i * 5);
		else
			out[i] = ' ';
	}
}

static void res_line(char line[17], const char *label, int pct)
{
	if (pct < 0)
		pct = 0;
	if (pct > 100)
		pct = 100;
	memcpy(line, label, 3);
	bar_render(line + 3, BAR_CELLS, pct);
	snprintf(line + 3 + BAR_CELLS, 17 - 3 - BAR_CELLS, " %3d%%", pct);
}

void res_render(int cpu, int ram, char lines[2][17])
{
	res_line(lines[0], "CPU", cpu);
	res_line(lines[1], "RAM", ram);
}
