/* SPDX-License-Identifier: GPL-2.0 */
/* Main menu state machine: UP/DOWN choose, OK enters, BACK returns. */
#ifndef MENU_H
#define MENU_H

enum screen { SCR_MENU, SCR_CLOCK, SCR_RES, SCR_DUEL, SCR_LAT };

#define MENU_ITEMS 4

struct menu {
	enum screen scr;
	int sel;	/* 0..MENU_ITEMS-1 */
};

void menu_init(struct menu *m);
/* button is EMSY_BTN_*; returns the screen now shown */
enum screen menu_button(struct menu *m, int button);
/* the menu list, two items at a time, '>' marks the selection */
void menu_render(const struct menu *m, char lines[2][17]);

#endif
