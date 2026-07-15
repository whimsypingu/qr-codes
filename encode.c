/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/
#include "encode.h"


/*----------------------------------------------------
* LOOKUP TABLES
*----------------------------------------------------*/

//https://www.thonky.com/qr-code-tutorial/error-correction-table
static const RS_Block_Info RS_BLOCK_TABLE[] = {
    { 4, 'H', 16, 4, 9, 0, 0 },
    { 7, 'H', 26, 4, 13, 1, 14 }
};


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static void append_bits(Bitstream *stream, uint32_t value, int num_bits);
static const RS_Block_Info* get_block_info(int version, char ec_level);


/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

/**
 * @brief Encodes text into a QR ready Bitstream using byte-encoding.
 * @param version   Version number
 * @param text      Text to encode
 * @retval Bitstream of bits ready for processing.
 */
Bitstream encode(const int version, const char *text) {
    Bitstream stream = { .bit_count = 0, .data = {0} };

    //byte encoding mode
    append_bits(&stream, 0x04, 4);

    //text length information
    //https://www.thonky.com/qr-code-tutorial/data-encoding
    int text_len = strlen(text);
    if (version <= 9) {
        append_bits(&stream, text_len, 8);
    } else {
        append_bits(&stream, text_len, 16);
    }

    //each character
    for (int i = 0; i < text_len; i++) {
        append_bits(&stream, (unsigned char)text[i], 8);
    }

    //terminator
    append_bits(&stream, 0x00, 4);

    //calculate total capacity target
    const RS_Block_Info *block_info = get_block_info(version, 'H');

    int total_required_bytes = (block_info->g1_blocks * block_info->g1_data_bytes) + (block_info->g2_blocks * block_info->g2_data_bytes);
    int padding_bytes = 0; //even for 0xEC, odd for 0x11
    while (stream.bit_count < total_required_bytes * 8) {
        if (padding_bytes++ % 2 == 0) {
            append_bits(&stream, 0xEC, 8);
        } else {
            append_bits(&stream, 0x11, 8);
        }
    }
    printf("%d padding bytes added\n", padding_bytes);

    return stream;
}

/**
 * @brief Reads a bit from the Bitstream.
 * @param stream    Bitstream to read from
 * @param bit_index Index of the bit
 * @retval Value of the bit as 0x01 or 0x00
 */
uint8_t read_bit(const Bitstream *stream, int bit_index) {
    if (bit_index < 0 || bit_index >= stream->bit_count) {
        return 0;
    }

    int byte_index = bit_index / 8;
    int sub_bit_index = 7 - (bit_index % 8);

    return (stream->data[byte_index] >> sub_bit_index) & 1;
}

/**
 * @brief Prints out contents of a Bitstream.
 * @param stream    Bitstream to print
 * @retval None
 */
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


/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

/**
 * @brief Appends bits to a Bitstream.
 */
static void append_bits(Bitstream *stream, uint32_t value, int num_bits) {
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

/**
 * @brief Get the block info given version and error correction level.
 */
static const RS_Block_Info* get_block_info(int version, char ec_level) {
    int table_len = sizeof(RS_BLOCK_TABLE) / sizeof(RS_BLOCK_TABLE[0]);

    for (int i = 0; i < table_len; i++) {
        if (RS_BLOCK_TABLE[i].version == version && RS_BLOCK_TABLE[i].ec_level == ec_level) {
            return &RS_BLOCK_TABLE[i];
        }
    }

    printf("Couldn't find block info for version %d and error correction level %c.\n", version, ec_level);
    return NULL; //incomplete table entries
}


