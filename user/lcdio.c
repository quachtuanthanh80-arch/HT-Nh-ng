// SPDX-License-Identifier: GPL-2.0
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "emsy_lcd.h"
#include "lcdio.h"

int lcd_open(void)
{
	return open("/dev/lcd", O_WRONLY | O_CLOEXEC);
}

int lcd_put_lines(int fd, const char *l0, const char *l1)
{
	const char *lines[2] = { l0, l1 };
	int row;

	for (row = 0; row < 2; row++) {
		struct emsy_lcd_pos pos = { .row = (unsigned char)row, .col = 0 };
		char buf[EMSY_LCD_COLS];
		size_t n = strnlen(lines[row], EMSY_LCD_COLS);

		memset(buf, ' ', sizeof(buf));
		memcpy(buf, lines[row], n);
		if (ioctl(fd, LCD_IOC_SET_CURSOR, &pos) < 0 ||
		    write(fd, buf, sizeof(buf)) != (ssize_t)sizeof(buf))
			return -1;
	}
	return 0;
}

int lcd_load_glyph(int fd, unsigned int index, const unsigned char rows[8])
{
	struct emsy_lcd_glyph g = { .index = (unsigned char)index };

	memcpy(g.rows, rows, sizeof(g.rows));
	return ioctl(fd, LCD_IOC_SET_CUSTOM_CHAR, &g);
}
