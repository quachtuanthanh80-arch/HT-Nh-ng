#!/usr/bin/env python3
"""Turns the CSV files of measure.sh into summary.md and PNG charts for the report.

    python3 scripts/plot_measurements.py docs/measurements [--out DIR] [--no-charts]

Reads idle-*.csv, load-*.csv, bounce-*.csv and boot.csv in the given directory.
Charts need matplotlib (pip install matplotlib); summary.md does not.
"""
import argparse
import glob
import math
import os
import sys

MS = 1_000_000
DEBOUNCE_MS = 20
BUTTONS = {17: "UP", 27: "DOWN", 22: "OK", 23: "BACK"}
COLUMNS = {
    "idle": ["seq", "button", "irq_ns", "read_ns", "done_ns"],
    "load": ["seq", "button", "irq_ns", "read_ns", "done_ns"],
    "bounce": ["gpio", "level", "ts_ns"],
    "boot": ["kernel", "boot_id", "probed_s"],
}
CONVERT = {"kernel": str, "boot_id": str, "probed_s": float}
LABEL = {"idle": "CPU rảnh", "load": "CPU đầy tải", "press": "nhấn", "release": "nhả"}
# validated light palette, one fixed colour per entity
BLUE, ORANGE = "#257de0", "#f47230"
INK, INK2, GRID = "#191919", "#666666", "#e4e4e4"


class BadFile(Exception):
    """The file cannot be used as a measurement."""


def parse_csv_lines(lines, columns=None):
    """Returns (metadata from the "# key=value" lines, rows as dictionaries)."""
    meta, rows, header = {}, [], None
    for number, line in enumerate(lines, 1):
        line = line.strip()
        if line.startswith("#"):
            key, _, value = line[1:].partition("=")
            meta[key.strip()] = value.strip()
        elif line and header is None:
            header = line.split(",")
            if header != (columns or header):
                raise BadFile(f"cột không đúng: {line}")
        elif line:
            try:
                row = {k: CONVERT.get(k, int)(v) for k, v in zip(header, line.split(","), strict=True)}
            except ValueError:
                raise BadFile(f"dòng {number} hỏng hoặc bị cắt: {line}") from None
            if "irq_ns" in row and not row["irq_ns"] <= row["read_ns"] <= row["done_ns"]:
                raise BadFile(f"dòng {number} có thời gian sai thứ tự: {line}")
            rows.append(row)
    if not rows:
        raise BadFile("không có số liệu")
    return meta, rows


def read_csv(path, columns=None):
    """Returns (metadata from the "# key=value" lines, rows as dictionaries)."""
    with open(path, encoding="utf-8-sig") as f:
        return parse_csv_lines(f, columns)


def percentile(values, p):
    """Nearest-rank percentile: always one of the measured values."""
    if not values:
        raise ValueError("không có giá trị")
    ordered = sorted(values)
    return ordered[max(0, math.ceil(p / 100 * len(ordered)) - 1)]


def hist_bins(top, count=40):
    """Strictly increasing histogram bin edges with a positive floor when top == 0."""
    hi = (top if top > 0 else 1.0) * 1.02
    return [hi * i / count for i in range(count + 1)]


def axis_max(val, scale):
    """Positive upper axis bound even when all plotted samples are zero."""
    return (val if val > 0 else 1.0) * scale


def latency_stats(rows):
    total = [(r["done_ns"] - r["irq_ns"]) / MS for r in rows]
    wake = [(r["read_ns"] - r["irq_ns"]) / MS for r in rows]
    n = len(rows)
    return {
        "n": n, "total_ms": total, "mean": sum(total) / n, "mean_wake": sum(wake) / n,
        "mean_draw": (sum(total) - sum(wake)) / n,
        "p50": percentile(total, 50), "p99": percentile(total, 99), "max": max(total),
    }


