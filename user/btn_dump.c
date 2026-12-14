// SPDX-License-Identifier: GPL-2.0
/*
 * btn_dump: print /dev/buttons events as "button pressed timestamp_ns".
 *   -n N      exit 0 after N events
 *   -t MS     exit 1 if MS milliseconds pass first (overall deadline)
 *   --drain   print what is queued now and exit 0
 * Exit 2: cannot open, 3: device busy.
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

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

/* Prints every event read; returns how many, or -1 with errno set. */
static int dump(int fd)
{
	struct emsy_btn_event ev[EMSY_BTN_COUNT * 8];
	ssize_t n = read(fd, ev, sizeof(ev));
	int i;

	if (n < 0)
		return -1;
	for (i = 0; i < (int)(n / (ssize_t)sizeof(ev[0])); i++)
		printf("%u %u %llu\n", ev[i].button, ev[i].pressed,
		       (unsigned long long)ev[i].timestamp_ns);
	fflush(stdout);
	return i;
}

int main(int argc, char **argv)
{
	long long deadline = -1;
	int want = -1, drain = 0, got = 0, fd, i;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--drain"))
			drain = 1;
		else if (!strcmp(argv[i], "-n") && i + 1 < argc)
			want = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-t") && i + 1 < argc)
			deadline = now_ms() + atoi(argv[++i]);
		else {
			fprintf(stderr, "usage: btn_dump [-n N] [-t MS] [--drain]\n");
			return 2;
		}
	}

	fd = open("/dev/buttons", O_RDONLY | O_CLOEXEC | (drain ? O_NONBLOCK : 0));
	if (fd < 0) {
		fprintf(stderr, "cannot open /dev/buttons: %s\n", strerror(errno));
		return errno == EBUSY ? 3 : 2;
	}
	if (drain) {
		while (dump(fd) > 0)
			;
		return errno == EAGAIN ? 0 : 2;
	}
	while (want < 0 || got < want) {
		struct pollfd pfd = { .fd = fd, .events = POLLIN };
		int timeout = deadline < 0 ? -1 : (int)(deadline - now_ms());
		int n;

		if (deadline >= 0 && timeout <= 0)
			return 1;
		if (poll(&pfd, 1, timeout) == 0)
			return 1;
		n = dump(fd);
		if (n < 0)
			return 2;
		got += n;
	}
	return 0;
}
