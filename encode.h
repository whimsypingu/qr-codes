#ifndef ENCODE_H
#define ENCODE_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define MAX_BYTES 256

typedef struct {
    uint8_t data[MAX_BYTES];
    int32_t bit_count;
} Bitstream;

void append_bits(Bitstream *stream, uint32_t value, int num_bits);
Bitstream encode(const int version, const char *text);
uint8_t read_bit(const Bitstream *stream, int bit_index);
void print_bitstream(const Bitstream *stream);

#endif