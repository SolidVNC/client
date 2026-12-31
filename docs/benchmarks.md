# Benchmarks

```sh
cmake -B build-bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSOLIDVNC_BENCH=ON -DSOLIDVNC_GUI=OFF
cmake --build build-bench --target bench_scaler
build-bench/bench/bench_scaler
```

## Scaling

The viewer changes the size of the remote picture to the size of the window.
The benchmark compares three methods with a synthetic screen of text.

The error is the difference from an exact average (RMS, 0 to 255). A smaller
number is better. The benchmark does not measure the error for a larger
picture.

Computer: Xeon, 2.10 GHz, one thread, GCC.

| Remote screen | Window | Nearest pixel | Bilinear | `Scaler` |
| --- | --- | --- | --- | --- |
| 1920x1080 | 1280x720 | 0.48 ms, error 10.6 | 3.50 ms, error 2.3 | 4.22 ms, error 0.2 |
| 2560x1440 | 1920x1080 | 0.97 ms, error 9.0 | 7.77 ms, error 1.7 | 11.18 ms, error 0.2 |
| 3840x2160 | 1280x720 | 0.76 ms, error 9.6 | 4.74 ms, error 9.6 | 17.66 ms, error 0.2 |
| 1280x720 | 1920x1080 | 0.76 ms | 7.55 ms | 7.39 ms |

## Decision

`Scaler` calculates the average with weights. The two other methods skip
pixels when the window is much smaller, and small text is then not legible.

The time in the table is for a full screen. The viewer scales only the areas
that changed. One typed word needs less than 0.01 ms.
