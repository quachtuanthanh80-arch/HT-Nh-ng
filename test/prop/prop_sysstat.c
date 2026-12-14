// SPDX-License-Identifier: GPL-2.0
/* P6: any pair of samples, including counters going backwards (reboot), gives 0..100. */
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
		int p = cpu_percent(&a, &b);

		PROP_ASSERT(p >= 0 && p <= 100);
		if (b.total <= a.total || b.busy < a.busy)
			PROP_ASSERT(p == 0);
	}
	return 0;
}
