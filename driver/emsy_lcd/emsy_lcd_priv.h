/* SPDX-License-Identifier: GPL-2.0 */
/* Driver-internal state shared by core.c, lcd.c and buttons.c. */
#ifndef EMSY_LCD_PRIV_H
#define EMSY_LCD_PRIV_H

#include <linux/atomic.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/miscdevice.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <linux/workqueue.h>

#include "emsy_debounce.h"
#include "emsy_lcd.h"
#include "emsy_lcd_text.h"
#include "emsy_ring.h"

struct dentry;

#define EMSY_XFER_LOG 256

/* One LCD bus transfer, kept for debugfs: kind is 'N' (init nibble), 'C' or 'D'. */
struct emsy_xfer {
	char kind;
	u8 val;
};

struct emsy_lcd;

struct emsy_btn {
	struct emsy_lcd *p;
	u8 id;				/* EMSY_BTN_* */
	int irq;
	u64 edge_ns;			/* written by the hard IRQ handler */
	struct mutex lock;		/* serializes GPIO read, debounce, emit; before ring_lock */
	struct debounce db;		/* protected by lock */
	struct delayed_work settle;	/* re-reads the level when the window ends */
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

	/* buttons */
	struct emsy_btn btn[EMSY_BTN_COUNT];
	spinlock_t ring_lock;		/* ring (locked after btn->lock) */
	struct emsy_ring ring;
	wait_queue_head_t wq;
	atomic_t btn_open;		/* single opener */
	struct miscdevice btn_misc;
};

int emsy_lcd_setup(struct emsy_lcd *p);
void emsy_lcd_teardown(struct emsy_lcd *p);
int emsy_btn_setup(struct emsy_lcd *p);
void emsy_btn_teardown(struct emsy_lcd *p);

#endif /* EMSY_LCD_PRIV_H */
