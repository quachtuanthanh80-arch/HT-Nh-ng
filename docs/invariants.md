# Invariant registry

Every invariant the system relies on. `verified by`: proof (CBMC), property (seeded random test),
runtime (lockdep/KASAN/kmemleak/atomic-sleep in the QEMU debug kernel), example (unit test).
A `fix` commit must add or update a row here (enforced by `scripts/ci/check-fix-has-test.sh`).

| ID | Invariant | Code | Verified by | Status |
|----|-----------|------|-------------|--------|
