/* SPDX-License-Identifier: GPL-2.0 */
/* Pure cursor model: turns each written byte into one LCD operation. */
#ifndef EMSY_LCD_TEXT_H
#define EMSY_LCD_TEXT_H

#include "emsy_types.h"

struct lcd_cursor {
	u8 row;		/* 0..1 */
	u8 col;		/* 0..16; 16 = past the last visible column */
};

enum lcd_op_kind { LCD_OP_NONE, LCD_OP_CHAR, LCD_OP_CLEAR, LCD_OP_GOTO };

struct lcd_op {
	enum lcd_op_kind kind;
	u8 value;	/* CHAR: byte to print; GOTO: DDRAM address */
};

u8 lcd_ddram_addr(u8 row, u8 col);
struct lcd_op lcd_text_step(struct lcd_cursor *c, u8 byte);

#endif /* EMSY_LCD_TEXT_H */
