/* SPDX-License-Identifier: GPL-2.0 */
/* Driver-internal state shared by core.c, lcd.c and buttons.c. */
#ifndef EMSY_LCD_PRIV_H
#define EMSY_LCD_PRIV_H

#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/miscdevice.h>
#include <linux/mutex.h>

#include "emsy_lcd_text.h"

struct dentry;

#define EMSY_XFER_LOG 256

/* One LCD bus transfer, kept for debugfs: kind is 'N' (init nibble), 'C' or 'D'. */
struct emsy_xfer {
	char kind;
	u8 val;
};

struct emsy_lcd {
	struct device *dev;
	struct gpio_desc *rs;
	struct gpio_desc *en;
	struct gpio_descs *data;	/* D4..D7 */
	struct gpio_descs *btns;	/* UP, DOWN, OK, BACK */
	struct dentry *dbg_dir;

	/* LCD: everything below is protected by lcd_lock (invariant I6) */
	struct mutex lcd_lock;
	struct lcd_cursor cur;
	struct miscdevice lcd_misc;
	struct emsy_xfer xfer[EMSY_XFER_LOG];
	unsigned int xfer_head;		/* oldest entry */
	unsigned int xfer_count;
};

int emsy_lcd_setup(struct emsy_lcd *p);
void emsy_lcd_teardown(struct emsy_lcd *p);
int emsy_btn_setup(struct emsy_lcd *p);
void emsy_btn_teardown(struct emsy_lcd *p);

#endif /* EMSY_LCD_PRIV_H */