def bursts(edges, gap_ns=50 * MS):
    """Groups the level changes of each button into presses and releases.

    Changes less than gap_ns apart belong together; ms is first to last change.
    Two equal levels in a row mean the kernel merged at least one change.
    """
    result, merged = [], 0
    for gpio in sorted({e["gpio"] for e in edges}):
        level = settled = 1  # released
        group = []
        mine = sorted((e for e in edges if e["gpio"] == gpio), key=lambda e: e["ts_ns"])
        for e, following in zip(mine, mine[1:] + [None]):
            merged += e["level"] == level
            level = e["level"]
            group.append(e["ts_ns"])
            if following and following["ts_ns"] - e["ts_ns"] <= gap_ns:
                continue
            kind = "glitch" if level == settled else "release" if level else "press"
            result.append({"gpio": gpio, "kind": kind, "edges": len(group), "ms": (group[-1] - group[0]) / MS})
            settled = level
            group = []
    return result, merged


def load(directory):
    """Reads every usable file: {mode: [(name, meta, rows)]}. Reports the others."""
    data = {}
    for mode, columns in COLUMNS.items():
        for path in sorted(glob.glob(os.path.join(directory, "boot.csv" if mode == "boot" else f"{mode}-*.csv"))):
            name = os.path.basename(path)
            try:
                meta, rows = read_csv(path, columns)
            except (BadFile, OSError, UnicodeDecodeError) as e:
                print(f"bỏ qua {name}: {e}", file=sys.stderr)
                continue
            data.setdefault(mode, []).append((name, meta, rows))
    return data


def is_simulated(data):
    return any(meta.get("simulated") or str(rows[0].get("boot_id", "")).startswith("simulated")
               for files in data.values() for _, meta, rows in files)


def all_rows(data, mode):
    return [row for _, _, rows in data.get(mode, []) for row in rows]


def lost_text(meta, rows):
    if not meta.get("pressed", "").isdigit():
        return "không rõ (không ghi số lần bấm)"
    lost = int(meta["pressed"]) - len(rows)
    return f"mất {lost}" if lost > 0 else f"thừa {-lost}" if lost else "không mất"


def kernel_kind(name):
    return "built-in" if "builtin" in name else "module" if "-mod" in name else name


def boot_times(data):
    times = {}
    for row in all_rows(data, "boot"):
        times.setdefault(kernel_kind(row["kernel"]), []).append(row["probed_s"])
    return times


def summary(data):
    out = ["# Kết quả đo", "", "File này do `scripts/plot_measurements.py` tạo ra, không sửa tay.", ""]
    if is_simulated(data):
        out += ["**SỐ GIẢ LẬP, KHÔNG DÙNG TRONG BÁO CÁO.**", ""]
    if "idle" in data or "load" in data:
        out += ["## Độ trễ nút → LCD (ms)", "",
                "| | Số mẫu | Trung bình | Trung vị | p99 | Lớn nhất | Nút → chương trình | Chương trình → LCD |",
                "|---|---|---|---|---|---|---|---|"]
        for mode in ("idle", "load"):
            if mode in data:
                s = latency_stats(all_rows(data, mode))
                out.append(f"| {LABEL[mode]} | {s['n']} | {s['mean']:.2f} | {s['p50']:.2f} | {s['p99']:.2f} | "
                           f"{s['max']:.2f} | {s['mean_wake']:.2f} | {s['mean_draw']:.2f} |")
        out += ["", "## Nhấn bị mất", "", "| File | Kernel | Người bấm đếm | Driver báo | Kết quả |", "|---|---|---|---|---|"]
        for mode in ("idle", "load"):
            for name, meta, rows in data.get(mode, []):
                out.append(f"| {name} | {meta.get('kernel', '?')} | {meta.get('pressed', '?')} | {len(rows)} | "
                           f"{lost_text(meta, rows)} |")
        out.append("")
    if "bounce" in data:
        found, merged = [], 0
        for _, _, rows in data["bounce"]:  # each file has its own time line
            b, m = bursts(rows)
            found += b
            merged += m
        out += ["## Độ dội của nút", "",
                f"| Nút | Lúc | Số lần | Có dội | Dội lâu nhất (ms) | Lâu hơn {DEBOUNCE_MS} ms |", "|---|---|---|---|---|---|"]
        for gpio, button in BUTTONS.items():
            for kind in ("press", "release"):
                b = [x for x in found if x["gpio"] == gpio and x["kind"] == kind]
                if b:
                    out.append(f"| {button} | {LABEL[kind]} | {len(b)} | {sum(x['edges'] > 1 for x in b)} | "
                               f"{max(x['ms'] for x in b):.2f} | {sum(x['ms'] > DEBOUNCE_MS for x in b)} |")
        out += ["", f"Xung nhiễu (đổi mức rồi về như cũ): {sum(x['kind'] == 'glitch' for x in found)}. "
                f"Lần đổi mức bị kernel gộp: ít nhất {merged}, nên số lần dội là mức tối thiểu.", ""]
    if "boot" in data:
        out += ["## Thời điểm driver sẵn sàng (giây, tính từ lúc kernel bắt đầu chạy)", "",
                "| Kernel | Số lần khởi động | Trung bình | Sớm nhất | Muộn nhất |", "|---|---|---|---|---|"]
        for kind, t in sorted(boot_times(data).items()):
            out.append(f"| {kind} | {len(t)} | {sum(t) / len(t):.2f} | {min(t):.2f} | {max(t):.2f} |")
        out.append("")
    return "\n".join(out)


