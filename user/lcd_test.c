// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_test: exercises /dev/lcd (and, in the button task, /dev/buttons).
 * Prints PASS/FAIL per check. Exit: 0 all passed, 1 some failed, 2 cannot open a device.
 * Whether the LCD *looks* right is for the person watching it.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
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

int main(int argc, char **argv)
{
	int fd = lcd_open();

	(void)argc;
	(void)argv;
	if (fd < 0) {
		fprintf(stderr, "cannot open /dev/lcd: %s\n", strerror(errno));
		return 2;
	}
	lcd_checks(fd);
	close(fd);
	return failures ? 1 : 0;
}
