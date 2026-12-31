# Host unit tests (gcc). `check` runs them; `cover` enforces 100 % line coverage.
CC ?= gcc
DRV := ../../driver/emsy_lcd
USR := ../../user
CFLAGS := -std=gnu11 -Wall -Wextra -Werror -O0 -g --coverage -I$(DRV) -I$(USR)
B := build

# test name -> sources under test
SRC_test_lcd_text := $(DRV)/emsy_lcd_text.c
SRC_test_debounce := $(DRV)/emsy_debounce.c
SRC_test_ring     := $(DRV)/emsy_ring.c
SRC_test_sysstat  := $(USR)/sysstat.c
SRC_test_bars     := $(USR)/bars.c
SRC_test_menu     := $(USR)/menu.c
SRC_test_duel     := $(USR)/duel.c
SRC_test_latency  := $(USR)/latency.c
SRC_test_clockfmt := $(USR)/clockfmt.c
SRC_test_screen   := $(USR)/screen.c

TESTS := $(patsubst %.c,%,$(wildcard test_*.c))
BINS := $(addprefix $(B)/,$(TESTS))

.PHONY: check cover clean
check: $(BINS)
	@rm -f $(B)/*.gcda
	@set -e; for t in $(BINS); do ./$$t; done

.SECONDEXPANSION:
$(B)/%: %.c check.h $$(SRC_$$*)
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ $(abspath $<) $(abspath $(SRC_$*))

# 100 % line and branch coverage of every source under test.
cover: check
	@gcovr --root ../.. --object-directory $(B) --filter '../../(driver|user)/' \
		--txt-metric branch --fail-under-line 100 --fail-under-branch 100 \
		--print-summary --txt $(B)/coverage.txt >/dev/null \
		|| { cat $(B)/coverage.txt; exit 1; }
	@tail -n 4 $(B)/coverage.txt

clean:
	rm -rf $(B)
