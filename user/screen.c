// SPDX-License-Identifier: GPL-2.0
#include <string.h>

#include "screen.h"

#define COLS 16
#define MERGE_GAP 2	/* unchanged cells a run may swallow */

static void pad_row(const char line[17], char dst[COLS])
{
	int c, ended = 0;

	for (c = 0; c < COLS; c++) {
		if (line[c] == '\0')
			ended = 1;
		dst[c] = ended ? ' ' : line[c];
	}
}

int screen_diff_row(unsigned char row, const char old_line[17], const char new_line[17],
		    struct lcd_write out[SCREEN_ROW_WRITES])
{
	char old_r[COLS], new_r[COLS];
	int n = 0, col, start = -1, end = -1, i, c;

	pad_row(old_line, old_r);
	pad_row(new_line, new_r);
	for (col = 0; col < COLS; col++) {
		if (old_r[col] != new_r[col]) {
			if (start < 0)
				start = col;
			end = col;
		} else if (start >= 0 && col - end > MERGE_GAP) {
			out[n].row = row;
			out[n].col = (unsigned char)start;
			out[n].len = (unsigned char)(end - start + 1);
			n++;
			start = -1;
		}
	}
	if (start >= 0) {
		out[n].row = row;
		out[n].col = (unsigned char)start;
		out[n].len = (unsigned char)(end - start + 1);
		n++;
	}
	for (i = 0; i < SCREEN_ROW_WRITES && i < n; i++) {
		for (c = 0; c < COLS && c < out[i].len; c++)
			out[i].text[c] = new_r[out[i].col + c];
	}
	return n;
}

int screen_diff(const char old_[2][17], const char new_[2][17], struct lcd_write out[SCREEN_MAX_WRITES])
{
	int n = screen_diff_row(0, old_[0], new_[0], out);

	return n + screen_diff_row(1, old_[1], new_[1], out + n);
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
