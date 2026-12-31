# Speed budgets and measurements

Budgets (plan, Global Constraints): `make fast` <= 60 s; driver-only change to all VM tests passed <= 60 s;
cold VM kernel build <= 15 min; warm (ccache) <= 3 min. Baseline: full arm64 defconfig build per change (~60 min).

| Date | Measurement | Seconds | Budget | OK |
|------|-------------|---------|--------|----|
| 2026-12-14 | `make fast` (lint, 12 unit, 3x20000 property, 5 CBMC proofs, coverage) | 6.0 | 60 | yes |
| 2026-12-14 | driver-only change -> module rebuild + VM boot + all VM tests | 43 | 60 | yes |
| 2026-12-14 | make fast (lint, unit, property, proofs, coverage) | 5 | 60 | yes |
| 2026-12-14 | driver-only change -> module rebuild + VM boot + all VM tests | 40 | 60 | yes |
| 2026-12-14 | VM kernel cold build (tinyconfig + debug options, empty ccache) | 284 | 900 | yes |

Full arm64 `defconfig` baseline: not measured on this machine; the loop it would replace is a full kernel build (tens of minutes) versus the 40 s driver-only loop above.
| 2026-12-14 | VM kernel full rebuild, warm ccache (config change) | 54 | 180 | yes |
| 2026-12-14 | make fast (lint, unit, property, proofs, coverage) | 9 | 60 | yes |
| 2026-12-14 | make fast (lint, unit, property, proofs, coverage) | 9 | 60 | yes |
| 2026-12-14 | driver-only change -> module rebuild + VM boot + all VM tests | 53 | 60 | yes |
| 2026-12-14 | (before the gpiolib assert fix) driver-only VM loop with menu tests | 115 | 60 | over budget |
| 2026-12-29 | CI `pi` job: both Pi kernels from an empty ccache, checks, payload upload | 4489 | 7200 (job timeout) | yes |
| 2026-12-31 | host `make fast` components without `checkpatch.pl` (shellcheck 0.7 s, cppcheck 1.1 s, check 2.7 s, prop 20k 0.3 s, 18 CBMC proofs 35.0 s, line+branch cover 0.2 s) | 40.0 | 60 | yes |
| 2026-12-31 | host `make fast` components projected with CI `PROP_ITERS=100000` (prop 100k measured 1.1 s) | 40.8 | 60 | yes |
| 2026-12-31 | `make mutate` (18/18 mutants killed in `mktemp -d`, outside `make fast`; mostly `buttons_conc_unlock_before_emit` SAT solve) | ~254 | n/a | separate target |
