#!/usr/bin/env python3
# /// script
# requires-python = ">=3.10"
# dependencies = ["matplotlib"]
# ///
"""Run the determinant benchmarks and generate the Markdown report and plots.

Usage:
    uv run bench/main.py
    uv run bench/main.py --repetitions 3 --min-time 0.2s
    cd bench && uv run main.py
"""

import argparse
import json
import subprocess
import sys
from pathlib import Path

BENCH_DIR = Path(__file__).resolve().parent
REPO_ROOT = BENCH_DIR.parent
sys.path.insert(0, str(BENCH_DIR))

try:
    import matplotlib
except ImportError:
    raise SystemExit("matplotlib is required; run this script with 'uv run bench/main.py'") from None
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from json_to_markdown import (  # noqa: E402
    DEFAULT_BENCH,
    DEFAULT_MIN_TIME,
    build_report,
    run_benchmark,
)
from plot_results import plot_results  # noqa: E402


def ensure_built(bench: Path, root: Path) -> None:
    """Configure a Release build with benchmarks enabled if the binary is missing."""
    if bench.is_file():
        return
    build_dir = root / "build"
    print("building hwmn_bench (Release, BUILD_BENCHMARKS=ON) ...", file=sys.stderr)
    subprocess.run(
        ["cmake", "-S", str(root), "-B", str(build_dir),
         "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_BENCHMARKS=ON"],
        check=True,
    )
    subprocess.run(
        ["cmake", "--build", str(build_dir), "--target", "hwmn_bench"],
        check=True,
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", type=Path, default=BENCH_DIR,
                        help="directory for README.md and PNG plots (default: bench/)")
    parser.add_argument("--json", type=Path, default=REPO_ROOT / "build" / "bench" / "results.json",
                        help="Google Benchmark JSON output path")
    parser.add_argument("--bench", type=Path, default=DEFAULT_BENCH, help="hwmn_bench executable")
    parser.add_argument("--repetitions", type=int, default=1, help="--benchmark_repetitions")
    parser.add_argument("--min-time", default=DEFAULT_MIN_TIME, help="--benchmark_min_time")
    parser.add_argument("--filter", dest="benchmark_filter", default=None,
                        help="--benchmark_filter regex")
    args = parser.parse_args()

    try:
        ensure_built(args.bench, REPO_ROOT)
        run_benchmark(args.bench, args.json, args.repetitions,
                      args.min_time, args.benchmark_filter)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    try:
        data = json.loads(args.json.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"error: cannot read {args.json}: {exc}", file=sys.stderr)
        return 1

    args.out_dir.mkdir(parents=True, exist_ok=True)
    report_path = args.out_dir / "README.md"
    report_path.write_text(build_report(data), encoding="utf-8")
    print(f"wrote {report_path}")
    for path in plot_results(data, args.out_dir, False, plt):
        print(f"wrote {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
