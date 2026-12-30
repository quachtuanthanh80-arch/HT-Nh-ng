// SPDX-License-Identifier: GPL-2.0
/*
 * gpio_edges: records every level change of raw GPIO lines, to measure how
 * long the buttons bounce. The emsy_lcd driver must be detached first, because
 * a line has only one user. Prints "gpio,level,ts_ns" (level 0 = pressed).
 *
 *   -c CHIP   chip label (pinctrl-bcm2711 on a Pi 4) or /dev/gpiochipN
 *   -l LIST   line numbers, e.g. 17,27,22,23
 *   -q MS     stop after MS milliseconds without a change
 * Exit 2: chip or lines not available, 4: the kernel dropped changes.
 * Changes closer together than the kernel's IRQ thread can follow are merged,
 * so the number of bounces is a minimum.
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define MAX_CHIPS 32
#define EVENT_BUFFER 1024

/* Opens the chip by path or label; prints the labels that exist if there is none. */
static int open_chip(const char *want)
{
	struct gpiochip_info info;
	char path[32];
	int pass, i, fd;

	if (want[0] == '/') {
		fd = open(want, O_RDONLY | O_CLOEXEC);
		if (fd < 0)
			fprintf(stderr, "gpio_edges: %s: %s\n", want, strerror(errno));
		return fd;
	}
	for (pass = 0; pass < 2; pass++) {
		if (pass)
			fprintf(stderr, "gpio_edges: no chip \"%s\"; found:\n", want);
		for (i = 0; i < MAX_CHIPS; i++) {
			snprintf(path, sizeof(path), "/dev/gpiochip%d", i);
			fd = open(path, O_RDONLY | O_CLOEXEC);
			if (fd < 0)
				continue;
			if (ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) == 0) {
				if (!pass && !strcmp(info.label, want))
					return fd;
				if (pass)
					fprintf(stderr, "  %s \"%s\"\n", path, info.label);
			}
			close(fd);
		}
	}
	return -1;
}

static unsigned int parse_lines(const char *list, struct gpio_v2_line_request *req)
{
	unsigned int n = 0;
	char *end;

	while (n < GPIO_V2_LINES_MAX) {
		req->offsets[n] = (unsigned int)strtoul(list, &end, 10);
		if (end == list)
			return 0;
		n++;
		if (!*end)
			return n;
		if (*end != ',')
			return 0;
		list = end + 1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	struct gpio_v2_line_request req = { .event_buffer_size = EVENT_BUFFER, .consumer = "gpio_edges" };
	const char *chip = NULL, *lines = NULL;
	unsigned int next_seq = 1;
	int quiet = -1, dropped = 0, fd, i;
	struct pollfd pfd = { .events = POLLIN };

	for (i = 1; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "-c"))
			chip = argv[i + 1];
		else if (!strcmp(argv[i], "-l"))
			lines = argv[i + 1];
		else if (!strcmp(argv[i], "-q"))
			quiet = atoi(argv[i + 1]);
		else
			break;
	}
	if (lines)
		req.num_lines = parse_lines(lines, &req);
	if (i < argc || !chip || !req.num_lines) {
		fprintf(stderr, "usage: gpio_edges -c CHIP -l N[,N...] [-q MS]\n");
		return 2;
	}

	fd = open_chip(chip);
	if (fd < 0)
		return 2;
	req.config.flags = GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_BIAS_PULL_UP |
			   GPIO_V2_LINE_FLAG_EDGE_RISING | GPIO_V2_LINE_FLAG_EDGE_FALLING;
	if (ioctl(fd, GPIO_V2_GET_LINE_IOCTL, &req) < 0) {
		fprintf(stderr, "gpio_edges: lines %s: %s\n", lines,
			errno == EBUSY ? "in use (detach the emsy_lcd driver first)" : strerror(errno));
		return 2;
	}
	printf("gpio,level,ts_ns\n");
	fflush(stdout);

	pfd.fd = req.fd;
	while (poll(&pfd, 1, quiet) != 0) {
		struct gpio_v2_line_event ev[16];
		ssize_t n = read(req.fd, ev, sizeof(ev));

		if (n < 0 && errno != EINTR) {
			perror("gpio_edges: read");
			return 2;
		}
		for (i = 0; i < (int)(n / (ssize_t)sizeof(ev[0])); i++) {
			dropped += ev[i].seqno != next_seq;
			next_seq = ev[i].seqno + 1;
			printf("%u,%d,%llu\n", ev[i].offset, ev[i].id == GPIO_V2_LINE_EVENT_RISING_EDGE,
			       (unsigned long long)ev[i].timestamp_ns);
		}
		fflush(stdout);
	}
	if (dropped) {
		fprintf(stderr, "gpio_edges: the kernel dropped changes %d time(s)\n", dropped);
		return 4;
	}
	return 0;
}
