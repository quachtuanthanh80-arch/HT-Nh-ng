// SPDX-License-Identifier: GPL-2.0
#include <string.h>

#include "screen.h"

#define COLS 16
#define MERGE_GAP 2	/* unchanged cells a run may swallow */

static char cell(const char line[17], int col)
{
	size_t len = strnlen(line, COLS);

	return (size_t)col < len ? line[col] : ' ';
}

int screen_diff(const char old_[2][17], const char new_[2][17], struct lcd_write out[SCREEN_MAX_WRITES])
{
	int n = 0, row;

	for (row = 0; row < 2; row++) {
		int col = 0;

		while (col < COLS) {
			int start, end, gap;

			if (cell(old_[row], col) == cell(new_[row], col)) {
				col++;
				continue;
			}
			start = col;
			end = col;	/* last changed cell of the run */
			for (col++, gap = 0; col < COLS && gap <= MERGE_GAP; col++) {
				if (cell(old_[row], col) != cell(new_[row], col)) {
					end = col;
					gap = 0;
				} else {
					gap++;
				}
			}
			out[n].row = (unsigned char)row;
			out[n].col = (unsigned char)start;
			out[n].len = (unsigned char)(end - start + 1);
			for (gap = start; gap <= end; gap++)
				out[n].text[gap - start] = cell(new_[row], gap);
			n++;
			col = end + 1;
		}
	}
	return n;
}

void screen_apply(char s[2][17], const struct lcd_write *w, int n)
{
	int row, i;

	for (row = 0; row < 2; row++) {
		size_t len = strnlen(s[row], COLS);

		memset(s[row] + len, ' ', COLS - len);
		s[row][COLS] = '\0';
	}
	for (i = 0; i < n; i++)
		memcpy(s[w[i].row] + w[i].col, w[i].text, w[i].len);
}
