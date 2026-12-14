// SPDX-License-Identifier: GPL-2.0
/* P7: under any button sequence sel stays in range, and BACK from any screen returns to the menu. */
#include "prop.h"
#include "emsy_lcd.h"
#include "menu.h"

int main(void)
{
	prop_init("prop_menu");
	PROP_FOR_EACH_ITER {
		struct menu m;
		int steps = (int)prop_below(50), i;

		menu_init(&m);
		for (i = 0; i < steps; i++) {
			int b = (int)prop_below(EMSY_BTN_COUNT);
			enum screen s = menu_button(&m, b);

			PROP_ASSERT(s == m.scr);
			PROP_ASSERT(m.sel >= 0 && m.sel < MENU_ITEMS);
			if (b == EMSY_BTN_BACK)
				PROP_ASSERT(m.scr == SCR_MENU);
		}
	}
	return 0;
}
