// SPDX-License-Identifier: GPL-2.0
/*
 * HD44780 in 4-bit mode on GPIO lines, and /dev/lcd.
 *
 * RW is tied to GND, so the busy flag cannot be read: every command is
 * followed by a fixed delay longer than the datasheet execution time.
 */
#include <linux/bitmap.h>
#include <linux/debugfs.h>
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/lockdep.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>

#include "emsy_lcd.h"
#include "emsy_lcd_priv.h"

#define LCD_CMD_CLEAR		0x01
#define LCD_CMD_HOME		0x02
#define LCD_CMD_ENTRY_INC	0x06
#define LCD_CMD_DISPLAY		0x08	/* | 0x04 display on, 0x02 cursor, 0x01 blink */
#define LCD_CMD_FUNC_4BIT_2LINE	0x28
#define LCD_CMD_CGRAM		0x40
#define LCD_CMD_DDRAM		0x80
#define LCD_WRITE_CHUNK		64

static void emsy_xfer_log(struct emsy_lcd *p, char kind, u8 val)
{
	unsigned int slot = (p->xfer_head + p->xfer_count) % EMSY_XFER_LOG;

	p->xfer[slot].kind = kind;
	p->xfer[slot].val = val;
	if (p->xfer_count < EMSY_XFER_LOG)
		p->xfer_count++;
	else
		p->xfer_head = (p->xfer_head + 1) % EMSY_XFER_LOG;
}

/* Put one nibble on D4..D7 and strobe E (E high >= 450 ns). */
static void emsy_lcd_nibble(struct emsy_lcd *p, u8 nibble)
{
	DECLARE_BITMAP(bits, 4);

	bits[0] = nibble & 0x0F;
	gpiod_set_array_value_cansleep(p->data->ndescs, p->data->desc, p->data->info, bits);
	gpiod_set_value_cansleep(p->en, 1);
	udelay(1);
	gpiod_set_value_cansleep(p->en, 0);
	udelay(1);
}

static void emsy_lcd_byte(struct emsy_lcd *p, bool rs, u8 val)
{
	lockdep_assert_held(&p->lcd_lock);
	gpiod_set_value_cansleep(p->rs, rs);
	emsy_lcd_nibble(p, val >> 4);
	emsy_lcd_nibble(p, val & 0x0F);
	emsy_xfer_log(p, rs ? 'D' : 'C', val);
}

static void emsy_lcd_cmd(struct emsy_lcd *p, u8 cmd)
{
	emsy_lcd_byte(p, false, cmd);
	if (cmd == LCD_CMD_CLEAR || cmd == LCD_CMD_HOME)
		usleep_range(2000, 2500);	/* datasheet: 1.52 ms */
	else
		usleep_range(50, 100);		/* datasheet: 37 us */
}

static void emsy_lcd_data(struct emsy_lcd *p, u8 val)
{
	emsy_lcd_byte(p, true, val);
	usleep_range(50, 100);
}

static void emsy_lcd_init_nibble(struct emsy_lcd *p, u8 nibble)
{
	emsy_lcd_nibble(p, nibble);
	emsy_xfer_log(p, 'N', nibble);
}

/* Datasheet "initializing by instruction", 4-bit interface. */
static void emsy_lcd_hw_init(struct emsy_lcd *p)
{
	lockdep_assert_held(&p->lcd_lock);
	gpiod_set_value_cansleep(p->rs, 0);
	msleep(50);
	emsy_lcd_init_nibble(p, 0x3);
	usleep_range(5000, 6000);
	emsy_lcd_init_nibble(p, 0x3);
	usleep_range(150, 200);
	emsy_lcd_init_nibble(p, 0x3);
	usleep_range(150, 200);
	emsy_lcd_init_nibble(p, 0x2);
	usleep_range(150, 200);
	emsy_lcd_cmd(p, LCD_CMD_FUNC_4BIT_2LINE);
	emsy_lcd_cmd(p, LCD_CMD_DISPLAY | 0x04);
	emsy_lcd_cmd(p, LCD_CMD_CLEAR);
	emsy_lcd_cmd(p, LCD_CMD_ENTRY_INC);
	p->cur.row = 0;
	p->cur.col = 0;
}

static struct emsy_lcd *file_lcd(struct file *file)
{
	return container_of(file->private_data, struct emsy_lcd, lcd_misc);
}

static ssize_t emsy_lcd_write(struct file *file, const char __user *buf,
			      size_t count, loff_t *ppos)
{
	struct emsy_lcd *p = file_lcd(file);
	u8 chunk[LCD_WRITE_CHUNK];
	size_t done = 0;

	while (done < count) {
		size_t n = min_t(size_t, count - done, sizeof(chunk)), i;

		if (copy_from_user(chunk, buf + done, n))
			return done ? done : -EFAULT;
		mutex_lock(&p->lcd_lock);
		for (i = 0; i < n; i++) {
			struct lcd_op op = lcd_text_step(&p->cur, chunk[i]);

			switch (op.kind) {
			case LCD_OP_CHAR:
				emsy_lcd_data(p, op.value);
				break;
			case LCD_OP_CLEAR:
				emsy_lcd_cmd(p, LCD_CMD_CLEAR);
				break;
			case LCD_OP_GOTO:
				emsy_lcd_cmd(p, LCD_CMD_DDRAM | op.value);
				break;
			case LCD_OP_NONE:
				break;
			}
		}
		mutex_unlock(&p->lcd_lock);
		done += n;
	}
	return count;
}

