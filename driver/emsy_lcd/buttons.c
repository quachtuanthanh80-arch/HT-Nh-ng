// SPDX-License-Identifier: GPL-2.0
/*
 * Four buttons: one interrupt per line on both edges.
 *
 * The hard IRQ handler only records the time (so the reaction test measures
 * the real press). The threaded handler may sleep: it reads the level and
 * runs the debounce decision. A delayed work re-reads the level when the
 * 20 ms window closes, so a tap shorter than the window still gets its release.
 */
#include <linux/fs.h>
#include <linux/interrupt.h>
#include <linux/jiffies.h>
#include <linux/ktime.h>
#include <linux/poll.h>
#include <linux/uaccess.h>

#include "emsy_lcd_priv.h"

static void emsy_btn_emit(struct emsy_lcd *p, u8 id, bool pressed, u64 ts)
{
	struct emsy_btn_event ev = { .timestamp_ns = ts, .button = id, .pressed = pressed };
	unsigned long flags;

	spin_lock_irqsave(&p->ring_lock, flags);
	emsy_ring_push(&p->ring, &ev);
	spin_unlock_irqrestore(&p->ring_lock, flags);
	wake_up_interruptible(&p->wq);
}

static irqreturn_t emsy_btn_hardirq(int irq, void *data)
{
	struct emsy_btn *b = data;

	WRITE_ONCE(b->edge_ns, ktime_get_ns());
	return IRQ_WAKE_THREAD;
}

static irqreturn_t emsy_btn_thread(int irq, void *data)
{
	struct emsy_btn *b = data;
	struct emsy_lcd *p = b->p;
	u64 ts = READ_ONCE(b->edge_ns);
	int level = gpiod_get_value_cansleep(p->btns->desc[b->id]);
	bool emit;

	if (level < 0)
		return IRQ_HANDLED;
	mutex_lock(&p->btn_lock);
	emit = debounce_edge(&b->db, ts, level);
	mutex_unlock(&p->btn_lock);
	if (emit) {
		emsy_btn_emit(p, b->id, level, ts);
		mod_delayed_work(system_wq, &b->settle, nsecs_to_jiffies(EMSY_DEBOUNCE_NS) + 1);
	}
	return IRQ_HANDLED;
}

static void emsy_btn_settle(struct work_struct *work)
{
	struct emsy_btn *b = container_of(to_delayed_work(work), struct emsy_btn, settle);
	struct emsy_lcd *p = b->p;
	int level = gpiod_get_value_cansleep(p->btns->desc[b->id]);
	bool emit;

	if (level < 0)
		return;
	mutex_lock(&p->btn_lock);
	emit = debounce_timeout(&b->db, level);
	mutex_unlock(&p->btn_lock);
	if (emit)
		emsy_btn_emit(p, b->id, level, ktime_get_ns());
}

static struct emsy_lcd *file_btn(struct file *file)
{
	return container_of(file->private_data, struct emsy_lcd, btn_misc);
}

static int emsy_btn_open(struct inode *inode, struct file *file)
{
	struct emsy_lcd *p = file_btn(file);

	if (atomic_cmpxchg(&p->btn_open, 0, 1))
		return -EBUSY;
	return 0;
}

static int emsy_btn_release(struct inode *inode, struct file *file)
{
	atomic_set(&file_btn(file)->btn_open, 0);
	return 0;
}

static bool emsy_btn_pending(struct emsy_lcd *p)
{
	unsigned long flags;
	bool pending;

	spin_lock_irqsave(&p->ring_lock, flags);
	pending = p->ring.count > 0;
	spin_unlock_irqrestore(&p->ring_lock, flags);
	return pending;
}

static ssize_t emsy_btn_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
	struct emsy_lcd *p = file_btn(file);
	struct emsy_btn_event ev[EMSY_RING_SIZE];
	size_t want = min_t(size_t, count / sizeof(ev[0]), EMSY_RING_SIZE), n = 0;
	unsigned long flags;
	int ret;

	if (!want)
		return -EINVAL;
	for (;;) {
		spin_lock_irqsave(&p->ring_lock, flags);
		while (n < want && emsy_ring_pop(&p->ring, &ev[n]))
			n++;
		spin_unlock_irqrestore(&p->ring_lock, flags);
		if (n)
			break;
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		ret = wait_event_interruptible(p->wq, emsy_btn_pending(p));
		if (ret)
			return ret;
	}
	if (copy_to_user(buf, ev, n * sizeof(ev[0])))
		return -EFAULT;
	return n * sizeof(ev[0]);
}

static __poll_t emsy_btn_poll(struct file *file, poll_table *wait)
{
	struct emsy_lcd *p = file_btn(file);

	poll_wait(file, &p->wq, wait);
	return emsy_btn_pending(p) ? EPOLLIN | EPOLLRDNORM : 0;
}

static const struct file_operations emsy_btn_fops = {
	.owner = THIS_MODULE,
	.open = emsy_btn_open,
	.release = emsy_btn_release,
	.read = emsy_btn_read,
	.poll = emsy_btn_poll,
	.llseek = noop_llseek,
};

int emsy_btn_setup(struct emsy_lcd *p)
{
	int i, ret;

	mutex_init(&p->btn_lock);
	spin_lock_init(&p->ring_lock);
	init_waitqueue_head(&p->wq);
	atomic_set(&p->btn_open, 0);

	for (i = 0; i < EMSY_BTN_COUNT; i++) {
		struct emsy_btn *b = &p->btn[i];
		int level = gpiod_get_value_cansleep(p->btns->desc[i]);

		if (level < 0)
			return level;
		b->p = p;
		b->id = i;
		b->db.reported = level;
		INIT_DELAYED_WORK(&b->settle, emsy_btn_settle);
		b->irq = gpiod_to_irq(p->btns->desc[i]);
		if (b->irq < 0)
			return dev_err_probe(p->dev, b->irq, "button %d has no IRQ\n", i);
		ret = devm_request_threaded_irq(p->dev, b->irq, emsy_btn_hardirq, emsy_btn_thread,
						IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING |
						IRQF_ONESHOT, "emsy_btn", b);
		if (ret)
			return dev_err_probe(p->dev, ret, "button %d IRQ\n", i);
	}

	p->btn_misc.minor = MISC_DYNAMIC_MINOR;
	p->btn_misc.name = "buttons";
	p->btn_misc.fops = &emsy_btn_fops;
	p->btn_misc.parent = p->dev;
	p->btn_misc.mode = 0666;
	return misc_register(&p->btn_misc);
}

void emsy_btn_teardown(struct emsy_lcd *p)
{
	int i;

	misc_deregister(&p->btn_misc);
	for (i = 0; i < EMSY_BTN_COUNT; i++) {
		disable_irq(p->btn[i].irq);
		cancel_delayed_work_sync(&p->btn[i].settle);
	}
	mutex_destroy(&p->btn_lock);
}
