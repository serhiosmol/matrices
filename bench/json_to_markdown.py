#!/usr/bin/env python3
"""Run the Google Benchmark binary and render its JSON as a Markdown report.

The report has separate Bareiss and LUP tables so the two array bases
(JaggedArray vs ContiguousArray) can be compared directly.

Usage:
    python3 bench/json_to_markdown.py                # runs hwmn_bench itself
    python3 bench/json_to_markdown.py --no-run       # reuse an existing JSON
    python3 bench/json_to_markdown.py --repetitions 3 --min-time 0.1
"""

import argparse
import json
import statistics
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

BENCH_DIR = Path(__file__).resolve().parent
REPO_ROOT = BENCH_DIR.parent
DEFAULT_BENCH = REPO_ROOT / "build" / "bench" / "hwmn_bench"
DEFAULT_JSON = REPO_ROOT / "build" / "bench" / "results.json"
DEFAULT_OUTPUT = BENCH_DIR / "README.md"
DEFAULT_MIN_TIME = "0.1s"

UNIT_TO_NS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}
BASE_LABELS = {"jagged": "JaggedArray", "contiguous": "ContiguousArray"}


def escape(text: str) -> str:
    return text.replace("|", r"\|")


def to_ns(value: float, unit: str) -> float:
    return value * UNIT_TO_NS.get(unit, 1.0)


def format_time(ns: float) -> str:
    for threshold, suffix in ((1e9, "s"), (1e6, "ms"), (1e3, "µs")):
        if ns >= threshold:
            return f"{ns / threshold:.3g} {suffix}"
    return f"{ns:.3g} ns"


def split_name(run_name: str) -> tuple[str, int | None]:
    """Split 'BM_det/bareiss_int64_jagged/24' into ('BM_det/bareiss_int64_jagged', 24)."""
    tail = run_name.rsplit("/", 1)[-1]
    if tail.isdigit():
        return run_name.rsplit("/", 1)[0], int(tail)
    return run_name, None


def suite_parts(suite: str) -> tuple[str, str, str | None]:
    """Return (family, algorithm, array_base) from e.g. 'BM_det/bareiss_int64_jagged'."""
    family, _, label = suite.partition("/")
    low = label.lower()
    algorithm = "Bareiss" if "bareiss" in low else "LUP" if "lup" in low else label
    base = next((label for key, label in BASE_LABELS.items() if key in low), None)
    return family, algorithm, base


def parse_results(data: dict) -> tuple[dict, dict, dict]:
    """Return (measurements, summary_aggregates, per_size_aggregates).

    measurements: (suite, size) -> list of iteration records
    summary_aggregates: (suite, aggregate_name) -> record (BigO, RMS, ...)
    per_size_aggregates: (suite, size, aggregate_name) -> record (median, mean, ...)
    """
    measurements: dict = defaultdict(list)
    summary_aggregates: dict = {}
    per_size_aggregates: dict = {}

    for record in data.get("benchmarks", []):
        suite, size = split_name(record.get("run_name", record["name"]))
        aggregate = record.get("aggregate_name")
        if aggregate is None:
            measurements[(suite, size)].append(record)
        elif size is None:
            summary_aggregates[(suite, aggregate)] = record
        else:
            per_size_aggregates[(suite, size, aggregate)] = record

    return measurements, summary_aggregates, per_size_aggregates


def time_and_iterations(key: tuple, measurements: dict, per_size_aggregates: dict) -> tuple[float, int]:
    """Prefer the median aggregate, otherwise the fastest iteration."""
    suite, size = key
    if (suite, size, "median") in per_size_aggregates:
        agg = per_size_aggregates[(suite, size, "median")]
        iterations = int(statistics.median(r["iterations"] for r in measurements[key]))
        return to_ns(agg["cpu_time"], agg.get("time_unit", "ns")), iterations

    records = measurements[key]
    return (
        min(to_ns(r["cpu_time"], r.get("time_unit", "ns")) for r in records),
        int(statistics.median(r["iterations"] for r in records)),
    )


def big_o_str(summary_aggregates: dict, suite: str) -> str:
    big_o = summary_aggregates.get((suite, "BigO"))
    if not big_o:
        return "-"
    coeff_ns = to_ns(big_o["cpu_coefficient"], big_o.get("time_unit", "ns"))
    expr = big_o.get("big_o", "")
    return f"{format_time(coeff_ns)} * {expr}" if coeff_ns >= 1000 else f"{coeff_ns:.3g} {expr}".strip()


