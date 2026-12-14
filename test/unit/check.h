/* SPDX-License-Identifier: GPL-2.0 */
/* Minimal assertion helpers for host unit tests. Exit code = number of failures. */
#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>

static int check_failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
		check_failures++; \
	} \
} while (0)

#define CHECK_EQ(a, b) do { \
	long long va_ = (long long)(a), vb_ = (long long)(b); \
	if (va_ != vb_) { \
		fprintf(stderr, "%s:%d: CHECK_EQ(%s, %s) failed: %lld != %lld\n", \
			__FILE__, __LINE__, #a, #b, va_, vb_); \
		check_failures++; \
	} \
} while (0)

#define RUN(test) do { int before_ = check_failures; test(); \
	printf("%s %s\n", check_failures == before_ ? "PASS" : "FAIL", #test); } while (0)

#endif
