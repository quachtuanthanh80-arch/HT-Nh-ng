# Speed budgets and measurements

Budgets (plan, Global Constraints): `make fast` <= 60 s; driver-only change to all VM tests passed <= 60 s;
cold VM kernel build <= 15 min; warm (ccache) <= 3 min. Baseline: full arm64 defconfig build per change (~60 min).

| Date | Measurement | Seconds | Budget | OK |
|------|-------------|---------|--------|----|
