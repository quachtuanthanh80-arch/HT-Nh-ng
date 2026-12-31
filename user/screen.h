/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Screen diffing: only the cells that changed are written to the LCD.
 * Screens are two rows of 16 characters (shorter strings count as space-padded).
 */
#ifndef SCREEN_H
#define SCREEN_H

/* Changed runs separated by <= 2 unchanged cells are merged, so a row has at
 * most 4 runs (X___X___X___X___) and a screen at most 8.
 */
#define SCREEN_MAX_WRITES 8
#define SCREEN_ROW_WRITES (SCREEN_MAX_WRITES / 2)

struct lcd_write {
	unsigned char row;
	unsigned char col;
	unsigned char len;
	char text[16];
};

int screen_diff_row(unsigned char row, const char old_line[17], const char new_line[17],
		    struct lcd_write out[SCREEN_ROW_WRITES]);
int screen_diff(const char old_[2][17], const char new_[2][17], struct lcd_write out[SCREEN_MAX_WRITES]);
/* Applies writes to s (rows are padded to 16 characters first). */
void screen_apply(char s[2][17], const struct lcd_write *w, int n);

#endif
