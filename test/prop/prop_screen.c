// SPDX-License-Identifier: GPL-2.0
/*
 * P8: applying screen_diff(old, new) to old gives new; writes stay inside the
 * 16 columns, never exceed SCREEN_MAX_WRITES, and no write carries a run of
 * more than 2 unchanged cells.
 */
#include <string.h>
#include "prop.h"
#include "screen.h"

static void random_screen(char s[2][17])
{
	static const char alphabet[] = "ab \x01\x05";
	int r, c;

	for (r = 0; r < 2; r++) {
		int len = (int)prop_below(17);

		for (c = 0; c < len; c++)
			s[r][c] = alphabet[prop_below(sizeof(alphabet) - 1)];
		s[r][len] = '\0';
	}
}

static char padded(const char line[17], int col)
{
	return (size_t)col < strlen(line) ? line[col] : ' ';
}

int main(void)
{
	prop_init("prop_screen");
	PROP_FOR_EACH_ITER {
		char a[2][17], b[2][17], applied[2][17];
		struct lcd_write w[SCREEN_MAX_WRITES];
		int n, i, r, c;

		random_screen(a);
		random_screen(b);
		n = screen_diff(a, b, w);
		PROP_ASSERT(n >= 0 && n <= SCREEN_MAX_WRITES);
		for (i = 0; i < n; i++) {
			int same = 0;

			PROP_ASSERT(w[i].row < 2 && w[i].len > 0 && w[i].col + w[i].len <= 16);
			for (c = w[i].col; c < w[i].col + w[i].len; c++) {
				same = padded(a[w[i].row], c) == padded(b[w[i].row], c) ? same + 1 : 0;
				PROP_ASSERT(same <= 2);
			}
		}
		memcpy(applied, a, sizeof(a));
		screen_apply(applied, w, n);
		for (r = 0; r < 2; r++)
			for (c = 0; c < 16; c++)
				PROP_ASSERT(applied[r][c] == padded(b[r], c));
	}
	return 0;
}
