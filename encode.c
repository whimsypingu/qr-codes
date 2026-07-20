/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/
#include "constants.h"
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
static RS_Block* partition_blocks(const Bitstream *stream, const RS_Block_Info *info, int message_byte_count);

static void init_gf_tables();
static uint8_t gf_mul(uint8_t a, uint8_t b);
static uint8_t* calculate_generator_polynomial(int ec_len);
static void generate_block_ec(RS_Block *block, uint8_t *g);

static inline int max_int(int a, int b);

static uint32_t bch(uint32_t data, uint32_t g, int num_data_bits, int num_ec_bits);


/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

// /**
//  * @brief Encodes text into a QR ready Bitstream using byte-encoding.
//  * @param version   Version number
//  * @param text      Text to encode
//  * @retval Bitstream of bits ready for processing.
//  */
// Bitstream encode_meat(const int version, const char *text) {
//     Bitstream stream = { .bit_count = 0, .data = {0} };

//     //byte encoding mode
//     append_bits(&stream, 0x04, 4);

//     //text length information
//     //https://www.thonky.com/qr-code-tutorial/data-encoding
//     int text_len = strlen(text);
//     if (version <= 9) {
//         append_bits(&stream, text_len, 8);
//     } else {
//         append_bits(&stream, text_len, 16);
//     }

//     //each character
//     for (int i = 0; i < text_len; i++) {
//         append_bits(&stream, (unsigned char)text[i], 8);
//     }

//     //terminator
//     append_bits(&stream, 0x00, 4);

//     //calculate total capacity target
//     const RS_Block_Info *info = get_block_info(version, 'H');

//     int total_required_blocks = (info->g1_blocks + info->g2_blocks);
//     int total_required_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes);

//     int padding_bytes = 0; //even for 0xEC, odd for 0x11
//     while (stream.bit_count < total_required_bytes * 8) {
//         if (padding_bytes++ % 2 == 0) {
//             append_bits(&stream, 0xEC, 8);
//         } else {
//             append_bits(&stream, 0x11, 8);
//         }
//     }
    
//     //partition
//     RS_Block *blocks = partition_blocks(&stream, info);

//     //math
//     init_gf_tables();
//     uint8_t *g = calculate_generator_polynomial(blocks[0].ec_len);

//     for (int b = 0; b < total_required_blocks; b++) {
//         generate_block_ec(&blocks[b], g);
//     }

//     //reset stream and build interleaved data stream
//     clear_stream(&stream);

//     //round robin style bytes from the data blocks
//     for (int i = 0; i < max_int(info->g1_data_bytes, info->g2_data_bytes); i++) {
//         for (int b = 0; b < total_required_blocks; b++) {

//             if (i >= blocks[b].data_len) continue;

//             // append_bits(&stream, blocks[b].data[i], 8);

//             //debugging
//             if (i == 0 && b == 4) {
//                 append_bits(&stream, 0x00FE, 8);
//             } else {
//                 append_bits(&stream, blocks[b].data[i], 8);
//             }
//         }
//     }

//     //round robin style bytes from the error correction parts of the blocks
//     for (int i = 0; i < info->ec_codewords; i++) {
//         for (int b = 0; b < total_required_blocks; b++) {
//             // append_bits(&stream, blocks[b].ec[i], 8);

//             //debugging
//             if (blocks[b].ec[i] == 0x00ED) {
//                 append_bits(&stream, 0x00DC, 8);
//             }
//             else if (b == 4) {
//                 append_bits(&stream, 0x00ED, 8);
//             } else {
//                 append_bits(&stream, blocks[b].ec[i], 8);
//             }
//         }
//     }

//     //memory management
//     free(blocks);
//     free(g);

//     return stream;
// }


////////////////////////////

/**
 * @brief Get the block info given version and error correction level.
 * @param version       Version number
 * @param ec_level      Error correction level
 * @retval Info about the blocks for this version and ec level
 */
