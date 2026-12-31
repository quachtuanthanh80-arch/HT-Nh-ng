// SPDX-License-Identifier: GPL-2.0
#include <limits.h>
#include <string.h>
#include "check.h"
#include "bars.h"

static void test_bar_render(void)
{
	char b[8];

	bar_render(b, 8, 0);
	CHECK(memcmp(b, "        ", 8) == 0);
	bar_render(b, 8, 100);
	CHECK(memcmp(b, "\x05\x05\x05\x05\x05\x05\x05\x05", 8) == 0);
	bar_render(b, 8, 50);
	CHECK(memcmp(b, "\x05\x05\x05\x05    ", 8) == 0);
	bar_render(b, 8, 53);
	CHECK(memcmp(b, "\x05\x05\x05\x05\x01   ", 8) == 0);
	bar_render(b, 8, 250);
	CHECK(memcmp(b, "\x05\x05\x05\x05\x05\x05\x05\x05", 8) == 0);
	bar_render(b, 8, -4);
	CHECK(memcmp(b, "        ", 8) == 0);
	memset(b, 'z', sizeof(b));
	bar_render(b, 0, 50);
	CHECK_EQ(b[0], 'z');
}

static void test_bar_glyph(void)
{
	unsigned char rows[8];
	int i;

	bar_glyph(0, rows);
	for (i = 0; i < 8; i++)
		CHECK_EQ(rows[i], 0x00);
	bar_glyph(3, rows);
	for (i = 0; i < 8; i++)
		CHECK_EQ(rows[i], 0x1C);
	bar_glyph(5, rows);
	for (i = 0; i < 8; i++)
		CHECK_EQ(rows[i], 0x1F);
	bar_glyph(6, rows);
	for (i = 0; i < 8; i++)
		CHECK_EQ(rows[i], 0x1F);
	bar_glyph(UINT_MAX, rows);
	for (i = 0; i < 8; i++)
		CHECK_EQ(rows[i], 0x1F);
}

static void test_res_render(void)
{
	char l[2][17];

	res_render(45, 100, l);
	CHECK(strncmp(l[0], "CPU", 3) == 0);
	CHECK(strcmp(l[0] + 11, "  45%") == 0);
	CHECK_EQ(strlen(l[0]), 16);
	CHECK(strncmp(l[1], "RAM", 3) == 0);
	CHECK(strcmp(l[1] + 12, "100%") == 0);
	CHECK_EQ(strlen(l[1]), 16);
}

static void test_res_render_clamps(void)
{
	char l[2][17];

	res_render(-5, 250, l);
	CHECK(strcmp(l[0] + 11, "   0%") == 0);
	CHECK(strcmp(l[1] + 12, "100%") == 0);
}

int main(void)
{
	RUN(test_bar_render);
	RUN(test_bar_glyph);
	RUN(test_res_render);
	RUN(test_res_render_clamps);
	return check_failures;
}
