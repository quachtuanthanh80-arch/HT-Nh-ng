// SPDX-License-Identifier: GPL-2.0
/*
 * sim_bounce <line> <pattern>[:ms] — VM test helper for gpio-sim.
 * Each 'd' pulls the line down (button pressed, active low), each 'u' pulls it
 * up; after every step it sleeps ms milliseconds (default 2).
 */
#include <fcntl.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int set_pull(const char *path, const char *value)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0)
		return -1;
	n = write(fd, value, strlen(value));
	close(fd);
	return n == (ssize_t)strlen(value) ? 0 : -1;
}

static void sleep_ms(long ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };

	nanosleep(&ts, NULL);
}

int main(int argc, char **argv)
{
	char pattern[256], path_glob[128];
	const char *p;
	char *colon;
	long ms = 2;
	glob_t g;

	if (argc != 3 || strlen(argv[2]) >= sizeof(pattern)) {
		fprintf(stderr, "usage: sim_bounce <line> <pattern>[:ms]\n");
		return 2;
	}
	strcpy(pattern, argv[2]);
	colon = strchr(pattern, ':');
	if (colon) {
		*colon = '\0';
		ms = atol(colon + 1);
	}
	snprintf(path_glob, sizeof(path_glob),
		 "/sys/devices/platform/*gpio-sim*/gpiochip*/sim_gpio%d/pull", atoi(argv[1]));
	if (glob(path_glob, 0, NULL, &g) != 0 || g.gl_pathc != 1) {
		fprintf(stderr, "no unique gpio-sim line for %s\n", path_glob);
		return 2;
	}
	for (p = pattern; *p; p++) {
		if (*p != 'd' && *p != 'u') {
			fprintf(stderr, "bad step '%c'\n", *p);
			return 2;
		}
		if (set_pull(g.gl_pathv[0], *p == 'd' ? "pull-down" : "pull-up")) {
			perror(g.gl_pathv[0]);
			return 1;
		}
		sleep_ms(ms);
	}
	globfree(&g);
	return 0;
}
