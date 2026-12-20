#include "cache_project.h"

long process_grid_locality(Tile grid[][GRID_COLS], int rows) {
    int column;
    int row;
    int lane;
    long total = 0;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < GRID_COLS; column++) {
            for (lane = 0; lane < TILE_LANES; lane++) {
                grid[row][column].values[lane] =
                    (short)(grid[row][column].values[lane] +
                            grid[row][column].deltas[lane]);
            }
            int sum = 0;
            for (lane = 0; lane < TILE_LANES; lane++) {
                sum += grid[row][column].values[lane];
            }
            grid[row][column].checksum = sum;
            total += sum;
            grid[row][column].dirty = 1;
        }
    }

    return total;
}

int sum_values_unrolled(const short values[TILE_LANES]) {
    
    int sum = 0;
    for (int lane = 0; lane < TILE_LANES; lane += 4) {
        sum += values[lane] + values[lane + 1] + values[lane + 2] + values[lane + 3];
    }
    return sum;
}

void add_values_simd(short values[TILE_LANES],
                     const short deltas[TILE_LANES]) {
    __m128i value_lanes = _mm_loadu_si128((const __m128i *)values);
    __m128i delta_lanes = _mm_loadu_si128((const __m128i *)deltas);
    __m128i sums = _mm_add_epi16(value_lanes, delta_lanes);
    int lane;

    _mm_storeu_si128((__m128i *)values, sums);

    for (lane = 8; lane < 12; lane++) {
        values[lane] = (short)(values[lane] + deltas[lane]);
    }
}

long process_grid_optimized(Tile grid[][GRID_COLS], int rows) {
    int column;
    int row;
    long total = 0;

    for (row = 0; row < rows; row++) {
        for (column = 0; column < GRID_COLS; column++) {
            Tile *tile = &grid[row][column];

            add_values_simd(tile->values, tile->deltas);
            tile->checksum = sum_values_unrolled(tile->values);
            tile->dirty = 1;
            total += tile->checksum;
        }
    }

    return total;
}
