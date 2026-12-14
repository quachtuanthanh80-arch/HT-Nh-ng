/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
/*
 * emsy_lcd user API: /dev/lcd ioctls and /dev/buttons event records.
 * Shared by the kernel driver and userspace programs.
 */
#ifndef _UAPI_EMSY_LCD_H
#define _UAPI_EMSY_LCD_H

#include <linux/types.h>
#include <linux/ioctl.h>

#define EMSY_LCD_ROWS 2
#define EMSY_LCD_COLS 16

enum {
	EMSY_BTN_UP = 0,
	EMSY_BTN_DOWN = 1,
	EMSY_BTN_OK = 2,
	EMSY_BTN_BACK = 3,
	EMSY_BTN_COUNT = 4,
};

enum {
	EMSY_CURSOR_HIDDEN = 0,
	EMSY_CURSOR_UNDERLINE = 1,
	EMSY_CURSOR_BLINK = 2,
};

/* One record per debounced press (pressed = 1) or release (pressed = 0). */
struct emsy_btn_event {
	__u64 timestamp_ns;	/* CLOCK_MONOTONIC, taken in the hard IRQ */
	__u8 button;		/* EMSY_BTN_* */
	__u8 pressed;
	__u8 pad[6];
};

struct emsy_lcd_pos {
	__u8 row;
	__u8 col;
};

struct emsy_lcd_glyph {
	__u8 index;		/* CGRAM slot 0..7, printed as byte 0x00..0x07 */
	__u8 rows[8];		/* 5 low bits used per row */
};

#define EMSY_LCD_IOC_MAGIC 'L'
#define LCD_IOC_CLEAR		_IO(EMSY_LCD_IOC_MAGIC, 0)
#define LCD_IOC_SET_CURSOR	_IOW(EMSY_LCD_IOC_MAGIC, 1, struct emsy_lcd_pos)
#define LCD_IOC_CURSOR_MODE	_IOW(EMSY_LCD_IOC_MAGIC, 2, __u32)
#define LCD_IOC_SET_CUSTOM_CHAR	_IOW(EMSY_LCD_IOC_MAGIC, 3, struct emsy_lcd_glyph)

#endif /* _UAPI_EMSY_LCD_H */
