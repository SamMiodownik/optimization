#include "cache_project.h"

int tile_size_bytes(void) {
    return (int)sizeof(Tile);
}

int tile_type_offset(void) {
    return 0;
}

int tile_values_offset(void) {
    return 2;
}

int tile_deltas_offset(void) {
    return 26;
}

int tile_checksum_offset(void) {
    return 52;
}

int tile_dirty_offset(void) {
    return 56;
}

long tile_byte_offset(int row, int column, int columns) {
    return (long)(row * columns + column) * (long)tile_size_bytes();
}

long value_byte_offset(int row, int column, int lane, int columns) {
    return (tile_byte_offset(row, column, columns) + tile_values_offset() + lane*sizeof(short));
}

long delta_byte_offset(int row, int column, int lane, int columns) {
    return (tile_byte_offset(row, column, columns) + tile_deltas_offset() + lane*sizeof(short));
}

long checksum_byte_offset(int row, int column, int columns) {
    return (tile_byte_offset(row, column, columns) + tile_checksum_offset());
}

long dirty_byte_offset(int row, int column, int columns) {
    return tile_byte_offset(row, column, columns) + tile_dirty_offset();
}
