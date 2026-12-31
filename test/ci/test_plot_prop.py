#!/usr/bin/env python3
"""Seeded stdlib property tests for scripts/plot_measurements.py.

Uses PY_PROP_ITERS (default 1000) rather than C's global PROP_ITERS=100000 so
`make fast` stays well under its 60 s budget on CI. Honors PROP_SEED for replay.
"""
import os
import random
import sys
import tempfile
import time

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import plot_measurements as pm  # noqa: E402


def main():
    seed_env = os.environ.get("PROP_SEED")
    seed = int(seed_env, 0) if seed_env else (int(time.time() * 1000) ^ os.getpid())
    iters = int(os.environ.get("PY_PROP_ITERS", "1000"), 0)
    rng = random.Random(seed)
    print(f"test_plot_prop seed={seed} iters={iters}")

    for i in range(iters):
        # 1. percentile invariants
        n = rng.randint(1, 30)
        vals = [rng.randint(0, 10**6) for _ in range(n)]
        p50 = pm.percentile(vals, 50)
        p99 = pm.percentile(vals, 99)
        p100 = pm.percentile(vals, 100)
        assert p50 in vals and p99 in vals and p100 == max(vals), (seed, i)
        assert p50 <= p99 <= p100, (seed, i)

        # 2. latency_stats invariants (including all-zero samples)
        rows = []
        for seq in range(1, n + 1):
            irq = rng.randint(0, 10**9)
            wake = 0 if rng.random() < 0.2 else rng.randint(0, 10**7)
            draw = 0 if rng.random() < 0.2 else rng.randint(0, 10**7)
            rows.append({"seq": seq, "button": rng.randint(0, 3),
                         "irq_ns": irq, "read_ns": irq + wake, "done_ns": irq + wake + draw})
        st = pm.latency_stats(rows)
        assert st["n"] == n
        assert abs((st["mean_wake"] + st["mean_draw"]) - st["mean"]) < 1e-6, (seed, i)
        assert st["p50"] <= st["p99"] <= st["max"], (seed, i)

        # 3. hist_bins and axis_max strictly increasing / positive even for 0
        top = 0.0 if rng.random() < 0.2 else rng.uniform(0.0, 1000.0)
        bins = pm.hist_bins(top)
        assert len(bins) == 41 and bins[0] == 0.0
        assert all(a < b for a, b in zip(bins, bins[1:])), (seed, i, top)
        assert pm.axis_max(top, 1.5) > 0.0, (seed, i, top)

        # 4. bursts edge conservation and order invariance (unsorted input!)
        gpios = [17, 27, 22, 23]
        edges = [{"gpio": rng.choice(gpios), "level": rng.randint(0, 1),
                  "ts_ns": rng.randint(0, 500 * pm.MS)}
                 for _ in range(rng.randint(1, 25))]
        shuffled = list(edges)
        rng.shuffle(shuffled)
        b1, m1 = pm.bursts(edges)
        b2, m2 = pm.bursts(shuffled)
        has_dup_ts = len({(e["gpio"], e["ts_ns"]) for e in edges}) < len(edges)
        assert sum(x["edges"] for x in b1) == len(edges), (seed, i)
        assert all(x["ms"] >= 0.0 for x in b1), (seed, i)
        assert len(b1) == len(b2), (seed, i)
        if not has_dup_ts:
            assert m1 == m2, (seed, i)
        for x, y in zip(b1, b2):
            assert (x["gpio"], x["edges"], x["ms"]) == (y["gpio"], y["edges"], y["ms"]), (seed, i)

        # 5. parse_csv_lines in-memory round-trip and out-of-order rejection
        lines = ["# kernel=test", ",".join(pm.COLUMNS["idle"])]
        for r in rows:
            lines.append(f"{r['seq']},{r['button']},{r['irq_ns']},{r['read_ns']},{r['done_ns']}")
        meta, parsed = pm.parse_csv_lines(lines, pm.COLUMNS["idle"])
        assert meta["kernel"] == "test" and parsed == rows, (seed, i)

        bad_lines = [",".join(pm.COLUMNS["idle"]), f"1,0,{10},{5},{20}"]
        try:
            pm.parse_csv_lines(bad_lines, pm.COLUMNS["idle"])
        except pm.BadFile:
            pass
        else:
            raise AssertionError(f"out-of-order CSV accepted (seed={seed} iter={i})")

    # 6. Capped real-file read_csv checks (20 temp files, zero CI disk bloat)
    with tempfile.TemporaryDirectory() as tmp:
        for i in range(20):
            path = os.path.join(tmp, f"idle-{i}.csv")
            irq = rng.randint(0, 10**9)
            read_ns = irq + rng.randint(0, 10**6)
            done_ns = read_ns + rng.randint(0, 10**6)
            with open(path, "w", encoding="utf-8") as f:
                f.write(f"# pressed=1\n{','.join(pm.COLUMNS['idle'])}\n1,0,{irq},{read_ns},{done_ns}\n")
            meta, parsed = pm.read_csv(path, pm.COLUMNS["idle"])
            assert meta["pressed"] == "1" and len(parsed) == 1
            assert parsed[0]["irq_ns"] == irq and parsed[0]["done_ns"] == done_ns
    print("PASS test_plot_prop")
    return 0


if __name__ == "__main__":
    sys.exit(main())
