// SPDX-License-Identifier: GPL-2.0
/*
 * Byte -> LCD operation. '\f' clears, '\n' moves to the start of the other
 * row, '\r' to the start of this row; bytes past column 15 are dropped.
 */
#include "emsy_lcd_text.h"

#define LCD_COLS 16

u8 lcd_ddram_addr(u8 row, u8 col)
{
	return (row ? 0x40 : 0x00) + col;
}

struct lcd_op lcd_text_step(struct lcd_cursor *c, u8 byte)
{
	struct lcd_op op = { LCD_OP_NONE, 0 };

	switch (byte) {
	case '\f':
		c->row = 0;
		c->col = 0;
		op.kind = LCD_OP_CLEAR;
		return op;
	case '\n':
		c->row ^= 1;
		c->col = 0;
		op.kind = LCD_OP_GOTO;
		op.value = lcd_ddram_addr(c->row, 0);
		return op;
	case '\r':
		c->col = 0;
		op.kind = LCD_OP_GOTO;
		op.value = lcd_ddram_addr(c->row, 0);
		return op;
	}
	/* 0x00..0x07 are the custom glyphs; other control bytes are ignored. */
	if ((byte >= 0x08 && byte < 0x20) || c->col >= LCD_COLS)
		return op;
	c->col++;
	op.kind = LCD_OP_CHAR;
	op.value = byte;
	return op;
}
