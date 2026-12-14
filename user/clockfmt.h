/* SPDX-License-Identifier: GPL-2.0 */
#ifndef CLOCKFMT_H
#define CLOCKFMT_H
#include <time.h>

/* "    HH:MM:SS" / "   DD/MM/YYYY" */
void clock_render(const struct tm *t, char lines[2][17]);

#endif
