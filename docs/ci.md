# CI (GitHub Actions)

Workflow: `.github/workflows/ci.yml`. Repository: `quachtuanthanh80-arch/HT-Nh-ng`.

| Job | When | What |
|-----|------|------|
| `fast` | every push / PR / nightly | `make fast` (shellcheck, checkpatch, cppcheck, unit tests, property tests at 100 000 iterations, CBMC proofs, 100 % coverage) and the bug -> test rule |
| `vm` | push / PR / manual, after `fast` | builds the debug VM kernel and runs every driver test in QEMU with lockdep, KASAN and kmemleak |
| `pi` | manual ("Run workflow") or a `v*` tag | builds both Pi kernels, checks them, uploads the SD payload as an artifact |

Free minutes: public repositories are unlimited; private ones get 2 000 minutes a month. The `pi` job is
the expensive one (two full kernel builds), which is why it only runs on demand.

## Replaying a failed property test

Every property test prints its seed (`prop_screen seed=1797265513 iters=100000`). To replay a failure locally:

```
PROP_SEED=1797265513 PROP_ITERS=100000 make prop
```

When a seed finds a real bug, add `<test> <seed>` to `test/prop/regressions.txt` in the `fix` commit; it then
runs first on every `make prop`.
