"""Tests for scripts/plot_measurements.py (standard library only; no charts are drawn)."""
import contextlib
import io
import os
import sys
import tempfile
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import plot_measurements as pm  # noqa: E402

SAMPLES = os.path.join(ROOT, "test", "fixtures", "measurements")
MS = 1_000_000
HEAD = "seq,button,irq_ns,read_ns,done_ns"


class Files(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = tmp.name

    def write(self, name, text, newline="\n"):
        path = os.path.join(self.dir, name)
        with open(path, "w", encoding="utf-8", newline=newline) as f:
            f.write(text)
        return path

    def run_main(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = pm.main([self.dir, "--no-charts", *args])
        return code, out.getvalue()

    def summary(self):
        with open(os.path.join(self.dir, "summary.md"), encoding="utf-8") as f:
            return f.read()

    def test_reads_metadata_and_rows(self):
        path = self.write("idle-1.csv", f"# kernel=k+\n# pressed=2\n{HEAD}\n1,0,10,20,30\n2,1,40,50,60\n")
        meta, rows = pm.read_csv(path)
        self.assertEqual(meta["kernel"], "k+")
        self.assertEqual(meta["pressed"], "2")
        self.assertEqual(rows[1], {"seq": 2, "button": 1, "irq_ns": 40, "read_ns": 50, "done_ns": 60})

    def test_windows_line_endings_and_bom(self):
        path = self.write("idle-1.csv", f"\ufeff# pressed=1\n{HEAD}\n1,0,10,20,30\n", newline="\r\n")
        meta, rows = pm.read_csv(path)
        self.assertEqual((meta["pressed"], len(rows)), ("1", 1))

    def test_bad_files_are_named_and_skipped(self):
        self.write("idle-good.csv", f"# pressed=1\n{HEAD}\n1,0,{MS},{2 * MS},{4 * MS}\n")
        self.write("idle-empty.csv", "")
        self.write("idle-header.csv", f"# pressed=0\n{HEAD}\n")
        self.write("idle-cut.csv", f"{HEAD}\n1,0,10,20,30\n2,0,40\n")
        self.write("idle-cutnumber.csv", f"{HEAD}\n1,0,1000,2000,30\n")
        self.write("load-wrong.csv", "gpio,level,ts_ns\n17,0,1\n")
        code, out = self.run_main()
        self.assertEqual(code, 0)
        for name in ("idle-empty.csv", "idle-header.csv", "idle-cut.csv", "idle-cutnumber.csv", "load-wrong.csv"):
            self.assertIn(name, out)
            self.assertNotIn(name, self.summary())
        self.assertIn("idle-good.csv", self.summary())

    def test_nothing_usable_fails(self):
        self.write("idle-empty.csv", "")
        code, out = self.run_main()
        self.assertEqual(code, 1)
        self.assertFalse(os.path.exists(os.path.join(self.dir, "summary.md")))
        self.assertNotIn("Traceback", out)

    def test_missing_directory_fails(self):
        out = io.StringIO()
        with contextlib.redirect_stderr(out):
            self.assertEqual(pm.main([os.path.join(self.dir, "none"), "--no-charts"]), 1)

    def test_lost_and_extra_presses(self):
        rows = "".join(f"{i},0,{i * MS},{i * MS + 1},{i * MS + 2}\n" for i in range(1, 99))
        self.write("load-1.csv", f"# pressed=100\n{HEAD}\n{rows}")
        self.write("idle-1.csv", f"# pressed=97\n{HEAD}\n{rows}")
        self.write("idle-2.csv", f"# pressed=unknown\n{HEAD}\n{rows}")
        self.run_main()
        text = self.summary()
        self.assertIn("mất 2", text)
        self.assertIn("thừa 1", text)
        self.assertIn("không rõ", text)

    def test_simulated_data_is_labelled(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(pm.main([SAMPLES, "--out", self.dir, "--no-charts"]), 0)
        self.assertIn("SỐ GIẢ LẬP", self.summary())

    def test_real_data_is_not_labelled(self):
        self.write("idle-1.csv", f"# pressed=1\n{HEAD}\n1,0,10,20,30\n")
        self.run_main()
        self.assertNotIn("GIẢ LẬP", self.summary())


class Numbers(unittest.TestCase):
    def test_percentile_nearest_rank(self):
        values = list(range(100, 0, -1))
        self.assertEqual(pm.percentile(values, 50), 50)
        self.assertEqual(pm.percentile(values, 99), 99)
        self.assertEqual(pm.percentile(values, 100), 100)
        self.assertEqual(pm.percentile([7], 50), 7)

    def test_latency_split_sums_to_total(self):
        rows = [{"irq_ns": 0, "read_ns": 1 * MS, "done_ns": 4 * MS},
                {"irq_ns": 10 * MS, "read_ns": 13 * MS, "done_ns": 18 * MS}]
        s = pm.latency_stats(rows)
        self.assertEqual(s["total_ms"], [4.0, 8.0])
        self.assertEqual((s["mean_wake"], s["mean_draw"], s["mean"]), (2.0, 4.0, 6.0))
        self.assertEqual((s["n"], s["p50"], s["p99"], s["max"]), (2, 4.0, 8.0, 8.0))

    @staticmethod
    def edges(*items):
        return [{"gpio": g, "level": lv, "ts_ns": int(ms * MS)} for g, lv, ms in items]

    def test_bursts_group_and_measure(self):
        b, merged = pm.bursts(self.edges((17, 0, 0), (17, 1, 1), (17, 0, 2.5), (17, 1, 300), (27, 0, 301)))
        self.assertEqual([(x["gpio"], x["kind"], x["edges"], x["ms"]) for x in b],
                         [(17, "press", 3, 2.5), (17, "release", 1, 0.0), (27, "press", 1, 0.0)])
        self.assertEqual(merged, 0)

    def test_bursts_count_merged_edges(self):
        # 1 -> 0 -> (1 not seen) -> 0
        b, merged = pm.bursts(self.edges((17, 0, 0), (17, 0, 1)))
        self.assertEqual((b[0]["edges"], merged), (2, 1))

    def test_glitch_is_not_a_press(self):
        b, _ = pm.bursts(self.edges((17, 0, 0), (17, 1, 0.1)))
        self.assertEqual(b[0]["kind"], "glitch")

    def test_percentile_empty_raises_value_error(self):
        with self.assertRaises(ValueError):
            pm.percentile([], 50)

    def test_hist_bins_and_axis_max_zero_floor(self):
        bins = pm.hist_bins(0.0)
        self.assertEqual(len(bins), 41)
        self.assertEqual(bins[0], 0.0)
        self.assertTrue(all(a < b for a, b in zip(bins, bins[1:])))
        self.assertGreater(bins[-1], 0.0)
        self.assertGreater(pm.axis_max(0.0, 1.5), 0.0)
        self.assertAlmostEqual(pm.axis_max(10.0, 1.5), 15.0)

    def test_parse_csv_lines_in_memory(self):
        lines = ["# kernel=k", HEAD, "1,0,10,20,30"]
        meta, rows = pm.parse_csv_lines(lines, pm.COLUMNS["idle"])
        self.assertEqual(meta["kernel"], "k")
        self.assertEqual(len(rows), 1)
        with self.assertRaises(pm.BadFile):
            pm.parse_csv_lines([HEAD, "1,0,30,20,10"], pm.COLUMNS["idle"])

    def test_draw_charts_zero_latency_and_boot(self):
        try:
            import matplotlib  # noqa: F401
        except ImportError:
            self.skipTest("matplotlib not installed")
        data = {
            "idle": [("idle-0.csv", {}, [{"seq": 1, "button": 0, "irq_ns": 5, "read_ns": 5, "done_ns": 5}])],
            "boot": [("boot.csv", {}, [{"kernel": "6.12-emsy-builtin", "boot_id": "b1", "probed_s": 0.0}])],
        }
        with tempfile.TemporaryDirectory() as out_dir:
            names = pm.draw_charts(data, out_dir)
            self.assertIn("latency.png", names)
            self.assertIn("boot.png", names)


if __name__ == "__main__":
    unittest.main()
