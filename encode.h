#ifndef ENCODE_H
#define ENCODE_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define MAX_BYTES 256
#define MAX_DATA_BYTES_PER_BLOCK 128
#define MAX_EC_BYTES_PER_BLOCK 32

typedef struct {
    int version;
    char ec_level;
    uint8_t ec_codewords;
    uint8_t g1_blocks;
    uint8_t g1_data_bytes;
    uint8_t g2_blocks;
    uint8_t g2_data_bytes;
} RS_Block_Info;

typedef struct {
    uint8_t x;
    uint8_t y;
} BitMetadata;

typedef struct {
    uint8_t data[MAX_DATA_BYTES_PER_BLOCK];
    uint8_t ec[MAX_EC_BYTES_PER_BLOCK];
    uint8_t data_len;
    uint8_t ec_len;

    BitMetadata data_coords[MAX_DATA_BYTES_PER_BLOCK * 8];
    BitMetadata ec_coords[MAX_EC_BYTES_PER_BLOCK * 8];
} RS_Block;

typedef struct {
    uint8_t data[MAX_BYTES];
    int32_t bit_count;
} Bitstream;

RS_Block* make_blocks(const int version, const char *text);
void process_blocks(const int version, RS_Block* blocks);
Bitstream interleave_blocks(const int version, RS_Block* blocks);


Bitstream encode_meat(const int version, const char *text);
Bitstream encode_format(uint8_t ec_level, uint8_t mask_pattern);
Bitstream encode_version(uint8_t version);

void clear_stream(Bitstream *stream);
uint8_t read_bit(const Bitstream *stream, int bit_index);
void print_bitstream(const Bitstream *stream);

#endif