def draw_charts(data, out_dir):
    """Writes one PNG per question that has data; returns the file names."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    plt.rcParams.update({
        "figure.dpi": 200, "font.size": 10, "text.color": INK, "axes.labelcolor": INK2,
        "xtick.color": INK2, "ytick.color": INK2, "axes.edgecolor": GRID, "axes.spines.top": False,
        "axes.spines.right": False, "axes.spines.left": False, "axes.axisbelow": True,
        "axes.titlelocation": "left", "axes.titlesize": 10, "ytick.left": False, "xtick.bottom": False,
    })
    simulated = is_simulated(data)
    colour = {"idle": BLUE, "load": ORANGE, "press": BLUE, "release": ORANGE}
    names = []

    def save(fig, name, title):
        fig.suptitle(title, x=0.02, ha="left", fontsize=12, fontweight="bold")
        if simulated:
            fig.text(0.98, 0.98, "SỐ GIẢ LẬP", ha="right", va="top", color=INK2, fontweight="bold")
        fig.savefig(os.path.join(out_dir, name), facecolor="white")
        plt.close(fig)
        names.append(name)

    modes = [m for m in ("idle", "load") if m in data]
    stats = {m: latency_stats(all_rows(data, m)) for m in modes}
    if modes:
        top = max(s["max"] for s in stats.values())
        bins = hist_bins(top)
        fig, axes = plt.subplots(len(modes), 1, figsize=(6.5, 1 + 1.7 * len(modes)), sharex=True, sharey=True,
                                 squeeze=False, layout="constrained")
        for ax, m in zip(axes[:, 0], modes):
            s = stats[m]
            ax.hist(s["total_ms"], bins=bins, color=colour[m], edgecolor="white", linewidth=1)
            ax.set_title(f"{LABEL[m]} (n = {s['n']}): trung vị {s['p50']:.1f} ms, p99 {s['p99']:.1f} ms, "
                         f"lớn nhất {s['max']:.1f} ms")
            ax.grid(axis="y", color=GRID, linewidth=0.8)
            ax.set_ylabel("Số lần nhấn")
        axes[-1, 0].set_xlabel("Từ lúc nhấn đến khi gửi xong 32 ký tự ra LCD (ms)")
        axes[-1, 0].set_xlim(0, axis_max(top, 1.02))
        save(fig, "latency.png", "Độ trễ từ nút nhấn đến LCD")

        fig, ax = plt.subplots(figsize=(6.5, 1.6 + 0.5 * len(modes)), layout="constrained")
        for y, m in enumerate(modes):
            s = stats[m]
            ax.barh(y, s["mean_wake"], height=0.45, color=BLUE, edgecolor="white", linewidth=1.5,
                    label=None if y else "Nút → chương trình")
            ax.barh(y, s["mean_draw"], left=s["mean_wake"], height=0.45, color=ORANGE, edgecolor="white",
                    linewidth=1.5, label=None if y else "Chương trình → LCD")
            ax.text(s["mean"], y, f"  {s['mean_wake']:.2f} + {s['mean_draw']:.2f} = {s['mean']:.2f} ms", va="center")
        ax.set_yticks(range(len(modes)), [LABEL[m] for m in modes])
        ax.set_ylim(len(modes) - 0.5, -0.5)
        ax.set_xlim(0, axis_max(max(s["mean"] for s in stats.values()), 1.5))
        ax.set_xlabel("Trung bình (ms)")
        ax.grid(axis="x", color=GRID, linewidth=0.8)
        fig.legend(loc="outside lower left", ncols=2, frameon=False)
        save(fig, "latency_parts.png", "Độ trễ nằm ở đâu")

    if "bounce" in data:
        found = [b for _, _, rows in data["bounce"] for b in bursts(rows)[0]]
        fig, ax = plt.subplots(figsize=(6.5, 3.4), layout="constrained")
        for i, gpio in enumerate(BUTTONS):
            for kind, shift in (("press", -0.17), ("release", 0.17)):
                ms = [b["ms"] for b in found if b["gpio"] == gpio and b["kind"] == kind]
                # a fixed zigzag keeps equal values apart
                y = [i + shift + 0.03 * (k % 5 - 2) for k in range(len(ms))]
                ax.scatter(ms, y, s=26, color=colour[kind], edgecolor="white", linewidth=0.6,
                           label=f"Lúc {LABEL[kind]}" if i == 0 else None, zorder=3, clip_on=False)
        ax.axvline(DEBOUNCE_MS, color=INK2, linewidth=1.2)
        ax.text(DEBOUNCE_MS, -0.62, f"cửa sổ chống dội {DEBOUNCE_MS} ms ", ha="right", va="bottom", color=INK2)
        ax.set_yticks(range(len(BUTTONS)), list(BUTTONS.values()))
        ax.set_ylim(len(BUTTONS) - 0.5, -0.7)
        ax.set_xlim(0, axis_max(max([DEBOUNCE_MS] + [b["ms"] for b in found]), 1.05))
        ax.set_xlabel("Từ lần đổi mức đầu đến lần đổi mức cuối (ms); 0 = không dội")
        ax.grid(axis="x", color=GRID, linewidth=0.8)
        fig.legend(loc="outside lower left", ncols=2, frameon=False)
        save(fig, "bounce.png", "Độ dội của từng nút")

    if "boot" in data:
        times = sorted(boot_times(data).items())
        fig, ax = plt.subplots(figsize=(6.5, 1.3 + 0.5 * len(times)), layout="constrained")
        for y, (_, t) in enumerate(times):
            ax.scatter(t, [y] * len(t), s=40, color=BLUE, edgecolor="white", linewidth=0.8, zorder=3)
            ax.text(max(t), y, f"   trung bình {sum(t) / len(t):.2f} s (n = {len(t)})", va="center")
        ax.set_yticks(range(len(times)), [k for k, _ in times])
        ax.set_ylim(len(times) - 0.5, -0.5)
        ax.set_xlim(0, axis_max(max(max(t) for _, t in times), 1.6))
        ax.set_xlabel("Giây từ lúc kernel bắt đầu chạy; mỗi chấm là một lần khởi động")
        ax.grid(axis="x", color=GRID, linewidth=0.8)
        save(fig, "boot.png", "Khi nào driver sẵn sàng")
    return names


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", maxsplit=1)[0])
    parser.add_argument("directory")
    parser.add_argument("--out", help="where to write (default: the same directory)")
    parser.add_argument("--no-charts", action="store_true", help="only write summary.md")
    args = parser.parse_args(argv)
    out_dir = args.out or args.directory

    data = load(args.directory)
    if not data:
        print(f"không có file đo nào dùng được trong {args.directory}", file=sys.stderr)
        return 1
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "summary.md"), "w", encoding="utf-8") as f:
        f.write(summary(data))
    names = ["summary.md"]
    if not args.no_charts:
        try:
            names += draw_charts(data, out_dir)
        except ImportError:
            print("chưa có matplotlib nên chưa vẽ biểu đồ; cài bằng: pip install matplotlib", file=sys.stderr)
    print(f"đã ghi vào {out_dir}: {', '.join(names)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
