// SPDX-License-Identifier: GPL-2.0
/*
 * I18: for every struct tm (including negative fields, INT_MIN and INT_MAX),
 * clock_normalize produces zero signed/unsigned overflow and valid display digits.
 */
#include "clockfmt.h"

int nondet_int(void);

void i18_clock_normalize(void)
{
	struct tm t = {
		.tm_sec = nondet_int(),
		.tm_min = nondet_int(),
		.tm_hour = nondet_int(),
		.tm_mday = nondet_int(),
		.tm_mon = nondet_int(),
		.tm_year = nondet_int(),
	};
	struct clock_parts p;

	clock_normalize(&t, &p);
	__CPROVER_assert(p.hour <= 99 && p.min <= 99 && p.sec <= 99, "I18 time digits");
	__CPROVER_assert(p.mday <= 99 && p.mon <= 99 && p.year <= 9999, "I18 date digits");
}
