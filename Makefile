# Top-level gates. Run inside WSL/Linux. Targets whose sources do not exist yet are no-ops.
SHELL := /bin/bash
.PHONY: lint check prop prove cover mutate vm-test pi bench ci fast

lint:
	@bash scripts/lint.sh
check:
	@for t in test/ci/test_*.sh; do bash $$t || exit 1; done
	@bash scripts/sd/test-install-sdcard.sh
	@python3 -B test/ci/test_plot_prop.py
	@if [ -f test/unit/Makefile ]; then $(MAKE) -s -C test/unit check; fi
prop:
	@if [ -f test/prop/Makefile ]; then $(MAKE) -s -C test/prop prop; fi
prove:
	@if [ -f test/proofs/run-proofs.sh ]; then bash test/proofs/run-proofs.sh; fi
cover:
	@if [ -f test/unit/Makefile ]; then $(MAKE) -s -C test/unit cover; fi
mutate:
	@bash scripts/ci/mutation-check.sh
vm-test:
	@if [ -f user/Makefile ]; then $(MAKE) -s -C user; fi
	@if [ -f scripts/vm/run-tests.sh ]; then bash scripts/build-kernel.sh vm --module-only >/dev/null && bash scripts/vm/run-tests.sh; fi
pi:
	@if [ -f scripts/verify-pi-build.sh ]; then bash scripts/build-kernel.sh pi-m && bash scripts/build-kernel.sh pi-y; fi
bench:
	@if [ -f scripts/bench.sh ]; then bash scripts/bench.sh; fi
fast: lint check prop prove cover
ci: fast vm-test
