/* SPDX-License-Identifier: GPL-2.0 */
/* Small helpers around /dev/lcd shared by lcd_test and lcd_menu. */
#ifndef LCDIO_H
#define LCDIO_H

int lcd_open(void);
/* Writes both rows, each padded with spaces to 16 columns. */
int lcd_put_lines(int fd, const char *l0, const char *l1);
int lcd_load_glyph(int fd, unsigned int index, const unsigned char rows[8]);

#endif
