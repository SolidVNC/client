# Benchmarks

```sh
cmake -B build-bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSOLIDVNC_BENCH=ON -DSOLIDVNC_GUI=OFF
cmake --build build-bench --target bench_scaler bench_computers bench_heap bench_pages
build-bench/bench/bench_scaler
build-bench/bench/bench_computers
build-bench/bench/bench_heap
build-bench/bench/bench_pages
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

### Decision

`Scaler` calculates the average with weights. The two other methods skip
pixels when the window is much smaller, and small text is then not legible.

The time in the table is for a full screen. The viewer scales only the areas
that changed. One typed word needs less than 0.01 ms.

## Saved computers

The benchmark compares one file for all computers with one file for each
computer. The lists are synthetic. The computer is the same as above.

| Computers | Read one file | Read many files |
| --- | --- | --- |
| 10 | 0.00 ms | 0.02 ms |
| 100 | 0.03 ms | 0.24 ms |
| 1,000 | 0.34 ms | 2.46 ms |
| 10,000 | 3.71 ms | 33.79 ms |

With 10,000 computers, a search needs 3.13 ms and a change needs 7.80 ms.

### Decision

The program uses one file. It is faster to read, and a user can copy it to a
different computer in one step. A search examines each computer. An index is
not necessary.

## Page images to PDF

On Linux and macOS, the client changes page images to PDF before it prints
them. The benchmark uses synthetic A4 pages with 300 dots in 25.4 mm and
colors. Each has 26 MB of pixels.

| Page | Page images | PDF, zlib level 1 | Time | PDF, zlib level 6 | Time |
| --- | --- | --- | --- | --- | --- |
| White | Less than 1 KB | 114 KB | 17 ms | 26 KB | 46 ms |
| Text | 22 KB | 775 KB | 28 ms | 441 KB | 132 ms |
| A photo with noise | 23,890 KB | 18,584 KB | 454 ms | 20,451 KB | 911 ms |

Computer: Xeon, one thread, Clang.

### Decision

The program uses level 1. The file stays on this computer for a short time,
thus its size is not important.

## Memory on DOS

The benchmark releases and gets blocks of memory when there are many blocks
in use. The table gives the time of one release and one allocation.

Computer: the emulator DOSBox-X at 20,000 instructions in one millisecond,
approximately a 486 at 33 MHz.

| Blocks in use | C library | `BlockHeap` |
| --- | --- | --- |
| 500 | 80 us | 14 us |
| 2,000 | 214 us | 14 us |
| 8,000 | 582 us | 14 us |

### Decision

The DOS programs use `BlockHeap`. A program with windows has thousands of
blocks, and the C library looks at each free one. The other systems keep the
memory functions of their C library, which are as fast.

## The start on DOS

On the same emulator, the start window opens after 3 seconds with TrueType
fonts. The encrypted connection needs 4 seconds, and the first picture of
800x600 pixels needs 2 seconds more.
