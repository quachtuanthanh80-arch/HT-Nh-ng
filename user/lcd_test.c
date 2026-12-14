// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_test: exercises /dev/lcd (and, in the button task, /dev/buttons).
 * Prints PASS/FAIL per check. Exit: 0 all passed, 1 some failed, 2 cannot open a device.
 * Whether the LCD *looks* right is for the person watching it.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "emsy_lcd.h"
#include "lcdio.h"

static int failures;

static void report(const char *name, int ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", name);
	failures += !ok;
}

/* ioctl must fail with the given errno */
static int fails_with(int ret, int err)
{
	return ret < 0 && errno == err;
}

static void lcd_checks(int fd)
{
	struct emsy_lcd_pos pos;
	unsigned char rows[8];
	__u32 mode;
	int i, ok;

	report("clear_ok", ioctl(fd, LCD_IOC_CLEAR) == 0);

	pos = (struct emsy_lcd_pos){ .row = 1, .col = 15 };
	report("cursor_ok", ioctl(fd, LCD_IOC_SET_CURSOR, &pos) == 0);
	pos = (struct emsy_lcd_pos){ .row = 2, .col = 0 };
	report("cursor_bad_row", fails_with(ioctl(fd, LCD_IOC_SET_CURSOR, &pos), EINVAL));
	pos = (struct emsy_lcd_pos){ .row = 0, .col = 16 };
	report("cursor_bad_col", fails_with(ioctl(fd, LCD_IOC_SET_CURSOR, &pos), EINVAL));

	ok = 1;
	for (mode = EMSY_CURSOR_HIDDEN; mode <= EMSY_CURSOR_BLINK; mode++)
		ok &= ioctl(fd, LCD_IOC_CURSOR_MODE, &mode) == 0;
	report("mode_ok", ok);
	mode = 3;
	report("mode_bad", fails_with(ioctl(fd, LCD_IOC_CURSOR_MODE, &mode), EINVAL));
	mode = EMSY_CURSOR_HIDDEN;
	ioctl(fd, LCD_IOC_CURSOR_MODE, &mode);

	for (i = 0; i < 8; i++)
		rows[i] = (unsigned char)(i & 1 ? 0x15 : 0x0A); /* checkerboard */
	report("glyph_ok", lcd_load_glyph(fd, 7, rows) == 0);
	report("glyph_bad", fails_with(lcd_load_glyph(fd, 8, rows), EINVAL));
	report("unknown_ioctl", fails_with(ioctl(fd, _IO(EMSY_LCD_IOC_MAGIC, 99)), ENOTTY));

	report("lines_ok", lcd_put_lines(fd, "lcd_test OK", "glyph: \x07") == 0);
}

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

static void drain(int bfd)
{
	struct emsy_btn_event ev[8];

	while (read(bfd, ev, sizeof(ev)) > 0)
		;
}

/* Waits up to 10 s for exactly one press and one release of `button`, nothing else. */
static int expect_tap(int bfd, int button)
{
	long long deadline = now_ms() + 10000;
	int pressed = 0, released = 0;

	while (!(pressed && released)) {
		struct pollfd pfd = { .fd = bfd, .events = POLLIN };
		struct emsy_btn_event ev;
		long long left = deadline - now_ms();

		if (left <= 0 || poll(&pfd, 1, (int)left) <= 0)
			return 0;
		while (read(bfd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
			if (ev.button != button || (ev.pressed && pressed) || (!ev.pressed && !pressed))
				return 0;
			if (ev.pressed)
				pressed = 1;
			else
				released = 1;
		}
	}
	usleep(100000);	/* a bounce after the release would show up here */
	{
		struct emsy_btn_event extra;

		return read(bfd, &extra, sizeof(extra)) < 0 && errno == EAGAIN;
	}
}

/* Returns 0, or the exit code to stop with (2 cannot open, 3 busy). */
static int button_checks(int lcd_fd, int interactive)
{
	static const char *const names[EMSY_BTN_COUNT] = { "UP", "DOWN", "OK", "BACK" };
	struct emsy_btn_event ev;
	int bfd, other, b;

	bfd = open("/dev/buttons", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (bfd < 0) {
		if (errno == EBUSY) {
			printf("/dev/buttons busy: stop lcd-menu first (sudo systemctl stop lcd-menu)\n");
			return 3;
		}
		fprintf(stderr, "cannot open /dev/buttons: %s\n", strerror(errno));
		return 2;
	}
	other = open("/dev/buttons", O_RDONLY | O_CLOEXEC);
	report("buttons_busy", other < 0 && errno == EBUSY);
	if (other >= 0)
		close(other);
	drain(bfd);
	report("buttons_nonblock", read(bfd, &ev, sizeof(ev)) < 0 && errno == EAGAIN);
	report("buttons_short_read", read(bfd, &ev, sizeof(ev) - 1) < 0 && errno == EINVAL);

	for (b = 0; interactive && b < EMSY_BTN_COUNT; b++) {
		char line[17], name[16];

		snprintf(line, sizeof(line), "Bam %s", names[b]);
		printf("%s\n", line);
		fflush(stdout);
		lcd_put_lines(lcd_fd, "lcd_test", line);
		snprintf(name, sizeof(name), "btn_%s", names[b]);
		for (char *c = name; *c; c++)
			*c = (char)(*c >= 'A' && *c <= 'Z' ? *c - 'A' + 'a' : *c);
		report(name, expect_tap(bfd, b));
	}
	close(bfd);
	return 0;
}

int main(int argc, char **argv)
{
	int interactive = !(argc > 1 && !strcmp(argv[1], "--no-buttons"));
	int fd = lcd_open(), stop;

	if (fd < 0) {
		fprintf(stderr, "cannot open /dev/lcd: %s\n", strerror(errno));
		return 2;
	}
	lcd_checks(fd);
	stop = button_checks(fd, interactive);
	close(fd);
	if (stop)
		return stop;
	return failures ? 1 : 0;
}
