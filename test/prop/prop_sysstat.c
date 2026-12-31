// SPDX-License-Identifier: GPL-2.0
/* P6: any pair of samples, including reboot, gives 0..100; CPU sums never overflow; meminfo ignores suffix keys. */
#include <stdio.h>
#include "prop.h"
#include "sysstat.h"

static unsigned long long any_counter(void)
{
	switch (prop_below(3)) {
	case 0:
		return prop_below(1000);
	case 1:
		return prop_rand() >> prop_below(64);
	default:
		return prop_rand();
	}
}

int main(void)
{
	prop_init("prop_sysstat");
	PROP_FOR_EACH_ITER {
		struct cpu_sample a = { any_counter(), any_counter() }, b = { any_counter(), any_counter() };
		struct cpu_sample out;
		unsigned long long v[8], sum = 0;
		char buf[192];
		int p = cpu_percent(&a, &b), overflow = 0, i, mp = -1;
		unsigned long long total, avail;

		PROP_ASSERT(p >= 0 && p <= 100);
		if (b.total <= a.total || b.busy < a.busy)
			PROP_ASSERT(p == 0);

		for (i = 0; i < 8; i++) {
			v[i] = any_counter();
			if (v[i] > ~0ULL - sum)
				overflow = 1;
			else
				sum += v[i];
		}
		if (overflow) {
			PROP_ASSERT(sysstat_sum_cpu(v, &out) == -1);
		} else {
			PROP_ASSERT(sysstat_sum_cpu(v, &out) == 0);
			PROP_ASSERT(out.total == sum && out.busy <= out.total);
		}

		total = prop_below(10) == 0 ? 0 : any_counter();
		avail = any_counter();
		snprintf(buf, sizeof(buf),
			 "XMemTotal: 1 kB\nMemTotal: %llu kB\nXMemAvailable: 999 kB\nMemAvailable: %llu kB",
			 total, avail);
		if (total == 0) {
			PROP_ASSERT(parse_meminfo(buf, &mp) == -1);
		} else {
			PROP_ASSERT(parse_meminfo(buf, &mp) == 0);
			PROP_ASSERT(mp >= 0 && mp <= 100);
			if (avail >= total)
				PROP_ASSERT(mp == 0);
		}
	}
	return 0;
}
