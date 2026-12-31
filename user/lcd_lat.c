// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_lat: measures the time from a button press to the LCD showing a new
 * screen. Prints one CSV row per press, all times CLOCK_MONOTONIC ns:
 *   irq_ns   taken by the driver in the hard IRQ
 *   read_ns  this program has the event
 *   done_ns  all 32 characters were sent to the LCD
 *
 *   -n N   stop after N presses
 *   -q MS  stop after MS milliseconds without a press
 * Exit 2: cannot open, 3: device busy, 4: LCD write or button read/poll failed.
 * The LCD never shows the count, so the operator's own count stays independent.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "emsy_lcd.h"
#include "lcdio.h"

static unsigned long long mono_ns(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000000000ULL + (unsigned long long)ts.tv_nsec;
}

int main(int argc, char **argv)
{
	static const char *const names[EMSY_BTN_COUNT] = { "UP", "DOWN", "OK", "BACK" };
	int want = -1, quiet = -1, got = 0, lfd, bfd, i;
	struct emsy_btn_event ev;
	struct pollfd pfd = { .events = POLLIN };

	for (i = 1; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "-n"))
			want = atoi(argv[i + 1]);
		else if (!strcmp(argv[i], "-q"))
			quiet = atoi(argv[i + 1]);
		else
			break;
	}
	if (i < argc) {
		fprintf(stderr, "usage: lcd_lat [-n N] [-q MS]\n");
		return 2;
	}

	bfd = open("/dev/buttons", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	lfd = bfd < 0 ? -1 : lcd_open();
	if (lfd < 0) {
		fprintf(stderr, "lcd_lat: cannot open %s: %s\n", bfd < 0 ? "/dev/buttons" : "/dev/lcd",
			strerror(errno));
		return errno == EBUSY ? 3 : 2;
	}
	if (lcd_put_lines(lfd, "Do tre nut->LCD", "Hay bam nut"))
		return 4;
	while (read(bfd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev))
		; /* presses from before the measurement */
	printf("seq,button,irq_ns,read_ns,done_ns\n");
	fflush(stdout);

	pfd.fd = bfd;
	while (got != want) {
		unsigned long long read_ns, done_ns;
		ssize_t n = read(bfd, &ev, sizeof(ev));

		if (n != (ssize_t)sizeof(ev)) {
			int pr;

			if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))
				return 4;
			pr = poll(&pfd, 1, quiet);
			if (pr == 0)
				break;
			if (pr < 0) {
				if (errno == EINTR)
					continue;
				return 4;
			}
			if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
				return 4;
			continue;
		}
		read_ns = mono_ns();
		if (!ev.pressed)
			continue;
		if (lcd_put_lines(lfd, "Vua nhan nut:", names[ev.button % EMSY_BTN_COUNT]))
			return 4;
		done_ns = mono_ns();
		printf("%d,%u,%llu,%llu,%llu\n", ++got, ev.button, (unsigned long long)ev.timestamp_ns,
		       read_ns, done_ns);
		fflush(stdout);
	}
	return 0;
}
