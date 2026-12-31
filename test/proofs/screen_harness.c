// SPDX-License-Identifier: GPL-2.0
/*
 * I20: for any row (0 or 1) and all 2^16 cell-difference patterns,
 * screen_diff_row emits 0..SCREEN_ROW_WRITES (4) writes inside 16 columns,
 * never swallows > 2 unchanged cells, writes target characters accurately,
 * and covers every changed cell. Composing two independent rows yields <= 8 writes.
 */
#include <stdbool.h>
#include "screen.h"

bool nondet_bool(void);

void i20_screen_diff(void)
{
	char a[17], b[17];
	struct lcd_write w[SCREEN_ROW_WRITES];
	unsigned char row = nondet_bool() ? 1 : 0;
	int c, n, i;

	for (c = 0; c < 16; c++) {
		b[c] = (char)('a' + c);
		a[c] = nondet_bool() ? (char)('A' + c) : b[c];
	}
	a[16] = '\0';
	b[16] = '\0';

	n = screen_diff_row(row, a, b, w);
	__CPROVER_assert(n >= 0 && n <= SCREEN_ROW_WRITES, "I20 <= 4 writes per row");
	for (i = 0; i < SCREEN_ROW_WRITES; i++) {
		int same = 0;

		if (i >= n)
			break;
		__CPROVER_assert(w[i].row == row, "I20 row matches");
		__CPROVER_assert(w[i].len > 0 && w[i].col + w[i].len <= 16, "I20 col+len <= 16");
		for (c = 0; c < 16; c++) {
			if (c < w[i].col || c >= w[i].col + w[i].len) {
				same = 0;
				continue;
			}
			same = a[c] == b[c] ? same + 1 : 0;
			__CPROVER_assert(same <= 2, "I20 max 2 unchanged cells merged");
			__CPROVER_assert(w[i].text[c - w[i].col] == b[c], "I20 text matches target");
		}
	}
	for (c = 0; c < 16; c++) {
		int covered = 0;

		for (i = 0; i < SCREEN_ROW_WRITES; i++) {
			if (i < n && c >= w[i].col && c < w[i].col + w[i].len)
				covered = 1;
		}
		__CPROVER_assert(covered || a[c] == b[c], "I20 every changed cell covered");
	}
}
