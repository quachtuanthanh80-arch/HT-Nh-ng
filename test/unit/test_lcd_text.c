// SPDX-License-Identifier: GPL-2.0
#include "check.h"
#include "emsy_lcd_text.h"

static struct lcd_op step(struct lcd_cursor *c, u8 b) { return lcd_text_step(c, b); }

static void test_ddram_addr(void)
{
	CHECK_EQ(lcd_ddram_addr(0, 0), 0x00);
	CHECK_EQ(lcd_ddram_addr(0, 15), 0x0F);
	CHECK_EQ(lcd_ddram_addr(1, 0), 0x40);
	CHECK_EQ(lcd_ddram_addr(1, 15), 0x4F);
}

static void test_text_chars(void)
{
	struct lcd_cursor c = { 0, 0 };
	struct lcd_op op = step(&c, 'H');

	CHECK_EQ(op.kind, LCD_OP_CHAR);
	CHECK_EQ(op.value, 'H');
	CHECK_EQ(c.row, 0);
	CHECK_EQ(c.col, 1);
}

static void test_text_overflow_dropped(void)
{
	struct lcd_cursor c = { 0, 0 };
	int chars = 0, none = 0, i;

	for (i = 0; i < 20; i++) {
		struct lcd_op op = step(&c, 'x');

		chars += op.kind == LCD_OP_CHAR;
		none += op.kind == LCD_OP_NONE;
	}
	CHECK_EQ(chars, 16);
	CHECK_EQ(none, 4);
	CHECK_EQ(c.col, 16);
}

static void test_text_newline_toggles(void)
{
	struct lcd_cursor c = { 0, 5 };
	struct lcd_op op = step(&c, '\n');

	CHECK_EQ(op.kind, LCD_OP_GOTO);
	CHECK_EQ(op.value, 0x40);
	CHECK_EQ(c.row, 1);
	CHECK_EQ(c.col, 0);
	op = step(&c, '\n');
	CHECK_EQ(op.kind, LCD_OP_GOTO);
	CHECK_EQ(op.value, 0x00);
	CHECK_EQ(c.row, 0);
}

static void test_text_cr(void)
{
	struct lcd_cursor c = { 1, 7 };
	struct lcd_op op = step(&c, '\r');

	CHECK_EQ(op.kind, LCD_OP_GOTO);
	CHECK_EQ(op.value, 0x40);
	CHECK_EQ(c.col, 0);
}

static void test_text_formfeed(void)
{
	struct lcd_cursor c = { 1, 9 };
	struct lcd_op op = step(&c, '\f');

	CHECK_EQ(op.kind, LCD_OP_CLEAR);
	CHECK_EQ(c.row, 0);
	CHECK_EQ(c.col, 0);
}

static void test_text_custom_and_ignored(void)
{
	struct lcd_cursor c = { 0, 0 };
	struct lcd_op op = step(&c, 0x03);

	CHECK_EQ(op.kind, LCD_OP_CHAR);
	CHECK_EQ(op.value, 3);
	op = step(&c, 0x1B);
	CHECK_EQ(op.kind, LCD_OP_NONE);
	CHECK_EQ(c.col, 1);
}

int main(void)
{
	RUN(test_ddram_addr);
	RUN(test_text_chars);
	RUN(test_text_overflow_dropped);
	RUN(test_text_newline_toggles);
	RUN(test_text_cr);
	RUN(test_text_formfeed);
	RUN(test_text_custom_and_ignored);
	return check_failures;
}
