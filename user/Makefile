# Userspace tools, cross-compiled static for the Pi and the QEMU VM.
CROSS ?= aarch64-linux-gnu-
CC := $(CROSS)gcc
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror -I../driver/emsy_lcd
LDFLAGS := -static
B := build/aarch64

# program -> its extra modules
lcd_test_SRC := lcdio.c
lcd_menu_SRC := lcdio.c sysstat.c bars.c menu.c duel.c latency.c clockfmt.c screen.c
lcd_lat_SRC := lcdio.c
gpio_edges_SRC :=
btn_dump_SRC :=
sim_bounce_SRC :=

PROGS := $(basename $(filter lcd_test.c lcd_menu.c btn_dump.c lcd_lat.c gpio_edges.c sim_bounce.c,$(wildcard *.c)))

.PHONY: all clean check
all: $(addprefix $(B)/,$(PROGS))

.SECONDEXPANSION:
$(B)/%: %.c $$($$*_SRC) $(wildcard *.h) ../driver/emsy_lcd/emsy_lcd.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $($*_SRC)

check:
	$(MAKE) -C ../test/unit check

clean:
	rm -rf build
