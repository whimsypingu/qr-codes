#ifndef ENCODE_H
#define ENCODE_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define MAX_BYTES 256

typedef struct {
    uint8_t data[MAX_BYTES];
    int32_t bit_count;
} Bitstream;

void append_bits(Bitstream *stream, uint32_t value, int32_t num_bits);
Bitstream encode(const char *text);
void print_bitstream(const Bitstream *stream);

#endif