# Benchmark results

Comparison of `JaggedArrayMatrix` vs `ContiguousArrayMatrix` determinant speed.

- Date: 2026-12-25T01:13:54+03:00
- CPU: 16 x 3793 MHz
- Build type: `release`
- Google Benchmark: v1.10.0

Direct `det()` calls and virtual calls through `IMatrix<T>&` have almost no difference in speed (median difference 1.0%), so the plots show direct calls only; full virtual-dispatch timings are listed below.

## Bareiss

| n | JaggedArray | ContiguousArray | Faster | Speedup |
| ---: | ---: | ---: | ---: | ---: |
| 8 | 276 ns | 209 ns | ContiguousArray | 1.32x |
| 12 | 835 ns | 720 ns | ContiguousArray | 1.16x |
| 16 | 1.97 µs | 1.74 µs | ContiguousArray | 1.13x |
| 20 | 3.92 µs | 3.48 µs | ContiguousArray | 1.13x |
| 24 | 6.27 µs | 5.85 µs | ContiguousArray | 1.07x |

CPU BigO — JaggedArray: 0.464 N^3; ContiguousArray: 0.426 N^3.

## LUP

| n | JaggedArray | ContiguousArray | Faster | Speedup |
| ---: | ---: | ---: | ---: | ---: |
| 8 | 256 ns | 224 ns | ContiguousArray | 1.14x |
| 12 | 514 ns | 510 ns | ContiguousArray | 1.01x |
| 16 | 924 ns | 957 ns | JaggedArray | 1.04x |
| 20 | 1.48 µs | 1.67 µs | JaggedArray | 1.13x |
| 24 | 2.07 µs | 2.5 µs | JaggedArray | 1.21x |
| 32 | 3.85 µs | 5.67 µs | JaggedArray | 1.47x |
| 64 | 23.1 µs | 41.4 µs | JaggedArray | 1.79x |
| 128 | 158 µs | 318 µs | JaggedArray | 2.01x |
| 256 | 1.25 ms | 2.45 ms | JaggedArray | 1.95x |

CPU BigO — JaggedArray: 0.0748 N^3; ContiguousArray: 0.146 N^3.

## Complexity fit (all benchmarks)

| Benchmark | CPU BigO | RMS |
| --- | ---: | ---: |
| BM_det/bareiss_int64_contiguous | 0.426 N^3 | 0.016% |
| BM_det/bareiss_int64_jagged | 0.464 N^3 | 0.045% |
| BM_det/lup_double_contiguous | 0.146 N^3 | 0.013% |
| BM_det/lup_double_jagged | 0.0748 N^3 | 0.0092% |
| BM_det_interface/bareiss_int64_contiguous | 0.424 N^3 | 0.011% |
| BM_det_interface/bareiss_int64_jagged | 0.479 N^3 | 0.014% |
| BM_det_interface/lup_double_contiguous | 0.145 N^3 | 0.016% |
| BM_det_interface/lup_double_jagged | 0.0746 N^3 | 0.012% |

## Through `IMatrix<T>&` (virtual dispatch)

| Algorithm | n | JaggedArray | ContiguousArray |
| --- | ---: | ---: | ---: |
| Bareiss | 8 | 280 ns | 210 ns |
| Bareiss | 12 | 852 ns | 728 ns |
| Bareiss | 16 | 2.01 µs | 1.74 µs |
| Bareiss | 20 | 3.87 µs | 3.44 µs |
| Bareiss | 24 | 6.58 µs | 5.84 µs |
| LUP | 8 | 258 ns | 220 ns |
| LUP | 12 | 509 ns | 491 ns |
| LUP | 16 | 1.06 µs | 957 ns |
| LUP | 20 | 1.51 µs | 1.66 µs |
| LUP | 24 | 2.08 µs | 2.52 µs |
| LUP | 32 | 4.44 µs | 5.48 µs |
| LUP | 64 | 24 µs | 41.3 µs |
| LUP | 128 | 159 µs | 318 µs |
| LUP | 256 | 1.25 ms | 2.43 ms |

## Plots

![Bareiss determinant time vs matrix size with BigO fit](bareiss_time_vs_size.png)

![LUP determinant time vs matrix size with BigO fit](lup_time_vs_size.png)

## Reproducing

```bash
uv run bench/main.py     # benchmarks, Markdown report, and plots
```

