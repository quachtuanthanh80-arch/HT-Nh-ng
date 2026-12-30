// SPDX-License-Identifier: GPL-2.0
#include <string.h>
#include "check.h"
#include "emsy_lcd.h"
#include "menu.h"

static void test_menu_nav(void)
{
	struct menu m;

	menu_init(&m);
	CHECK_EQ(m.sel, 0);
	CHECK_EQ(m.scr, SCR_MENU);
	menu_button(&m, EMSY_BTN_UP);
	CHECK_EQ(m.sel, 3);
	CHECK_EQ(menu_button(&m, EMSY_BTN_OK), SCR_LAT);
	CHECK_EQ(menu_button(&m, EMSY_BTN_DOWN), SCR_LAT);
	CHECK_EQ(menu_button(&m, EMSY_BTN_BACK), SCR_MENU);
	menu_button(&m, EMSY_BTN_DOWN);
	CHECK_EQ(m.sel, 0);
	menu_button(&m, EMSY_BTN_DOWN);
	menu_button(&m, EMSY_BTN_DOWN);
	CHECK_EQ(m.sel, 2);
	CHECK_EQ(menu_button(&m, EMSY_BTN_OK), SCR_DUEL);
	CHECK_EQ(menu_button(&m, EMSY_BTN_UP), SCR_DUEL);
	CHECK_EQ(menu_button(&m, EMSY_BTN_BACK), SCR_MENU);
	CHECK_EQ(m.sel, 2);
	menu_button(&m, EMSY_BTN_DOWN);
	menu_button(&m, EMSY_BTN_DOWN);
	CHECK_EQ(menu_button(&m, EMSY_BTN_OK), SCR_CLOCK);
	menu_button(&m, EMSY_BTN_BACK);
	menu_button(&m, EMSY_BTN_DOWN);
	CHECK_EQ(menu_button(&m, EMSY_BTN_OK), SCR_RES);
	menu_button(&m, EMSY_BTN_BACK);
	CHECK_EQ(menu_button(&m, EMSY_BTN_BACK), SCR_MENU);
}

static void test_menu_render(void)
{
	struct menu m;
	char l[2][17];

	menu_init(&m);
	menu_render(&m, l);
	CHECK(strcmp(l[0], ">1.Dong ho") == 0);
	CHECK(strcmp(l[1], " 2.Tai nguyen") == 0);
	m.sel = 1;
	menu_render(&m, l);
	CHECK(strcmp(l[0], ">2.Tai nguyen") == 0);
	CHECK(strcmp(l[1], " 3.Dau phan xa") == 0);
	m.sel = 2;
	menu_render(&m, l);
	CHECK(strcmp(l[0], ">3.Dau phan xa") == 0);
	CHECK(strcmp(l[1], " 4.Do tre") == 0);
	m.sel = 3;
	menu_render(&m, l);
	CHECK(strcmp(l[0], " 3.Dau phan xa") == 0);
	CHECK(strcmp(l[1], ">4.Do tre") == 0);
}

int main(void)
{
	RUN(test_menu_nav);
	RUN(test_menu_render);
	return check_failures;
}