static long emsy_lcd_ioctl_locked(struct emsy_lcd *p, unsigned int cmd, void __user *arg)
{
	struct emsy_lcd_glyph glyph;
	struct emsy_lcd_pos pos;
	u32 mode;
	int i;

	switch (cmd) {
	case LCD_IOC_CLEAR:
		emsy_lcd_cmd(p, LCD_CMD_CLEAR);
		p->cur.row = 0;
		p->cur.col = 0;
		return 0;
	case LCD_IOC_SET_CURSOR:
		if (copy_from_user(&pos, arg, sizeof(pos)))
			return -EFAULT;
		if (pos.row >= EMSY_LCD_ROWS || pos.col >= EMSY_LCD_COLS)
			return -EINVAL;
		p->cur.row = pos.row;
		p->cur.col = pos.col;
		emsy_lcd_cmd(p, LCD_CMD_DDRAM | lcd_ddram_addr(pos.row, pos.col));
		return 0;
	case LCD_IOC_CURSOR_MODE:
		if (copy_from_user(&mode, arg, sizeof(mode)))
			return -EFAULT;
		switch (mode) {
		case EMSY_CURSOR_HIDDEN:
			emsy_lcd_cmd(p, LCD_CMD_DISPLAY | 0x04);
			return 0;
		case EMSY_CURSOR_UNDERLINE:
			emsy_lcd_cmd(p, LCD_CMD_DISPLAY | 0x04 | 0x02);
			return 0;
		case EMSY_CURSOR_BLINK:
			emsy_lcd_cmd(p, LCD_CMD_DISPLAY | 0x04 | 0x01);
			return 0;
		}
		return -EINVAL;
	case LCD_IOC_SET_CUSTOM_CHAR:
		if (copy_from_user(&glyph, arg, sizeof(glyph)))
			return -EFAULT;
		if (glyph.index > 7)
			return -EINVAL;
		emsy_lcd_cmd(p, LCD_CMD_CGRAM | (glyph.index << 3));
		for (i = 0; i < 8; i++)
			emsy_lcd_data(p, glyph.rows[i] & 0x1F);
		/* CGRAM writes moved the address counter: go back to the cursor */
		emsy_lcd_cmd(p, LCD_CMD_DDRAM |
			     lcd_ddram_addr(p->cur.row, min_t(u8, p->cur.col, EMSY_LCD_COLS - 1)));
		return 0;
	}
	return -ENOTTY;
}

static long emsy_lcd_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct emsy_lcd *p = file_lcd(file);
	long ret;

	mutex_lock(&p->lcd_lock);
	ret = emsy_lcd_ioctl_locked(p, cmd, (void __user *)arg);
	mutex_unlock(&p->lcd_lock);
	return ret;
}

static const struct file_operations emsy_lcd_fops = {
	.owner = THIS_MODULE,
	.write = emsy_lcd_write,
	.unlocked_ioctl = emsy_lcd_ioctl,
	.compat_ioctl = compat_ptr_ioctl,
	.llseek = noop_llseek,
};

/* debugfs "xfer": read lists the last transfers, any write clears them. */
static int emsy_xfer_show(struct seq_file *s, void *unused)
{
	struct emsy_lcd *p = s->private;
	unsigned int i;

	mutex_lock(&p->lcd_lock);
	for (i = 0; i < p->xfer_count; i++) {
		const struct emsy_xfer *x = &p->xfer[(p->xfer_head + i) % EMSY_XFER_LOG];

		if (x->kind == 'N')
			seq_printf(s, "N %X\n", x->val);
		else
			seq_printf(s, "%c %02X\n", x->kind, x->val);
	}
	mutex_unlock(&p->lcd_lock);
	return 0;
}

static int emsy_xfer_open(struct inode *inode, struct file *file)
{
	return single_open(file, emsy_xfer_show, inode->i_private);
}

static ssize_t emsy_xfer_clear(struct file *file, const char __user *buf,
			       size_t count, loff_t *ppos)
{
	struct emsy_lcd *p = ((struct seq_file *)file->private_data)->private;

	mutex_lock(&p->lcd_lock);
	p->xfer_head = 0;
	p->xfer_count = 0;
	mutex_unlock(&p->lcd_lock);
	return count;
}

static const struct file_operations emsy_xfer_fops = {
	.owner = THIS_MODULE,
	.open = emsy_xfer_open,
	.read = seq_read,
	.write = emsy_xfer_clear,
	.llseek = seq_lseek,
	.release = single_release,
};

int emsy_lcd_setup(struct emsy_lcd *p)
{
	int ret;

	mutex_init(&p->lcd_lock);
	mutex_lock(&p->lcd_lock);
	emsy_lcd_hw_init(p);
	mutex_unlock(&p->lcd_lock);

	p->lcd_misc.minor = MISC_DYNAMIC_MINOR;
	p->lcd_misc.name = "lcd";
	p->lcd_misc.fops = &emsy_lcd_fops;
	p->lcd_misc.parent = p->dev;
	p->lcd_misc.mode = 0666;
	ret = misc_register(&p->lcd_misc);
	if (ret) {
		mutex_destroy(&p->lcd_lock);
		return ret;
	}
	debugfs_create_file("xfer", 0600, p->dbg_dir, p, &emsy_xfer_fops);
	return 0;
}

void emsy_lcd_teardown(struct emsy_lcd *p)
{
	misc_deregister(&p->lcd_misc);
	mutex_destroy(&p->lcd_lock);
}
