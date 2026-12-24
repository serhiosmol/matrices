#!/usr/bin/env python3
# /// script
# requires-python = ">=3.10"
# dependencies = ["matplotlib"]
# ///
"""Plot determinant timings vs matrix size with fitted BigO curves overlaid.

Bareiss and LUP get separate PNGs. Direct `det()` timings are drawn as
connected points (blue for JaggedArray, orange for ContiguousArray); BigO fits
are continuous lines in distinct colors, named explicitly in the legend.

Usage:
    python3 bench/plot_results.py              # uses existing JSON (or runs hwmn_bench)
    python3 bench/plot_results.py --run        # re-runs hwmn_bench first
    uv run bench/plot_results.py               # downloads matplotlib automatically
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

from json_to_markdown import (
    DEFAULT_BENCH,
    DEFAULT_JSON,
    DEFAULT_MIN_TIME,
    big_o_str,
    parse_results,
    run_benchmark,
    suite_parts,
    time_and_iterations,
    to_ns,
)

BASE_COLORS = {"JaggedArray": "tab:blue", "ContiguousArray": "tab:orange"}
# BigO fit lines never reuse the blue/orange of the two array bases.
FIT_COLORS = {"JaggedArray": "#1b9e77", "ContiguousArray": "#7570b3"}


def ensure_matplotlib():
    """Import matplotlib, bootstrapping it with `uv` if it is not installed."""
    try:
        import matplotlib
        return matplotlib
    except ImportError:
        if os.environ.get("BENCH_PLOT_UV_BOOTSTRAP") == "1":
            raise SystemExit("matplotlib is still unavailable after uv bootstrap") from None

        uv = shutil.which("uv") or str(Path.home() / ".local" / "bin" / "uv")
        if not Path(uv).is_file():
            raise SystemExit(
                "matplotlib is not installed and 'uv' was not found.\n"
                "Install uv:  curl -LsSf https://astral.sh/uv/install.sh | sh\n"
                "Or run:      uv run bench/plot_results.py"
            )
        env = os.environ.copy()
        env["BENCH_PLOT_UV_BOOTSTRAP"] = "1"
        print(f"bootstrapping matplotlib via {uv} ...", file=sys.stderr)
        os.execve(uv, [uv, "run", "--with", "matplotlib", str(Path(__file__).resolve()),
                       *sys.argv[1:]], env)


def big_o_exponent(record: dict) -> float:
    match = re.search(r"\^\s*(\d+(?:\.\d+)?)", record.get("big_o", ""))
    return float(match.group(1)) if match else 3.0


def fit_points(record: dict, x_min: float, x_max: float, samples: int = 120) -> tuple[list[float], list[float]]:
    """Evaluate `A * n^k` (in microseconds) on a smooth log-spaced grid."""
    coeff_ns = to_ns(record["cpu_coefficient"], record.get("time_unit", "ns"))
    exponent = big_o_exponent(record)
    lo, hi = x_min * 0.9, x_max * 1.1
    xs = [lo * (hi / lo) ** (i / (samples - 1)) for i in range(samples)]
    ys = [coeff_ns * x ** exponent / 1e3 for x in xs]  # ns -> us
    return xs, ys


def plot_results(data: dict, out_dir: Path, show: bool, plt) -> list[Path]:
    """One PNG per algorithm: measured points with lines plus continuous BigO fits."""
    from matplotlib.lines import Line2D

    measurements, summary_aggregates, per_size_aggregates = parse_results(data)
    series: dict[tuple[str, str, str], list[tuple[int, float, str]]] = defaultdict(list)
    for (suite, size), records in measurements.items():
        if size is None:
            continue
        family, alg, base = suite_parts(suite)
        if family != "BM_det" or base is None:  # direct det() calls only
            continue
        ns, _ = time_and_iterations((suite, size), measurements, per_size_aggregates)
        series[(alg, family, base)].append((size, ns / 1e3, suite))  # microseconds

    if not series:
        raise RuntimeError("no per-size benchmark measurements found in JSON")

    algorithms = [a for a in ("Bareiss", "LUP") if any(k[0] == a for k in series)]
    algorithms += sorted({alg for alg, _, _ in series} - set(algorithms))
    paths = []

    for alg in algorithms:
        fig, ax = plt.subplots(figsize=(11.5, 7.0))
        measured_handles = []
        fit_handles = []

        for (a, _, base), points in sorted(series.items()):
            if a != alg:
                continue
            triples = sorted(points)
            xs = [p[0] for p in triples]
            ys = [p[1] for p in triples]
            base_color = BASE_COLORS.get(base, "tab:green")

            # Measured timings: connected points.
            ax.plot(xs, ys, marker="o", linestyle="-", color=base_color,
                    linewidth=2.0, markersize=6.5, markeredgewidth=0.8,
                    markeredgecolor="black", zorder=3)
            measured_handles.append(
                Line2D([0], [0], color=base_color, marker="o", linestyle="-",
                       linewidth=2.0, markersize=6.5, label=f"{base} — measured")
            )

            # BigO fit: continuous line in a color not used by either array base.
            fit_color = FIT_COLORS.get(base, "black")
            for suite in sorted({p[2] for p in triples}):
                big_o = summary_aggregates.get((suite, "BigO"))
                if not big_o:
                    continue
                fit_xs, fit_ys = fit_points(big_o, xs[0], xs[-1])
                ax.plot(fit_xs, fit_ys, color=fit_color, linestyle="-",
                        linewidth=2.4, alpha=0.9, zorder=2)
                fit_handles.append(
                    Line2D([0], [0], color=fit_color, linestyle="-", linewidth=2.4,
                           label=f"BigO fit: {base} — {big_o_str(summary_aggregates, suite)}")
                )

        ax.set_title(f"{alg} — determinant time vs matrix size ({'int64_t' if alg == 'Bareiss' else 'double'})",
                     fontsize=14)
        ax.set_xlabel("matrix size n", fontsize=12)
        ax.set_ylabel("CPU time for one matrix (µs)", fontsize=12)
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.tick_params(labelsize=10)
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(handles=measured_handles + fit_handles, loc="upper left",
                  fontsize=10, framealpha=0.95)
        fig.tight_layout()
        path = out_dir / f"{alg.lower()}_time_vs_size.png"
        fig.savefig(path, dpi=150)
        if not show:
            plt.close(fig)
        paths.append(path)

    return paths


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", type=Path, default=DEFAULT_JSON, help="Google Benchmark JSON file")
    parser.add_argument("--bench", type=Path, default=DEFAULT_BENCH, help="hwmn_bench executable")
    parser.add_argument("-o", "--out-dir", type=Path, default=Path(__file__).resolve().parent,
                        help="directory for PNG files (default: bench/)")
    parser.add_argument("--run", action="store_true", help="re-run hwmn_bench before plotting")
    parser.add_argument("--repetitions", type=int, default=1)
    parser.add_argument("--min-time", default=DEFAULT_MIN_TIME)
    parser.add_argument("--show", action="store_true", help="also open an interactive window")
    args = parser.parse_args()

    matplotlib = ensure_matplotlib()
    if not args.show:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    if args.run or not args.json.is_file():
        try:
            run_benchmark(args.bench, args.json, args.repetitions, args.min_time)
        except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1

    try:
        data = json.loads(args.json.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"error: cannot read {args.json}: {exc}", file=sys.stderr)
        return 1

    args.out_dir.mkdir(parents=True, exist_ok=True)
    try:
        paths = plot_results(data, args.out_dir, args.show, plt)
    except RuntimeError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    for path in paths:
        print(f"wrote {path}")

    if args.show:
        plt.show()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
