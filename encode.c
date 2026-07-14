#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BYTES 256

typedef struct {
    unsigned char data[MAX_BYTES];
    int bit_count;
} Bitstream;

void append_bits(Bitstream *stream, unsigned int value, int num_bits) {
    for (int i = num_bits - 1; i >= 0; i--) {
        int bit = (value >> i) & 1;

        int byte_index = stream->bit_count / 8;
        int bit_index = 7 - (stream->bit_count % 8);

        if (bit) {
            stream->data[byte_index] |= (1 << bit_index);
        } else {
            stream->data[byte_index] &= ~(1 << bit_index);
        }

        stream->bit_count++;
    }
}

Bitstream encode(const char *text) {
    Bitstream stream = { .bit_count = 0, .data = {0} };

    int text_len = strlen(text);

    append_bits(&stream, 0x04, 4);

    append_bits(&stream, text_len, 8);

    for (int i = 0; i < text_len; i++) {
        append_bits(&stream, (unsigned char)text[i], 8);
    }

    append_bits(&stream, 0x00, 4);

    return stream;
}