const RS_Block_Info* get_block_info(int version, char ec_level) {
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
 * @brief Encodes text into an array of blocks. Does not do error correction processing.
 * @param info      Block info
 * @param text      Text to encode
 * @retval Processed blocks.
 */
RS_Block* make_blocks(const RS_Block_Info *info, const char *text) {
    Bitstream stream = { .bit_count = 0, .data = {0} };

    //byte encoding mode
    append_bits(&stream, 0x04, 4);

    //text length information
    //https://www.thonky.com/qr-code-tutorial/data-encoding
    int text_len = strlen(text);
    if (info->version <= 9) {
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
    int message_byte_count = stream.bit_count / 8;

    //calculate total capacity target for the message
    int total_required_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes);

    int padding_bytes = 0; //even for 0xEC, odd for 0x11
    while (stream.bit_count < total_required_bytes * 8) {
        if (padding_bytes++ % 2 == 0) {
            append_bits(&stream, 0xEC, 8);
        } else {
            append_bits(&stream, 0x11, 8);
        }
    }
    
    //partition
    RS_Block *blocks = partition_blocks(&stream, info, message_byte_count);

    return blocks;
}

/**
 * @brief Error correct bytes are calculated and put in-place.
 * @param info      Block info
 * @param blocks    Array of blocks
 * @retval None
 */
void process_blocks(const RS_Block_Info *info, RS_Block *blocks) {
    //calculate total capacity target
    int total_required_blocks = (info->g1_blocks + info->g2_blocks);

    //math
    init_gf_tables();
    uint8_t *g = calculate_generator_polynomial(blocks[0].ec_len);

    for (int b = 0; b < total_required_blocks; b++) {
        generate_block_ec(&blocks[b], g);
    }

    free(g);
}

/**
 * @brief Interleaves data from blocks into a Bitstream.
 * @param version   Version number
 * @param blocks    Array of blocks
 * @retval Bitstream of bits ready for processing.
 */
BitOrigin* interleave_blocks(const RS_Block_Info *info, RS_Block *blocks) {
    int total_required_blocks = (info->g1_blocks + info->g2_blocks);
    int total_required_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_required_blocks * info->ec_codewords);

    BitOrigin *map = malloc(total_required_bytes * 8 * sizeof(BitOrigin));
    int map_index = 0;

    //round robin style bytes from the data blocks
    for (int i = 0; i < max_int(info->g1_data_bytes, info->g2_data_bytes); i++) {
        for (int b = 0; b < total_required_blocks; b++) {

            if (i >= blocks[b].data_len) continue; //end of block check

            //process the byte bit by bit, MSB to LSB
            for (int bit = 0; bit < 8; bit++) {
                uint8_t bit_val = (blocks[b].data[i] >> (7 - bit)) & 0x01;
                
                map[map_index] = (BitOrigin){
                    .value = bit_val,
                    .block_index = b,
                    .is_data = true,
                    .is_message = (i < blocks[b].message_len),
                    .byte_index = i,
                    .bit_offset = (7 - bit)
                };
                map_index++;
            }
        }
    }

    //round robin style bytes from the error correction parts of the blocks
    for (int i = 0; i < info->ec_codewords; i++) {
        for (int b = 0; b < total_required_blocks; b++) {

            //process the byte bit by bit, MSB to LSB
            for (int bit = 0; bit < 8; bit++) {
                uint8_t bit_val = (blocks[b].ec[i] >> (7 - bit)) & 0x01;
                
                map[map_index] = (BitOrigin){
                    .value = bit_val,
                    .block_index = b,
                    .is_data = false,
                    .is_message = (i < blocks[b].message_len),
                    .byte_index = i,
                    .bit_offset = (7 - bit)
                };
                map_index++;
            }
        }
    }

    return map; //free this outside
}



/**
 * @brief Produces a Bitstream of 15 bits for the format data.
 * @param ec_level      2 bits representing the error correction
 * @param mask_pattern  3 bits representing the mask pattern
 * @retval Stream of 15 bits
 */
Bitstream encode_format(uint8_t ec_level, uint8_t mask_pattern) {
    //2 bits for ec level and 3 for mask number
    uint32_t data = (ec_level << 3) | (mask_pattern & 0x07);

    //https://www.thonky.com/qr-code-tutorial/format-version-information
    uint32_t raw_format = bch(data, 0x537, 5, 10); //generator polynomial is 0101 0011 0111

    uint32_t masked = raw_format ^ 0x5412; //XOR mask with format specific mask 0101 0100 0001 0010

    Bitstream stream = { .bit_count = 0, .data = {0} };
    append_bits(&stream, masked, 15); //push the 15 bits onto the stream

    return stream;
}

/**
 * @brief Produces a Bitstream of 18 bits for the version information.
 * @param version       6 bits representing the version
 * @retval Stream of 18 bits
 */
Bitstream encode_version(uint8_t version) {
    //https://www.thonky.com/qr-code-tutorial/format-version-information
    uint32_t raw_version = bch(version, 0x1F25, 6, 12); //generator polynomial is 0001 1111 0010 0101

    Bitstream stream = { .bit_count = 0, .data = {0} };
    append_bits(&stream, raw_version, 18);

    return stream;
}

/**
 * @brief Clear and reset a Bitstream.
 * @param stream    Bitstream to clear
 * @retval None
 */
void clear_stream(Bitstream *stream) {
    memset(stream, 0, sizeof(Bitstream));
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
 * @brief Partitions a flat bitstream into structured blocks.
 * @param stream    Fully padded bitstream
 * @param info      Lookup table details for version and level
 * @retval Array of RS_Blocks. Must call free() on the returned pointer
 */
static RS_Block* partition_blocks(const Bitstream *stream, const RS_Block_Info *info, int message_byte_count) {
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

            //track number of message bytes
            if (stream_byte_index < message_byte_count) {
                blocks[block_index].message_len++;
            }

            blocks[block_index].data[j] = stream->data[stream_byte_index++];
        }
        block_index++;
    }

    //group 2
    for (int i = 0; i < info->g2_blocks; i++) {
        blocks[block_index].data_len = info->g2_data_bytes;
        blocks[block_index].ec_len = info->ec_codewords;

        for (int j = 0; j < info->g2_data_bytes; j++) {

            //track number of message bytes
            if (stream_byte_index < message_byte_count) {
                blocks[block_index].message_len++;
            }
            
            blocks[block_index].data[j] = stream->data[stream_byte_index++];
        }
        block_index++;
    }

    return blocks;
}