def markdown_table(headers: list[str], rows: list[list[str]], align_right: set[int] | None = None) -> str:
    align_right = align_right or set()
    sep = ["---:" if i in align_right else "---" for i in range(len(headers))]
    lines = [
        "| " + " | ".join(escape(h) for h in headers) + " |",
        "| " + " | ".join(sep) + " |",
    ]
    for row in rows:
        lines.append("| " + " | ".join(escape(cell) for cell in row) + " |")
    return "\n".join(lines)


def run_benchmark(bench: Path, json_path: Path, repetitions: int = 1,
                  min_time: str | None = None, benchmark_filter: str | None = None) -> None:
    if not bench.is_file():
        raise RuntimeError(
            f"benchmark executable not found: {bench}\n"
            "Build it first:\n"
            "  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_BENCHMARKS=ON\n"
            "  cmake --build build --target hwmn_bench"
        )
    json_path.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        str(bench),
        f"--benchmark_out={json_path}",
        "--benchmark_out_format=json",
        f"--benchmark_repetitions={repetitions}",
    ]
    if min_time:
        cmd.append(f"--benchmark_min_time={min_time}")
    if benchmark_filter:
        cmd.append(f"--benchmark_filter={benchmark_filter}")
    print("+ " + " ".join(cmd), file=sys.stderr)
    subprocess.run(cmd, check=True)


def algorithm_table(algorithm: str, family: str, measurements: dict,
                    per_size_aggregates: dict, summary_aggregates: dict) -> str:
    """Comparison table for one algorithm: JaggedArray vs ContiguousArray by n."""
    by_size: dict[int, dict[str, tuple[float, str]]] = defaultdict(dict)
    for suite, size in measurements:
        fam, alg, base = suite_parts(suite)
        if size is None or fam != family or alg != algorithm or base is None:
            continue
        ns, _ = time_and_iterations((suite, size), measurements, per_size_aggregates)
        by_size[size][base] = (ns, suite)

    bases = [BASE_LABELS["jagged"], BASE_LABELS["contiguous"]]
    rows = []
    for n in sorted(by_size):
        entries = by_size[n]
        available = {base: entries[base][0] for base in bases if base in entries}
        if not available:
            continue
        faster = min(available, key=available.get) if len(available) == 2 else "-"
        speedup = (f"{max(available.values()) / min(available.values()):.2f}x"
                   if len(available) == 2 and min(available.values()) > 0 else "-")
        rows.append([str(n)] + [format_time(entries[base][0]) if base in entries else "-"
                                for base in bases] + [faster, speedup])

    lines = [markdown_table(["n"] + bases + ["Faster", "Speedup"], rows, set(range(5)))]
    fits = []
    for base in bases:
        suites = {suite for size in by_size for b, (_, suite) in by_size[size].items() if b == base}
        if suites:
            fits.append(f"{base}: {big_o_str(summary_aggregates, sorted(suites)[0])}")
    lines.append("")
    lines.append("CPU BigO — " + "; ".join(fits) + ".")
    return "\n".join(lines)


