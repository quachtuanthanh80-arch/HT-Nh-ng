/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Horizontal bars drawn with custom glyphs 1..5: glyph n has the leftmost n
 * of the 5 pixel columns lit, so one cell shows a fifth of its width at a time.
 */
#ifndef BARS_H
#define BARS_H

#define BAR_FULL '\x05'

/* level 1..5 -> 8 glyph rows */
void bar_glyph(unsigned int level, unsigned char rows[8]);
/* Writes exactly `cells` bytes (no NUL). percent is clamped to 0..100. */
void bar_render(char *out, unsigned int cells, int percent);
/* "CPU" + 8-cell bar + " " + "%3d%%" on row 0, the same with "RAM" on row 1. */
void res_render(int cpu, int ram, char lines[2][17]);

#endif