/**
 * @brief Build log and antilog tables for GF(2^8)
 * @retval None
 */
void init_gf_tables() {
    //https://www.thonky.com/qr-code-tutorial/log-antilog-table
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


/**
 * @brief Multiply in the Galois field
 * @param a Operand
 * @param b Operand
 * @retval Wizard trickery
 */
static uint8_t gf_mul(uint8_t a, uint8_t b) {
    //https://www.thonky.com/qr-code-tutorial/error-correction-coding#step-1-break-data-codewords-into-blocks-if-necessary (ctrl f 'modulo 255')
    if (a == 0 || b == 0) return 0;
    return GF_EXP[(GF_LOG[a] + GF_LOG[b]) % 255]; //confusing math but basically the log rule (e^a + e^b = e^(a + b)) with some extra mappings
}


/**
 * @brief Calculate the generator polynomial.
 * @param ec_len    Number of error correction codewords, which is also the target output polynomial degree
 * @retval Pointer to allocated array of size (ec_len + 1) containing coefficients from highest power to lowest power
 */
static uint8_t* calculate_generator_polynomial(int ec_len) {
    uint8_t* g = calloc(ec_len + 1, sizeof(uint8_t));

    g[0] = 1; //start with the first coefficient to 1 (1 * alpha^0) where alpha is 2
    
    for (int i = 0; i < ec_len; i++) {
        uint8_t binomial_constant = GF_EXP[i]; //this is like the constant part of the binomial we are combining into the generator (alpha^i)

        //do the shifting math on binomial multiplication -- pen and paper is helpful
        for (int j = i; j >= 0; j--) {
            uint8_t term_constant = gf_mul(g[j], binomial_constant); //constant * constant

            g[j + 1] ^= g[j]; // shift g[j] up one position and XOR it with the existing value
            g[j] = term_constant; //put the multiplied constant into the g[j] position to be XORed in the next iteration if available
        }
    }

    //reverse array since we built from low power to high power left to right, and it is flipped. use pointer trick
    uint8_t *start = g;
    uint8_t *end = g + ec_len;

    while (start < end) {
        uint8_t temp = *start;
        *start = *end;
        *end = temp;

        start++;
        end--;
    }

    return g;
}


/**
 * @brief Generates and writes the Reed-Solomon error correction bytes directly into a block's internal ec buffer.
 * @param block Pointer to the RS_Block to process
 * @param g     Pointer to the generator polynomial array
 * @retval None
 */
static void generate_block_ec(RS_Block *block, uint8_t *g) {
    memset(block->ec, 0, block->ec_len); //should already be zeroed out but just in case because it is important here

    //sliding window of each division term as they get processed, similar to long division
    for (int i = 0; i < block->data_len; i++) {
        uint8_t feedback = block->data[i] ^ block->ec[0]; //what to multiply generator polynomial to cancel leading term 

        //shift everything left since we removed the highest degree term from the message polynomial
        for (int j = 0; j < block->ec_len - 1; j++) {
            block->ec[j] = block->ec[j + 1];
        }
        block->ec[block->ec_len - 1] = 0;

        //multiply generator polynomial by the elimination factor (feedback) and subtract (XOR) from running remainder
        if (feedback != 0) { //skip XOR 0 case
            for (int j = 0; j < block->ec_len; j++) {  
                block->ec[j] ^= gf_mul(feedback, g[j + 1]); //the j+1 is to skip the g[0] leading 1 term of the generator
            }
        }
    }
}


/**
 * @brief Safely return maximum of two ints
 */
static inline int max_int(int a, int b) {
    return (a > b) ? a : b;
}


/**
 * @brief Calculate BCH encoding
 * @param data  Data to be processed
 * @param g     Generator polynomial
 * @param num_data_bits     Bits in data
 * @param num_ec_bits       Bits to produce, also equal to bits in generator
 */
static uint32_t bch(uint32_t data, uint32_t g, int num_data_bits, int num_ec_bits) {
    uint32_t dividend = data << num_ec_bits; //shove left to make room for encoded bits

    //processing each digit from the MSB
    for (int i = num_data_bits - 1; i >= 0; i--) {
        int first_term = dividend >> (i + num_ec_bits);
        if (first_term & 1) {
            //shift the generator polynomial to line up with the first term and subtract (XOR in GF(2)) them
            //the number of bits in g should be equal to num_ec_bits otherwise it can't line them up
            dividend ^= (g << i); 
        }
    }

    return (data << num_ec_bits) | dividend;
}