def build_report(data: dict) -> str:
    measurements, summary_aggregates, per_size_aggregates = parse_results(data)
    context = data.get("context", {})
    parts: list[str] = ["# Benchmark results", ""]
    parts.append("Comparison of `JaggedArrayMatrix` vs `ContiguousArrayMatrix` determinant speed.")
    parts.append("")

    meta = []
    if context.get("date"):
        meta.append(f"- Date: {context['date']}")
    if context.get("num_cpus"):
        mhz = context.get("mhz_per_cpu")
        meta.append(f"- CPU: {context['num_cpus']} x {mhz:.0f} MHz" if mhz
                    else f"- CPUs: {context['num_cpus']}")
    if context.get("library_build_type"):
        meta.append(f"- Build type: `{context['library_build_type']}`")
    if context.get("library_version"):
        meta.append(f"- Google Benchmark: {context['library_version']}")
    parts.extend(meta)
    parts.append("")

    build_type = str(context.get("library_build_type", "")).lower()
    if build_type and build_type != "release":
        parts.append("> **Warning:** these timings come from a non-Release build "
                     f"(`{context['library_build_type']}`). Reconfigure with "
                     "`-DCMAKE_BUILD_TYPE=Release` before comparing results.")
        parts.append("")

    # Compare direct det() with virtual dispatch through IMatrix<T>&.
    timings = {}
    for (suite, size), records in measurements.items():
        if size is None:
            continue
        family, alg, base = suite_parts(suite)
        if base is None:
            continue
        timings[(family, alg, base, size)] = time_and_iterations(
            (suite, size), measurements, per_size_aggregates)[0]
    dispatch_diffs = []
    for (family, alg, base, size), direct_ns in timings.items():
        if family != "BM_det":
            continue
        via_iface = timings.get(("BM_det_interface", alg, base, size))
        if via_iface and max(direct_ns, via_iface) > 0:
            dispatch_diffs.append(abs(direct_ns - via_iface) / max(direct_ns, via_iface) * 100)
    if dispatch_diffs:
        parts.append("Direct `det()` calls and virtual calls through `IMatrix<T>&` have "
                     f"almost no difference in speed (median difference "
                     f"{statistics.median(dispatch_diffs):.1f}%), so the plots show direct calls "
                     "only; full virtual-dispatch timings are listed below.")
        parts.append("")

    # One section per algorithm, focused on the array-base comparison.
    found = {suite_parts(s)[1] for s, _ in measurements if suite_parts(s)[0] == "BM_det"}
    algorithms = [a for a in ("Bareiss", "LUP") if a in found] + sorted(found - {"Bareiss", "LUP"})
    for algorithm in algorithms:
        parts.append(f"## {algorithm}")
        parts.append("")
        parts.append(algorithm_table(algorithm, "BM_det", measurements,
                                     per_size_aggregates, summary_aggregates))
        parts.append("")

    # BigO / RMS for every benchmark.
    summary_names = sorted({suite for suite, _ in summary_aggregates})
    if summary_names:
        summary_rows = []
        for suite in summary_names:
            rms = summary_aggregates.get((suite, "RMS"))
            summary_rows.append([suite, big_o_str(summary_aggregates, suite),
                                 f"{rms['rms']:.2g}%" if rms else "-"])
        parts.append("## Complexity fit (all benchmarks)")
        parts.append("")
        parts.append(markdown_table(["Benchmark", "CPU BigO", "RMS"], summary_rows, {1, 2}))
        parts.append("")

    # Virtual-dispatch variants, kept out of the main array-base tables.
    iface_keys = [k for k in measurements if k[0].startswith("BM_det_interface/") and k[1] is not None]
    if iface_keys:
        by_alg: dict[str, dict[tuple[str, int], float]] = defaultdict(dict)
        for key in iface_keys:
            _, alg, base = suite_parts(key[0])
            by_alg[alg][(base or key[0], key[1])] = time_and_iterations(
                key, measurements, per_size_aggregates)[0]
        rows = []
        for alg in sorted(by_alg):
            for n in sorted({n for _, n in by_alg[alg]}):
                vals = [by_alg[alg].get((base, n)) for base in
                        (BASE_LABELS["jagged"], BASE_LABELS["contiguous"])]
                rows.append([alg, str(n)] + [format_time(v) if v is not None else "-" for v in vals])
        parts.append("## Through `IMatrix<T>&` (virtual dispatch)")
        parts.append("")
        parts.append(markdown_table(["Algorithm", "n"] + list(BASE_LABELS.values()), rows, {1, 2, 3}))
        parts.append("")

    parts.append("## Plots")
    parts.append("")
    for algorithm in algorithms:
        parts.append(f"![{algorithm} determinant time vs matrix size with BigO fit]"
                     f"({algorithm.lower()}_time_vs_size.png)")
        parts.append("")

    parts.append("## Reproducing")
    parts.append("")
    parts.append("```bash")
    parts.append("uv run bench/main.py     # benchmarks, Markdown report, and plots")
    parts.append("```")
    parts.append("")
    parts.append("")

    return "\n".join(parts)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, nargs="?", help="optional JSON path (sets --json)")
    parser.add_argument("--json", type=Path, default=DEFAULT_JSON, help="JSON result path")
    parser.add_argument("--bench", type=Path, default=DEFAULT_BENCH, help="hwmn_bench executable")
    parser.add_argument("-o", "--output", type=Path, default=DEFAULT_OUTPUT,
                        help="Markdown output (default: bench/README.md)")
    parser.add_argument("--repetitions", type=int, default=1, help="--benchmark_repetitions")
    parser.add_argument("--min-time", default=DEFAULT_MIN_TIME,
                        help="--benchmark_min_time (default: 0.1s)")
    parser.add_argument("--filter", dest="benchmark_filter", default=None,
                        help="--benchmark_filter regex")
    parser.add_argument("--no-run", action="store_true", help="reuse existing JSON without running")
    args = parser.parse_args()

    json_path = args.input or args.json
    if not args.no_run:
        try:
            run_benchmark(args.bench, json_path, args.repetitions, args.min_time,
                          args.benchmark_filter)
        except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1

    try:
        data = json.loads(json_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"error: cannot read {json_path}: {exc}", file=sys.stderr)
        return 1

    report = build_report(data)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(report, encoding="utf-8")
    print(f"wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
