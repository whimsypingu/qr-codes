#include "encode.h"

void append_bits(Bitstream *stream, uint32_t value, int num_bits) {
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

Bitstream encode(const int version, const char *text) {
    Bitstream stream = { .bit_count = 0, .data = {0} };

    int text_len = strlen(text);

    append_bits(&stream, 0x04, 4); //byte encoding mode

    if (version <= 9) {
        append_bits(&stream, text_len, 8); //length
    } else {
        append_bits(&stream, text_len, 16);
    }

    for (int i = 0; i < text_len; i++) {
        append_bits(&stream, (unsigned char)text[i], 8); //each character
    }

    append_bits(&stream, 0x00, 4);

    return stream;
}

uint8_t read_bit(const Bitstream *stream, int bit_index) {
    if (bit_index < 0 || bit_index >= stream->bit_count) {
        return 0;
    }

    int byte_index = bit_index / 8;
    int sub_bit_index = 7 - (bit_index % 8);

    return (stream->data[byte_index] >> sub_bit_index) & 1;
}


void print_bitstream(const Bitstream *stream) {
    int total_bytes = (stream->bit_count + 7) / 8;

    printf("--- Encoding Result ---\n");
    printf("Total bits:  %d bits\n", stream->bit_count);
    printf("Total bytes: %d bytes\n", total_bytes);

    printf("Binary representation:\n  ");
    for (int i = 0; i < total_bytes; i++) {
        for (int bit = 7; bit >= 0; bit--) {
            printf("%d", (stream->data[i] >> bit) & 1);
        }
        printf(" ");
    }
}