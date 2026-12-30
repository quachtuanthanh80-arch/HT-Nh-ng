/* SPDX-License-Identifier: GPL-2.0 */
/* Running statistics of the button -> LCD latency, drawn on two LCD lines. */
#ifndef LATENCY_H
#define LATENCY_H
#include <stdint.h>

struct lat {
	unsigned int n;
	uint64_t sum_ns;
	uint64_t max_ns;
};

void lat_init(struct lat *l);
void lat_add(struct lat *l, uint64_t ns);
void lat_render(const struct lat *l, char lines[2][17]);

#endif
