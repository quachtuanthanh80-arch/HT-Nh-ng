/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Seeded random property testing. PROP_SEED replays a run, PROP_ITERS sets
 * the iteration count. The seed is always printed so a failure can be replayed.
 */
#ifndef PROP_H
#define PROP_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint64_t prop_state;
static unsigned long prop_iter;
static unsigned long prop_iters = 20000;
static uint64_t prop_seed;

static inline uint64_t prop_rand(void)
{
	/* xorshift64* */
	prop_state ^= prop_state >> 12;
	prop_state ^= prop_state << 25;
	prop_state ^= prop_state >> 27;
	return prop_state * 0x2545F4914F6CDD1DULL;
}

/* Uniform-ish value in [0, n). */
static inline uint64_t prop_below(uint64_t n) { return n ? prop_rand() % n : 0; }

static inline void prop_init(const char *name)
{
	const char *s = getenv("PROP_SEED"), *it = getenv("PROP_ITERS");

	prop_seed = s ? strtoull(s, NULL, 0) : (uint64_t)time(NULL) ^ (uint64_t)clock();
	if (!prop_seed)
		prop_seed = 1;
	prop_state = prop_seed;
	if (it)
		prop_iters = strtoul(it, NULL, 0);
	printf("%s seed=%llu iters=%lu\n", name, (unsigned long long)prop_seed, prop_iters);
}

#define PROP_ASSERT(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "%s:%d: property failed: %s (seed=%llu iter=%lu)\n", \
			__FILE__, __LINE__, #cond, (unsigned long long)prop_seed, prop_iter); \
		exit(1); \
	} \
} while (0)

#define PROP_FOR_EACH_ITER for (prop_iter = 0; prop_iter < prop_iters; prop_iter++)

#endif
