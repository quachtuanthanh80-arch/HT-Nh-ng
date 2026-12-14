/* SPDX-License-Identifier: GPL-2.0 */
/* Driver-internal state shared by core.c, lcd.c and buttons.c. */
#ifndef EMSY_LCD_PRIV_H
#define EMSY_LCD_PRIV_H

#include <linux/device.h>
#include <linux/gpio/consumer.h>

struct dentry;

struct emsy_lcd {
	struct device *dev;
	struct gpio_desc *rs;
	struct gpio_desc *en;
	struct gpio_descs *data;	/* D4..D7 */
	struct gpio_descs *btns;	/* UP, DOWN, OK, BACK */
	struct dentry *dbg_dir;
};

int emsy_lcd_setup(struct emsy_lcd *p);
void emsy_lcd_teardown(struct emsy_lcd *p);
int emsy_btn_setup(struct emsy_lcd *p);
void emsy_btn_teardown(struct emsy_lcd *p);

#endif /* EMSY_LCD_PRIV_H */
