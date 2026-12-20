# Cache and Optimization Analysis

Name: Shalom Miodownik

## 1. Struct layout

Tile is 60 bytes on this platform. type occupies byte 0; one padding byte follows because short arrays require 2-byte alignment, placing values at byte 2. The 12 short values occupy bytes 2-25, and deltas begins at byte 26 with no extra padding. Both arrays end at byte 49. checksum is an int, so it is aligned to a 4-byte boundary at byte 52; bytes 50-51 are padding. dirty starts at byte 56. Three trailing padding bytes follow it, bringing the complete struct size to 60 bytes.

## 2. Policy report

Run:

```bash
make policy-report
```

Paste the twelve result rows below.

```text
FIFO,write-through,write-allocate,28260,540,532,0,8064,459000
FIFO,write-through,no-write-allocate,28152,648,532,0,8064,464400
FIFO,write-back,write-allocate,28260,540,532,540,540,82800
FIFO,write-back,no-write-allocate,28152,648,532,540,648,93600
LRU,write-through,write-allocate,28260,540,532,0,8064,459000
LRU,write-through,no-write-allocate,28152,648,532,0,8064,464400
LRU,write-back,write-allocate,28260,540,532,540,540,82800
LRU,write-back,no-write-allocate,28152,648,532,540,648,93600
Random,write-through,write-allocate,28195,605,597,0,8064,462250
Random,write-through,no-write-allocate,28029,771,597,0,8064,470550
Random,write-back,write-allocate,28195,605,597,596,596,88850
Random,write-back,no-write-allocate,28029,771,597,591,757,105200
```

## 3. Replacement policy

I chose FIFO replacement. FIFO and LRU tie in the policy report and both beat random. The tile-major access pattern revisits the value and delta lines for nearby work, and FIFO/LRU both retain the 8 useful working lines well enough for this workload.

## 4. Write policy

Write-back performs much better than write-through. It has 540 write backs and 540 lower-level writes with write-allocate, versus 8,064 lower-level writes for write-through. The dirty bit lets each modified tile line remain in cache until eviction or flush instead of writing to the lower level on every store.

## 5. Store-miss policy

Write-allocate performs better. A value miss allocates the cache line and is reused immediately because the corresponding write and later checksum use the same tile data. It has 540 misses versus 648 for no-write-allocate, while write-back also avoids any lower-level write on the store miss until an eventual eviction or flush.

## 6. Program organization

The optimized workload processes one tile completely before moving to the next. It reads each old value and corresponding delta, writes the updated value, and accumulates the checksum from that updated value. This removes the naive function's separate full-grid checksum and dirty passes, reducing 50 accesses per tile to 38. The tile-major order keeps value and delta lines in the cache for repeated nearby accesses.

## 7. 2D traversal

The real C grid is row-major: consecutive columns in a row are consecutive in memory. Each `Tile` is 60 bytes, so moving from `[row][column]` to `[row][column + 1]` advances 60 bytes and reaches the next adjacent tile. Moving to `[row + 1][column]` advances past all 64 tiles in the row, or $64 \times 60 = 3840$ bytes.

The final implementation uses row-major traversal, so consecutive iterations visit adjacent tiles and improve spatial locality. The former column-major outer loop repeatedly skipped across one full row and therefore did not provide the same sequential memory access pattern.

## 8. Loop unrolling

The scalar loop increments lane once per value and checks lane < TILE_LANES once per value, so it performs twelve iterations and twelve control checks. The unrolled loop increments lane by four and checks lane < TILE_LANES once per four-value group, so it performs three iterations and three checks. Each iteration also has one branch and executes the four-value sum values[lane] + values[lane + 1] + values[lane + 2] + values[lane + 3], for a total of twelve value reads. Thus the control overhead is reduced to roughly one-third while the arithmetic and memory reads remain the same.

## 9. SIMD

The 128-bit SSE2 operation processes eight short lanes at once. A 128-bit register contains 16 bytes, and each short occupies 2 bytes, so _mm_add_epi16 performs eight independent 16-bit additions on lanes 0-7.

The arrays contain twelve lanes, so eight lanes leave four lanes (8-11) remaining. An additional 128-bit operation is not suitable here because it would process past the end of the twelve-element arrays. The final four lanes are therefore updated separately with scalar C in a loop.

## 10. Final benchmark

Paste your result from:

```bash
make benchmark
```

```text
Naive median:     0.034398 seconds
Optimized median: 0.005120 seconds
Improvement:      85.1%
PASS: performance target reached
```

The row-major traversal improves spatial and temporal locality by processing one row of adjacent 60-byte tiles before moving to the next row. This allows the tile, values, deltas, checksum, and dirty field for each nearby access to be fetched efficiently from cache lines instead of repeatedly jumping between columns separated by a full row.

The larger per-instruction gains come from replacing scalar work with the required helpers: _mm_add_epi16 updates eight short lanes per packed SSE2 operation, while the final four lanes are handled separately. sum_values_unrolled reduces checksum loop control from one iteration per lane to one iteration per four lanes. The benchmark result cannot isolate each effect precisely, but the combined row-major layout, fewer loop-control operations, and packed arithmetic explain the observed speedup.

## 11. Inlining tradeoff

Inlining a tiny helper can improve performance by eliminating a call and return and allowing the compiler to keep its work in the surrounding instruction stream. It can also expose the helper body to additional compiler optimization, although the benchmark disables automatic vectorization.

Inlining is not always beneficial. A helper copied into many call sites increases executable code size and can reduce instruction-cache locality if the extra copies fill more of the cache or displace frequently executed code. The tradeoff depends on call frequency, helper size, surrounding optimization, and code-cache pressure, so repeated calls to a small helper are not automatically worth inlining.
