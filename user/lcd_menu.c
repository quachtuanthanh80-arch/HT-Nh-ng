// SPDX-License-Identifier: GPL-2.0
/*
 * lcd_menu: the demo. A 4-item menu (clock, CPU/RAM bars, two-player duel, latency)
 * driven by /dev/buttons, drawn on /dev/lcd. Only changed cells are written.
 * Exits 1 if a device cannot be opened (systemd restarts it).
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "bars.h"
#include "clockfmt.h"
#include "duel.h"
#include "emsy_lcd.h"
#include "latency.h"
#include "lcdio.h"
#include "menu.h"
#include "screen.h"
#include "sysstat.h"

#define NS_PER_S 1000000000ULL
#define POLL_MS 50

static uint64_t mono_ns(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * NS_PER_S + (uint64_t)ts.tv_nsec;
}

static int read_text(const char *path, char *buf, size_t size)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0)
		return -1;
	n = read(fd, buf, size - 1);
	close(fd);
	if (n < 0)
		return -1;
	buf[n] = '\0';
	return 0;
}

struct res_state {
	struct cpu_sample prev;
	int have_prev;
	int cpu;
	int ram;
	uint64_t sampled_ns;
};

static void sample_resources(struct res_state *s, uint64_t now)
{
	char buf[4096];
	struct cpu_sample cur;

	if (s->have_prev && now - s->sampled_ns < NS_PER_S)
		return;
	s->sampled_ns = now;
	if (!read_text("/proc/stat", buf, sizeof(buf)) && !parse_proc_stat(buf, &cur)) {
		s->cpu = cpu_percent(s->have_prev ? &s->prev : NULL, &cur);
		s->prev = cur;
		s->have_prev = 1;
	}
	if (!read_text("/proc/meminfo", buf, sizeof(buf)))
		parse_meminfo(buf, &s->ram);
}

/* Writes only what differs from `shown`, then records it as shown. */
static void draw(int lfd, char shown[2][17], const char next[2][17])
{
	struct lcd_write w[SCREEN_MAX_WRITES];
	int n = screen_diff(shown, next, w), i;

	for (i = 0; i < n; i++) {
		struct emsy_lcd_pos pos = { .row = w[i].row, .col = w[i].col };

		if (ioctl(lfd, LCD_IOC_SET_CURSOR, &pos) == 0)
			(void)!write(lfd, w[i].text, w[i].len);
	}
	screen_apply(shown, w, n);
}

/*
 * A press on the latency screen: redraw all 32 cells and add the time from the
 * driver's stamp to the last character. The new numbers are drawn afterwards.
 */
static void measure_press(int lfd, struct lat *l, char shown[2][17], uint64_t event_ns)
{
	char lines[2][17];
	uint64_t done;

	lat_render(l, lines);
	if (lcd_put_lines(lfd, lines[0], lines[1]))
		return;
	done = mono_ns();
	lat_add(l, done >= event_ns ? done - event_ns : 0);
	snprintf(shown[0], 17, "%-16s", lines[0]);
	snprintf(shown[1], 17, "%-16s", lines[1]);
}

int main(void)
{
	char shown[2][17], next[2][17];
	struct res_state res = { .have_prev = 0 };
	struct menu m;
	struct duel d;
	struct lat l;
	unsigned int level;
	int lfd, bfd;

	lfd = lcd_open();
	bfd = open("/dev/buttons", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (lfd < 0 || bfd < 0) {
		fprintf(stderr, "lcd_menu: cannot open %s: %s\n", lfd < 0 ? "/dev/lcd" : "/dev/buttons",
			strerror(errno));
		return 1;
	}
	for (level = 1; level <= 5; level++) {
		unsigned char rows[8];

		bar_glyph(level, rows);
		lcd_load_glyph(lfd, level, rows);
	}
	ioctl(lfd, LCD_IOC_CLEAR);
	memset(shown, ' ', sizeof(shown));
	shown[0][16] = '\0';
	shown[1][16] = '\0';
	menu_init(&m);
	duel_init(&d);
	lat_init(&l);
	srand((unsigned int)mono_ns());

	for (;;) {
		struct pollfd pfd = { .fd = bfd, .events = POLLIN };
		struct emsy_btn_event ev;
		uint64_t now;
		ssize_t n;
		int pr;

		pr = poll(&pfd, 1, POLL_MS);
		if (pr < 0 && errno != EINTR)
			return 1;
		if (pr > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)))
			return 1;
		while ((n = read(bfd, &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
			enum screen before = m.scr;

			if (!ev.pressed)
				continue;
			menu_button(&m, ev.button);
			if (m.scr == SCR_LAT) {
				if (before != SCR_LAT)
					lat_init(&l);
				else
					measure_press(lfd, &l, shown, ev.timestamp_ns);
			}
			if (m.scr != SCR_DUEL)
				continue;
			if (before != SCR_DUEL)
				duel_init(&d);
			else if (ev.button == EMSY_BTN_OK)
				duel_start(&d, ev.timestamp_ns, mono_ns(), 2000 + (unsigned int)(rand() % 3000));
			else
				duel_press(&d, ev.button == EMSY_BTN_DOWN, ev.timestamp_ns);
		}
		if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))
			return 1;

		now = mono_ns();
		memset(next, 0, sizeof(next));
		switch (m.scr) {
		case SCR_MENU:
			menu_render(&m, next);
			break;
		case SCR_CLOCK: {
			time_t t = time(NULL);
			struct tm tm;

			localtime_r(&t, &tm);
			clock_render(&tm, next);
			break;
		}
		case SCR_RES:
			sample_resources(&res, now);
			res_render(res.cpu, res.ram, next);
			break;
		case SCR_DUEL:
			duel_tick(&d, now);
			if (d.st == D_GO_DUE) {
				struct duel go = d;

				go.st = D_GO;
				duel_render(&go, next);
				draw(lfd, shown, next);
				duel_shown(&d, mono_ns());
				continue;
			}
			duel_render(&d, next);
			break;
		case SCR_LAT:
			lat_render(&l, next);
			break;
		}
		draw(lfd, shown, next);
	}
}
