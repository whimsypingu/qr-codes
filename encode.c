/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/
#include "encode.h"
#include <stdlib.h>


/*----------------------------------------------------
* LOOKUP TABLES
*----------------------------------------------------*/

//https://www.thonky.com/qr-code-tutorial/error-correction-table
static const RS_Block_Info RS_BLOCK_TABLE[] = {
    { 4, 'H', 16, 4, 9, 0, 0 },
    { 7, 'H', 26, 4, 13, 1, 14 }
};

static uint8_t GF_EXP[256];
static uint8_t GF_LOG[256];


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static void append_bits(Bitstream *stream, uint32_t value, int num_bits);
static const RS_Block_Info* get_block_info(int version, char ec_level);
static RS_Block* partition_blocks(const Bitstream *stream, const RS_Block_Info *info);

static void generate_block_ec(RS_Block *block);

static void init_gf_tables();
static uint8_t gf_mul(uint8_t a, uint8_t b);
static uint8_t* calculate_generator_polynomial(int ec_len) {
    uint8_t* g = malloc((ec_len + 1) * sizeof(uint8_t));

    // memset(g, 0, sizeof())

    // for (int i = 0; i < ec_len; i++) {
    //     uint8_t alpha_power = GF_EXP[i];

    //     for (int j = i; j >= 0; j--) {
    //         uint8_t term2 = gf_mul(g[j], alpha_power);
    //     }
    // }
}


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
    const RS_Block_Info *info = get_block_info(version, 'H');

    int total_required_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes);
    int padding_bytes = 0; //even for 0xEC, odd for 0x11
    while (stream.bit_count < total_required_bytes * 8) {
        if (padding_bytes++ % 2 == 0) {
            append_bits(&stream, 0xEC, 8);
        } else {
            append_bits(&stream, 0x11, 8);
        }
    }
    
    //printf("%d padding bytes added\n", padding_bytes); //debug

    //partition
    RS_Block *blocks = partition_blocks(&stream, info);

    // for (int b = 0; b < 5; b++) { //debug
    //     printf("\n--- block %d (data size: %d, ec target size: %d) ---\n Data (Hex): ", b+1, blocks[b].data_len, blocks[b].ec_len);
    //     for (int i = 0; i < blocks[b].data_len; i++) {
    //         printf("%02X ", blocks[b].data[i]);
    //     }
    //     printf("\n");
    // }

    //math
    init_gf_tables();
    for (int i = 0; i < 256; i++) {
        printf("%d\t%d\t%d\t%d\n", i, GF_EXP[i], i, GF_LOG[i]);
    }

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

/**
 * @brief Partitions a flat bitstream into structured blocks.
 * @param stream    Fully padded bitstream
 * @param info      Lookup table details for version and level
 * @retval Array of RS_Blocks. Must call free() on the returned pointer
 */
static RS_Block* partition_blocks(const Bitstream *stream, const RS_Block_Info *info) {
    int total_blocks = info->g1_blocks + info->g2_blocks;
    
    //allocate output blocks
    RS_Block *blocks = (RS_Block*)malloc(total_blocks * sizeof(RS_Block));
    if (!blocks) {
        return NULL; //no memory
    }

    memset(blocks, 0, total_blocks * sizeof(RS_Block));

    //populate blocks
    int stream_byte_index = 0;
    int block_index = 0;

    //group 1
    for (int i = 0; i < info->g1_blocks; i++) {
        blocks[block_index].data_len = info->g1_data_bytes;
        blocks[block_index].ec_len = info->ec_codewords;

        for (int j = 0; j < info->g1_data_bytes; j++) {
            blocks[block_index].data[j] = stream->data[stream_byte_index++];
        }
        block_index++;
    }

    //group 2
    for (int i = 0; i < info->g2_blocks; i++) {
        blocks[block_index].data_len = info->g2_data_bytes;
        blocks[block_index].ec_len = info->ec_codewords;

        for (int j = 0; j < info->g2_data_bytes; j++) {
            blocks[block_index].data[j] = stream->data[stream_byte_index++];
        }
        block_index++;
    }

    return blocks;
}

/**
 * @brief Generates and writes the Reed-Solomon error correction bytes directly into a block's internal ec buffer.
 * @param block Pointer to the RS_Block to process
 * @retval None
 */
static void generate_block_ec(RS_Block *block) {

}


void init_gf_tables() {
    int val = 1;
    for (int i = 0; i < 255; i++) {
        GF_EXP[i] = val;
        GF_LOG[val] = i;

        val <<= 1; //shift one to multiply by 2
        if (val & 0x100) {
            val ^= 0x11D; //check for overflow past 8 bits and XOR with primitive polynomial 0b100011101
        }
    }

    GF_EXP[255] = GF_EXP[0]; //wrap around back to 1 but prevent overwriting GF_LOG[1] = 0 into GF_LOG[1] to 255 to keep math faster
    GF_LOG[0] = 0; //log 0 is undefined but set to 0
}



static uint8_t gf_mul(uint8_t a, uint8_t b) {
    if (a == 0 || b == 0) return 0;
    return GF_EXP[(GF_LOG[a] + GF_LOG[b]) % 255];
}
