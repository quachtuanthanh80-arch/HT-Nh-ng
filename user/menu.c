// SPDX-License-Identifier: GPL-2.0
#include <stdio.h>

#include "emsy_lcd.h"
#include "menu.h"

static const char *const items[MENU_ITEMS] = { "1.Dong ho", "2.Tai nguyen", "3.Dau phan xa", "4.Do tre" };
static const enum screen targets[MENU_ITEMS] = { SCR_CLOCK, SCR_RES, SCR_DUEL, SCR_LAT };

void menu_init(struct menu *m)
{
	m->scr = SCR_MENU;
	m->sel = 0;
}

enum screen menu_button(struct menu *m, int button)
{
	if (m->scr != SCR_MENU) {
		if (button == EMSY_BTN_BACK)
			m->scr = SCR_MENU;
		return m->scr;
	}
	switch (button) {
	case EMSY_BTN_UP:
		m->sel = (m->sel + MENU_ITEMS - 1) % MENU_ITEMS;
		break;
	case EMSY_BTN_DOWN:
		m->sel = (m->sel + 1) % MENU_ITEMS;
		break;
	case EMSY_BTN_OK:
		m->scr = targets[m->sel];
		break;
	}
	return m->scr;
}

void menu_render(const struct menu *m, char lines[2][17])
{
	int first = m->sel < MENU_ITEMS - 1 ? m->sel : MENU_ITEMS - 2;
	int r;

	for (r = 0; r < 2; r++)
		snprintf(lines[r], 17, "%c%s", first + r == m->sel ? '>' : ' ', items[first + r]);
}
