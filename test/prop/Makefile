# Property tests. Fixed-seed regressions (regressions.txt: "<test> <seed> [iters]") run first.
CC ?= gcc
DRV := ../../driver/emsy_lcd
USR := ../../user
CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -I$(DRV) -I$(USR)
B := build

SRC_prop_lcd_text := $(DRV)/emsy_lcd_text.c
SRC_prop_debounce := $(DRV)/emsy_debounce.c
SRC_prop_ring     := $(DRV)/emsy_ring.c
SRC_prop_bars     := $(USR)/bars.c
SRC_prop_duel     := $(USR)/duel.c
SRC_prop_latency  := $(USR)/latency.c
SRC_prop_sysstat  := $(USR)/sysstat.c
SRC_prop_menu     := $(USR)/menu.c
SRC_prop_screen   := $(USR)/screen.c
SRC_prop_clockfmt := $(USR)/clockfmt.c

PROPS := $(patsubst %.c,%,$(wildcard prop_*.c))
BINS := $(addprefix $(B)/,$(PROPS))

.PHONY: prop clean
prop: $(BINS)
	@set -e; if [ -s regressions.txt ]; then \
		while read -r t s it || [ -n "$$t" ]; do \
			case "$$t" in ''|'#'*) continue ;; esac; \
			PROP_SEED=$$s PROP_ITERS=$${it:-1000} ./$(B)/$$t >/dev/null; \
		done < regressions.txt; fi
	@set -e; for t in $(BINS); do ./$$t; done

.SECONDEXPANSION:
$(B)/%: %.c prop.h $$(SRC_$$*)
	@mkdir -p $(B)
	@$(CC) $(CFLAGS) -o $@ $< $(SRC_$*)

clean:
	rm -rf $(B)
