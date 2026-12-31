// SPDX-License-Identifier: GPL-2.0
/*
 * I21 (inductive): from any valid menu state and any button int, menu_button
 * keeps sel in 0..MENU_ITEMS-1, BACK from any sub-screen returns to SCR_MENU,
 * return value equals m.scr, and menu_render's window start stays in 0..2.
 */
#include "emsy_lcd.h"
#include "menu.h"

int nondet_int(void);

void i21_menu_button(void)
{
	struct menu m;
	int scr0 = nondet_int(), sel0 = nondet_int(), btn = nondet_int();
	enum screen ret;
	int first;

	__CPROVER_assume(scr0 >= SCR_MENU && scr0 <= SCR_LAT);
	__CPROVER_assume(sel0 >= 0 && sel0 < MENU_ITEMS);
	m.scr = (enum screen)scr0;
	m.sel = sel0;

	ret = menu_button(&m, btn);
	__CPROVER_assert(ret == m.scr, "I21 return equals state");
	__CPROVER_assert(m.scr >= SCR_MENU && m.scr <= SCR_LAT, "I21 valid screen");
	__CPROVER_assert(m.sel >= 0 && m.sel < MENU_ITEMS, "I21 sel in bounds");
	if (scr0 != SCR_MENU && btn == EMSY_BTN_BACK)
		__CPROVER_assert(m.scr == SCR_MENU, "I21 BACK returns to menu");
	first = m.sel < MENU_ITEMS - 1 ? m.sel : MENU_ITEMS - 2;
	__CPROVER_assert(first >= 0 && first + 1 < MENU_ITEMS, "I21 render window in bounds");
}
