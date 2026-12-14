// SPDX-License-Identifier: GPL-2.0
/*
 * P1: feeding random bytes through lcd_text_step into a model of the HD44780
 * (address counter + 2x40 DDRAM) shows the same 2x16 screen as a reference
 * that applies the documented rules directly, and nothing is ever written
 * outside the visible columns.
 */
#include <string.h>
#include "prop.h"
#include "emsy_lcd_text.h"

struct hd44780 { unsigned char ddram[0x80]; unsigned addr; int stray; };

static void dev_apply(struct hd44780 *d, struct lcd_op op)
{
	switch (op.kind) {
	case LCD_OP_CLEAR:
		memset(d->ddram, ' ', sizeof(d->ddram));
		d->addr = 0;
		break;
	case LCD_OP_GOTO:
		d->addr = op.value & 0x7F;
		break;
	case LCD_OP_CHAR:
		if (!((d->addr <= 0x0F) || (d->addr >= 0x40 && d->addr <= 0x4F)))
			d->stray++;
		d->ddram[d->addr & 0x7F] = op.value;
		d->addr = (d->addr + 1) & 0x7F;
		break;
	case LCD_OP_NONE:
		break;
	}
}

static unsigned char gen_byte(void)
{
	static const unsigned char ctl[] = { '\n', '\r', '\f', 0x00, 0x07, 0x1B, 0x08 };

	if (prop_below(5) == 0)
		return ctl[prop_below(sizeof(ctl))];
	return (unsigned char)prop_rand();
}

int main(void)
{
	prop_init("prop_lcd_text");
	PROP_FOR_EACH_ITER {
		struct hd44780 dev;
		char ref[2][16];
		unsigned r = 0, c = 0, len = (unsigned)prop_below(200), i;
		struct lcd_cursor cur = { 0, 0 };

		memset(&dev, 0, sizeof(dev));
		memset(dev.ddram, ' ', sizeof(dev.ddram));
		memset(ref, ' ', sizeof(ref));
		for (i = 0; i < len; i++) {
			unsigned char b = gen_byte();

			dev_apply(&dev, lcd_text_step(&cur, b));
			PROP_ASSERT(cur.row <= 1 && cur.col <= 16);
			/* reference rules, straight from the spec */
			if (b == '\f') {
				memset(ref, ' ', sizeof(ref));
				r = 0;
				c = 0;
			} else if (b == '\n') {
				r ^= 1;
				c = 0;
			} else if (b == '\r') {
				c = 0;
			} else if ((b < 0x08 || b >= 0x20) && c < 16) {
				ref[r][c++] = (char)b;
			}
		}
		PROP_ASSERT(dev.stray == 0);
		PROP_ASSERT(memcmp(&dev.ddram[0x00], ref[0], 16) == 0);
		PROP_ASSERT(memcmp(&dev.ddram[0x40], ref[1], 16) == 0);
	}
	return 0;
}
