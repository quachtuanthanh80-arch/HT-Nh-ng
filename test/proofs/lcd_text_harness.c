// SPDX-License-Identifier: GPL-2.0
/*
 * I1 (inductive): from any valid cursor and any byte, lcd_text_step keeps the
 * cursor valid, emits CHAR only while col < 16, GOTO only to visible DDRAM,
 * and CLEAR leaves the cursor at (0,0). Valid start + one valid step, for all
 * inputs, proves the invariant for every byte sequence.
 * I2: lcd_ddram_addr maps every visible cell into visible DDRAM.
 */
#include "emsy_lcd_text.h"

u8 nondet_u8(void);

static int visible(u8 a) { return a <= 0x0F || (a >= 0x40 && a <= 0x4F); }

void i1_text_step(void)
{
	struct lcd_cursor c = { nondet_u8(), nondet_u8() };
	u8 byte = nondet_u8(), col0;
	struct lcd_op op;

	__CPROVER_assume(c.row <= 1 && c.col <= 16);
	col0 = c.col;
	op = lcd_text_step(&c, byte);
	__CPROVER_assert(c.row <= 1 && c.col <= 16, "I1 cursor stays valid");
	__CPROVER_assert(op.kind != LCD_OP_CHAR || col0 < 16, "I1 CHAR only inside the row");
	__CPROVER_assert(op.kind != LCD_OP_GOTO || visible(op.value), "I1 GOTO only to visible DDRAM");
	__CPROVER_assert(op.kind != LCD_OP_CLEAR || (c.row == 0 && c.col == 0), "I1 CLEAR homes");
}

void i2_ddram_addr(void)
{
	u8 row = nondet_u8(), col = nondet_u8();

	__CPROVER_assume(row <= 1 && col <= 15);
	__CPROVER_assert(visible(lcd_ddram_addr(row, col)), "I2 address visible");
}
