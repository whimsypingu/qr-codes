/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/
#include <stdlib.h>
#include <math.h>

#include "constants.h"
#include "encode.h"
#include "target.h"
#include "canvas.h"

#include "stb_image_write.h"

#define QUIET_ZONE_PADDING 4


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static int translate(const QR *qr, int r, int c);

static void position_square(QR *qr, int start_row, int start_col);
static void set_position_squares(QR *qr);
static void alignment_square(QR *qr, Target *target, int start_row, int start_col, bool demolish);
static void set_alignment_squares(QR *qr, Target *target);

static void set_timing_strips(QR *qr);
static void reserve_format_strips(QR *qr);
static void reserve_version_areas(QR *qr);

static void apply_mask(QR *qr, uint8_t pattern_id);
static uint8_t calculate_best_mask(QR *qr, Target *target, const RS_Block_Info *info);

static void fill_format(QR *qr, Bitstream *stream);
static void fill_version(QR *qr, Bitstream *stream);

static void placement_mapping(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks);
static ByteEvaluation* evaluate(QR *qr, Target *target, const RS_Block_Info *info, int *fixable_score);

static void optimize(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks, const ByteEvaluation *list);
static void demolish(QR *qr, Target *target, const RS_Block_Info *info, const ByteEvaluation *list);

/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

/**
 * @brief Generates a QR.
 * @param version   Version number
 * @param ec_level  Error correction level
 * @param text      Pointer to text to encode
 * @retval Pointer to generated QR
 */
QR* generate_qr(const int version, const char ec_level, const char *text, Target *target) {
    QR *qr = malloc(sizeof(QR));
    if (!qr) return NULL;

    //metadata and internal allocations
    qr->version = version;

    int size = 21 + (version - 1) * 4;
    qr->size = size;
    
    qr->canvas = calloc(size * size, sizeof(uint8_t));
    qr->reserved = calloc(size * size, sizeof(bool));
    qr->map = calloc(size * size, sizeof(BitOrigin));

    //build out initial functional elements
    set_position_squares(qr);
    set_alignment_squares(qr, target);

    set_timing_strips(qr);
    reserve_format_strips(qr); //reserve areas for now, no placement
    reserve_version_areas(qr);

    //initial encoding and processing
    const RS_Block_Info *info = get_block_info(version, ec_level);
    RS_Block *blocks = make_blocks(info, text);
    compute_parity(info, blocks);

    //place pixels on internal canvas
    placement_mapping(qr, target, info, blocks);

    //mask
    uint8_t best_mask_id = calculate_best_mask(qr, target, info);
    apply_mask(qr, best_mask_id);

    //format strips
    Bitstream format_stream = encode_format(ec_level, best_mask_id);
    fill_format(qr, &format_stream);

    //version areas
    Bitstream version_stream = encode_version(version);
    fill_version(qr, &version_stream);

    //bit flips to data bytes
    ByteEvaluation *optimize_list = evaluate(qr, target, info, NULL);
    optimize(qr, target, info, blocks, optimize_list);
    free(optimize_list);

    //re-calculate parity and overwrite canvas
    compute_parity(info, blocks);
    placement_mapping(qr, target, info, blocks);
    apply_mask(qr, best_mask_id);

    //re-evaluate output and perform limited canvas byte demolition
    ByteEvaluation *demolish_list = evaluate(qr, target, info, NULL);
    demolish(qr, target, info, demolish_list);
    free(demolish_list);

    free(blocks);

    return qr;
}

/**
 * @brief Frees memory.
 * @param qr Pointer to QR
 * @retval None
 */
void free_qr(QR *qr) {
    if (qr) {
        free(qr->canvas);
        free(qr->reserved);
        free(qr->map);
        free(qr);
    }
}

/**
 * @brief Print canvas matrix.
 * @param qr    Pointer to QR
 * @retval None
 */
void print_canvas(const QR *qr, Target *target) {

    int test_r = 30;
    int test_c = 40; //36;
    
    //top quiet zone
    for (int i = 0; i < QUIET_ZONE_PADDING; i++) {
        for (int j = 0; j < qr->size + (2 * QUIET_ZONE_PADDING); j++) {
            printf("██");
        }
        printf("\n");
    }

    for (int r = 0; r < qr->size; r++) {
        //left quiet zone
        for (int i = 0; i < QUIET_ZONE_PADDING; i++) {
            printf("██");
        }

        //canvas
        for (int c = 0; c < qr->size; c++) {
            uint8_t pixel = qr->canvas[translate(qr, r, c)];
            // bool res = qr->reserved[translate(qr, r, c)];

            uint8_t expected_pixel = get_target(target, r, c);
            uint8_t score = get_score(target, r, c);

            printf(pixel == WHITE ? "██" : "  ");
            // printf(!res ? "XY" : "  ");

            // //debug
            // if ((r == test_r && c == test_c)) {
            //     printf("%02x", score);
            // } else if (qr->map[translate(qr, r, c)].block_index == qr->map[translate(qr, test_r, test_c)].block_index
            //     && qr->map[translate(qr, r, c)].byte_index == qr->map[translate(qr, test_r, test_c)].byte_index
            //     && qr->map[translate(qr, r, c)].is_data == qr->map[translate(qr, test_r, test_c)].is_data
            // ) {
            //     printf("XX");
            // } else {
            //     printf(pixel == WHITE ? "██" : "  ");
            // }

            // //debug
            // if (pixel != expected_pixel && !is_reserved(qr, r, c)) {
            //     // printf("%02x", score);
            //     // printf("%02x", expected_pixel);
            //     printf(pixel == WHITE ? "██" : "  ");
            //     // printf(expected_pixel == WHITE ? "██" : "  ");
            // } else {
            //     printf(pixel == WHITE ? "██" : "  ");
            // }
        }

        //right quiet zone
        for (int i = 0; i < QUIET_ZONE_PADDING; i++) {
            printf("██");
        }
        printf("\n");
    }

    //bottom quiet zone
    for (int i = 0; i < QUIET_ZONE_PADDING; i++) {
        for (int j = 0; j < qr->size + (2 * QUIET_ZONE_PADDING); j++) {
            printf("██");
        }
        printf("\n");
    }


    // //debug
    // BitOrigin origin = qr->map[translate(qr, test_r, test_c)];
    // printf("[r:%2d, c:%2d] Val: %d | Block: %d | Type: %s | ByteIdx: %3d | BitOff: %d\n",
    //    test_r, test_c, 
    //    origin.value, 
    //    origin.block_index, 
    //    origin.is_data ? (origin.is_message ? "Msg " : "Data") : "EC  ", 
    //    origin.byte_index, 
    //    origin.bit_offset
    // );
}

/**
 * @brief Output to a PNG file.
 */
void export_png(const QR *qr, const char *output_filename, int output_target_size) {
    int pixel_size = output_target_size / (qr->size + (4 * 2)); //for consistency named pixel_size and not module_size

    //for visibility limit to a minimum of 4 pixels per qr module
    if (pixel_size < 4) {
        pixel_size = 4;
    }

    int padding_size = 4 * pixel_size; //the size of padding on one side
    int final_size = (qr->size * pixel_size) + (2 * padding_size);

    uint8_t *image_buffer = malloc(final_size * final_size);

    for (int r = 0; r < final_size; r++) {
        for (int c = 0; c < final_size; c++) {
            int image_index = r * final_size + c;

            if (r < padding_size || r >= final_size - padding_size || c < padding_size || c >= final_size - padding_size) {
                image_buffer[image_index] = 0xFF; //white padding
            } else {
                int canvas_r = (r - padding_size) / pixel_size; //map back to the canvas and get the original pixel's color
                int canvas_c = (c - padding_size) / pixel_size;

                if (qr->canvas[translate(qr, canvas_r, canvas_c)] == BLACK) {
                    image_buffer[image_index] = 0x00;
                } else {
                    image_buffer[image_index] = 0xFF;
                }
            }
        }
    }

    stbi_write_png(output_filename, final_size, final_size, 1, image_buffer, final_size);

    free(image_buffer);
}
    




    



/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

/**
 * @brief Calculate the flattened index given a row and column.
 */
static int translate(const QR *qr, int r, int c) {
    if (r < 0 || r >= qr->size || c < 0 || c >= qr->size) return 0;
    return (r * qr->size) + c;
}



//https://www.thonky.com/qr-code-tutorial/mask-patterns
static bool mask_condition_0(int r, int c) { return (r + c) % 2 == 0; }
static bool mask_condition_1(int r, int c) { return r % 2 == 0; }
static bool mask_condition_2(int r, int c) { return c % 3 == 0; }
static bool mask_condition_3(int r, int c) { return (r + c) % 3 == 0; }
static bool mask_condition_4(int r, int c) { return ((r / 2) + (c / 3)) % 2 == 0; }
static bool mask_condition_5(int r, int c) { return ((r * c) % 2) + ((r * c) % 3) == 0; }
static bool mask_condition_6(int r, int c) { return ( ((r * c) % 2) + ((r * c) % 3) ) % 2 == 0; }
static bool mask_condition_7(int r, int c) { return ( ((r + c) % 2) + ((r * c) % 3) ) % 2 == 0; }

static bool (* const MASK_COND[8])(int, int) = {
    mask_condition_0,
    mask_condition_1,
    mask_condition_2,
    mask_condition_3,
    mask_condition_4,
    mask_condition_5,
    mask_condition_6,
    mask_condition_7
};

/**
 * @brief Apply mask. Currently hard coded to mask 0b000
 * @param pattern_id    Mask pattern 3 bit ID (0-7)
 */
static void apply_mask(QR *qr, uint8_t pattern_id) {
    if (pattern_id < 0 || pattern_id > 7) return;

    bool (*should_flip)(int, int) = MASK_COND[pattern_id];
    if (!should_flip) return; //safety check but shouldn't hit

    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (!qr->reserved[translate(qr, r, c)] && should_flip(r, c)) {
                uint8_t flipped_pixel = qr->canvas[translate(qr, r, c)] ^ 0x01;
                qr->canvas[translate(qr, r, c)] = flipped_pixel;
            }
        }
    }
}

/**
 * @brief Calculate ID of best mask.
 * @retval Pattern ID of the best mask
 */
static uint8_t calculate_best_mask(QR *qr, Target *target, const RS_Block_Info *info) {
    uint8_t best_mask = 0;
    int best_score = 0;     //higher is better
    int current_score = 0;  //this iteration's score

    for (int pattern_id = 0; pattern_id < 8; pattern_id++) {
        apply_mask(qr, pattern_id);

        ByteEvaluation *list = evaluate(qr, target, info, &current_score);
        free(list);

        if (current_score > best_score) {
            best_score = current_score;
            best_mask = pattern_id;
        }

        apply_mask(qr, pattern_id); //undo the mask for the next round
    }

    return best_mask;
}


/**
 * @brief Rebuilds internal QR mapping and initially place all pixels based on RS_Block data
 * @param qr        QR object
 * @param target    Target object
 * @param info      Segmentation
 * @param blocks    Blocks
 * @retval None
 */
static void placement_mapping(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks) {
    int total_required_blocks = (info->g1_blocks + info->g2_blocks);
    int total_required_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_required_blocks * info->ec_codewords);

    BitOrigin *interleave_map = interleave_blocks(info, blocks);

    //track
    int map_index = 0;

    //snake placement logic
    bool moving_up = true;
    for (int col = qr->size - 1; col > 0; col -= 2) {

        //skip 7th column due to vertical timing strip
        if (col == 6) {
            col--;
        }

        int row_start = moving_up ? (qr->size - 1) : 0;
        int row_end = moving_up ? -1 : qr->size;
        int row_step = moving_up ? -1 : 1;

        for (int r = row_start; r != row_end; r += row_step) {
            for (int i = 0; i <= 1; i++) {
                int c = col - i;

                if (!qr->reserved[translate(qr, r, c)]) {

                    //we've landed at the next available pixel spot at this point
                    // BitOrigin origin = interleave_map[map_index++];

                    //debug
                    BitOrigin origin = interleave_map[map_index];
                    if (origin.block_index >= total_required_blocks) {
                        printf("Struct Metadata -> row: %d, column: %d, map_index: %d, block_index: %d, is_data: %s, byte_index: %d, bit_offset: %d\n", 
                                r,
                                c,
                                map_index,
                                origin.block_index, 
                                origin.is_data ? "TRUE" : "FALSE", 
                                origin.byte_index,
                                origin.bit_offset);
                    }
                    if (map_index >= total_required_bytes * 8) {
                        qr->canvas[translate(qr, r, c)] = BLACK;
                        qr->reserved[translate(qr, r, c)] = true;
                    } else {

                    qr->canvas[translate(qr, r, c)] = interleave_map[map_index].value;
                    qr->map[translate(qr, r, c)] = interleave_map[map_index];

                    }
                    map_index++;
                }
            }
        }

        moving_up = !moving_up;
    }

    free(interleave_map);
}

/**
 * @brief Translate a given block index, data or ec, and byte index with corresponding Block segmentation information, produce a unique integer
 */
static int translate_byte_id(int block_index, bool is_data, int byte_index, const RS_Block_Info *info) {
    if (!is_data) {
        return (block_index * info->ec_codewords) + byte_index; //ec bytes
    }

    //pre-calculate some offset helper numbers
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int ec_offset = (total_blocks * info->ec_codewords);

    if (block_index < info->g1_blocks) {
        return ec_offset + (block_index * info->g1_data_bytes) + byte_index; //data bytes from group 1
    } else {
        int g1_data_offset = (info->g1_blocks * info->g1_data_bytes);
        return ec_offset + g1_data_offset + ((block_index - info->g1_blocks) * info->g2_data_bytes) + byte_index; //data bytes from group 2
    }
}

/**
 * @brief Compare total score of a ByteEvaluation for sorting. Negative values when second argument is less than first argument
 */
static int compare_by_total_score(const void *a, const void *b) {
    const ByteEvaluation *byteA = (const ByteEvaluation*)a;
    const ByteEvaluation *byteB = (const ByteEvaluation*)b;
    return (byteB->total_score - byteA->total_score);
}

/**
 * @brief Evaluate the effectiveness of a current QR canvas based on a Target and Block segmentation information.
 * @param qr        QR object
 * @param target    Target object
 * @param info      Block segmentation metadata
 * @retval List of ByteEvaluations for the current QR canvas state
 */
static ByteEvaluation* evaluate(QR *qr, Target *target, const RS_Block_Info *info, int *fixable_score) {
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int total_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_blocks * info->ec_codewords);

    ByteEvaluation *list = calloc(total_bytes, sizeof(ByteEvaluation));

    //loop through the qr canvas and build out the output list of ByteEvaluations
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (qr->reserved[translate(qr, r, c)]) continue;

            BitOrigin origin = qr->map[translate(qr, r, c)];
            int byte_id = translate_byte_id(origin.block_index, origin.is_data, origin.byte_index, info);

            // //debug
            // printf("BitOrigin -> row: %d, column: %d, block_index: %d, is_data: %s, byte_index: %d, bit_offset: %d\n", 
            //         r,
            //         c,
            //         origin.block_index, 
            //         origin.is_data ? "TRUE" : "FALSE", 
            //         origin.byte_index,
            //         origin.bit_offset);

            // SAFETY GUARDRAIL 1
            if (byte_id < 0 || byte_id >= total_bytes) {
                printf("❌ CRITICAL: byte_id (%d) out of bounds of list (total_bytes: %d) at row %d, col %d!\n", byte_id, total_bytes, r, c);
                printf("🕵️‍♂️ Struct Metadata -> block_index: %d, is_data: %s, byte_index: %d, bit_offset: %d\n", 
                        origin.block_index, 
                        origin.is_data ? "TRUE" : "FALSE", 
                        origin.byte_index,
                        origin.bit_offset);

                print_canvas(qr, target);
                exit(1);
            }
            
            ByteEvaluation *entry = &list[byte_id];

            entry->block_index = origin.block_index; //overwrite some stuff but it's all the same for the same byte anyway
            entry->is_data = origin.is_data;
            entry->is_message = origin.is_message;
            entry->byte_index = origin.byte_index;
            entry->safe_demolish = false; //this will change later

            if (qr->canvas[translate(qr, r, c)] != get_target(target, r, c)) {
                entry->mask |= (1 << origin.bit_offset);
                entry->flip_count++;
                entry->total_score += get_score(target, r, c);
            }
        }
    }

    //tracking variables
    int flip_distribution[9] = {0}; //distribution of flips per byte (0 to 8 flips possible)
    int total_flips = 0;            //total number of flips across all bytes
    int total_score = 0;            //total score of across all bytes

    int max_group_budget = (info->ec_codewords / 2) - 1;                //number of bytes we can demolish safely per group
    int *damage_by_group = calloc(total_blocks, sizeof(int));           //running total of number of damaged bytes in a group
    int *score_by_group = calloc(total_blocks, sizeof(int));            //running sum of score of tracked damaged bytes in a group
    double *intensity_by_group = calloc(total_blocks, sizeof(double));  //running sum of intensity
    int fixable_score_accumulator = 0;                                  //running sum of score of fixable damaged bytes

    qsort(list, total_bytes, sizeof(ByteEvaluation), compare_by_total_score);

    //loop
    for (int i = 0; i < total_bytes; i++) {
        int b = list[i].block_index;
        
        // SAFETY GUARDRAIL 2
        if (b < 0 || b >= total_blocks) {
            printf("❌ CRITICAL: block index b (%d) out of bounds of damage_by_group (total_blocks: %d) at list index %d!\n", b, total_blocks, i);
            exit(1);
        }

        char *type = list[i].is_data ? "Data" : "EC  ";

        int flips = list[i].flip_count;
        int score = list[i].total_score;
        double intensity = (flips > 0) ? ((double)score / flips) : 0.0;
        
        // //debug
        // printf("%2d | Block %2d | %s Byte %3d | Mask: 0x%02x | Flips: %3d | Score: %3d\n", i, b, type, list[i].byte_index, list[i].mask, flips, score);

        flip_distribution[flips]++; 
        total_flips += flips;
        total_score += score;

        //until we reach the maximum limit of how many bytes within each group we can demolish safely
        if (damage_by_group[b] < max_group_budget) {
            damage_by_group[b]++;
            score_by_group[b] += score;
            intensity_by_group[b] += intensity;
            list[i].safe_demolish = true; //stage this high priority byte for destruction
            fixable_score_accumulator += score;
        }
    }

    // //debug
    // //printout the master visual report
    // printf("\n==================================================\n");
    // printf("         EVALUATION REPORT RESULTS                \n");
    // printf("==================================================\n");
    // printf(" Flips Required | Number of Bytes | Graphical Density \n");
    // printf("--------------------------------------------------\n");
    // for (int n = 0; n <= 8; n++) {
    //     printf("    %d Flips     |      %3d        | ", n, flip_distribution[n]);
        
    //     //bar chart
    //     int bar_length = flip_distribution[n] / 2; // Scale as needed for your console width
    //     if (flip_distribution[n] > 0 && bar_length == 0) bar_length = 1; // Minimum visibility anchor
    //     for (int b = 0; b < bar_length && b < 30; b++) {
    //         printf("█");
    //     }
    //     printf("\n");
    // }
    
    // printf("--------------------------------------------------\n");
    // printf(" Group Index   |    Score    | Average Intensity / Bit \n");
    // printf("--------------------------------------------------\n");
    // for (int n = 0; n < total_blocks; n++) {
    //     intensity_by_group[n] = (double)intensity_by_group[n] / max_group_budget;
    //     printf("    Group %d    |    %5d    |    %6.1f    |\n", n, score_by_group[n], intensity_by_group[n]);
    // }

    // printf("--------------------------------------------------\n");
    // printf("             OVERALL QUALITY METRICS              \n");
    // printf("--------------------------------------------------\n");
    // printf("TOTAL BIT FLIPS REQUIRED: %d\n", total_flips);
    // printf("TOTAL FIXABLE SCORE: %d\n", fixable_score_accumulator);
    // printf("TOTAL PENALTY SCORE: %d\n", total_score);
    // printf("==================================================\n\n");    

    free(damage_by_group);
    free(score_by_group);
    free(intensity_by_group);

    if (fixable_score != NULL) {
        *fixable_score = fixable_score_accumulator;
    }
    
    return list;
}


/**
 * @brief Optimize the QR canvas by fixing data bytes of the blocks in-place. Requires re-calculating parity bytes within blocks afterwards.
 */
static void optimize(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks, const ByteEvaluation *list) {
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int total_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_blocks * info->ec_codewords);

    //consider adding dynamically determine a threshold score for which bytes to prioritize to prevent over-adjustment on non-related pixels?

    for (int i = 0; i < total_bytes; i++) {
        ByteEvaluation eval = list[i];

        if (eval.is_data && !eval.is_message && eval.total_score > 0) {
            blocks[eval.block_index].data[eval.byte_index] ^= eval.mask;
        }
    }
}


/**
 * @brief Optimize the QR canvas by demolishing and overwriting bytes.
 */
static void demolish(QR *qr, Target *target, const RS_Block_Info *info, const ByteEvaluation *list) {
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int total_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_blocks * info->ec_codewords);

    bool *demolish_authorized = calloc(total_bytes, sizeof(bool));

    for (int i = 0; i < total_bytes; i++) {
        ByteEvaluation eval = list[i];

        if (eval.safe_demolish) {
            int byte_id = translate_byte_id(eval.block_index, eval.is_data, eval.byte_index, info);
            demolish_authorized[byte_id] = true;
        }
    }

    int actual_bits_flipped = 0;
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (qr->reserved[translate(qr, r, c)]) continue;

            BitOrigin origin = qr->map[translate(qr, r, c)];
            int byte_id = translate_byte_id(origin.block_index, origin.is_data, origin.byte_index, info);

            if (demolish_authorized[byte_id] && qr->canvas[translate(qr, r, c)] != get_target(target, r, c)) {
                qr->canvas[translate(qr, r, c)] = get_target(target, r, c);
                actual_bits_flipped++;
            }
        }
    }

    free(demolish_authorized);

    // //debug
    // printf("[SOLVER DIAGNOSTIC] Optimization sweep complete. Flipped %d bits into alignment.\n", actual_bits_flipped);
}



/*====================================================
* PRIVATE SIMPLE DRAWING FUNCTIONS
*====================================================*/

/**
 * @brief Puts a 7x7 position square using the top left corner as the starting point. Includes 9x9 padding space. Marks reserved.
 */
static void position_square(QR *qr, int start_row, int start_col) {
    for (int r = -1; r <= 7; r++) {
        for (int c = -1; c <= 7; c++) {

            int target_row = start_row + r;
            int target_col = start_col + c;

            if (target_row < 0 || target_row >= qr->size || target_col < 0 || target_col >= qr->size) {
                continue;
            }

            if (((r == 0 || r == 6 || c == 0 || c == 6) && (r != -1 && r != 7 && c != -1 && c != 7)) || (r >= 2 && r <= 4 && c >=2 && c <= 4)) {
                qr->canvas[translate(qr, target_row, target_col)] = BLACK;
            }
            qr->reserved[translate(qr, target_row, target_col)] = true;
        }
    }
}

/**
 * @brief Sets all 3 position squares in the appropriate positions.
 */
static void set_position_squares(QR *qr) {
    position_square(qr, 0, 0);              //top left
    position_square(qr, 0, qr->size - 7);   //top right
    position_square(qr, qr->size - 7, 0);   //bottom left
}

/**
 * @brief Puts a 5x5 alignment square using the center pixel as the starting point. Checks for reservation collision. Marks reserved.
 */
static void alignment_square(QR *qr, Target *target, int start_row, int start_col, bool demolish) {
    //reserved check
    for (int r = -2; r <= 2; r++) {
        for (int c = -2; c <= 2; c++) {
            int pixel_row = start_row + r;
            int pixel_col = start_col + c;

            if (qr->reserved[translate(qr, pixel_row, pixel_col)]) {
                return;
            }
        }
    }

    //put the square down in the center
    for (int r = -2; r < 3; r++) {
        for (int c = -2; c < 3; c++) {

            int pixel_row = start_row + r;
            int pixel_col = start_col + c;

            if (demolish) {
                qr->canvas[translate(qr, pixel_row, pixel_col)] = get_target(target, pixel_row, pixel_col);
            } else {
                if (r == -2 || r == 2 || c == -2 || c == 2 || (r == 0 && c == 0)) {
                    qr->canvas[translate(qr, pixel_row, pixel_col)] = BLACK;
                } else {
                    qr->canvas[translate(qr, pixel_row, pixel_col)] = WHITE;
                }
            }
            qr->reserved[translate(qr, pixel_row, pixel_col)] = true;
        }
    }
}

/**
 * @brief Places all alignment squares based on QR version.
 */
static void set_alignment_squares(QR *qr, Target *target) {
    //https://dev.to/maxart2501/let-s-develop-a-qr-code-generator-part-viii-different-sizes-1e0e
    if (qr->version == 1) {
        return;
    }

    int n = (qr->version / 7) + 2;
    int tracks[7]; //maximum 7 tracks for largest version 40

    tracks[0] = 6;
    tracks[n - 1] = qr->size - 7;

    //more than 2 tracks
    //https://www.thonky.com/qr-code-tutorial/alignment-pattern-locations
    if (n > 2) {
        int diff = tracks[n - 1] - tracks[0];
        double quotient = (double)diff / (n - 1);

        int step = (int)round(quotient); //round instead of ceil because version 32 (and possibly more) tracks are calculated incorrectly with ceil
        if (step % 2 == 1) {
            step++;
        }

        for (int i = n - 2; i > 0; i--) {
            tracks[i] = tracks[n - 1] - (n - 1 - i) * step;
        }
    }

    //place alignment square
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            int row = tracks[r];
            int col = tracks[c];

            bool demolish = true; //!(r == n - 1 && c == n - 1); //demolish all that are not the bottom right square

            alignment_square(qr, target, row, col, demolish);
        }
    }
}

/**
 * @brief Draws timing strips. Marks reserved.
 */
static void set_timing_strips(QR *qr) {
    for (int i = 8; i < qr->size - 8; i++) {
        if (i % 2 == 0) {
            qr->canvas[translate(qr, i, 6)] = BLACK;
            qr->canvas[translate(qr, 6, i)] = BLACK;
        }
        qr->reserved[translate(qr, i, 6)] = true;
        qr->reserved[translate(qr, 6, i)] = true;
    }
}

/**
 * @brief Reserves format strips.
 */
static void reserve_format_strips(QR *qr) {
    for (int i = 0; i <= 8; i++) {
        qr->reserved[translate(qr, 8, i)] = true; //top left format areas
        qr->reserved[translate(qr, i, 8)] = true;
    }

    for (int i = qr->size - 8; i < qr->size; i++) {
        qr->reserved[translate(qr, 8, i)] = true; //top right format area
        qr->reserved[translate(qr, i, 8)] = true; //bottom left format area
    }
}

/**
 * @brief Reserves version areas if applicable.
 */
static void reserve_version_areas(QR *qr) {
    if (qr->version < 7) {
        return;
    }

    for (int r = 0; r < 6; r++) {
        for (int c = qr->size - 11; c < qr->size - 8; c++) {
            qr->reserved[translate(qr, r, c)] = true; //top right block
            qr->reserved[translate(qr, c, r)] = true; //bottom left block
        }
    }
}

/**
 * @brief Fill in the format strips.
 */
static void fill_format(QR *qr, Bitstream *stream) {
    int r = qr->size - 1;
    int c = 0;
    for (int i = 0; i < stream->bit_count; i++) {
        qr->canvas[translate(qr, r, 8)] = read_bit(stream, i);
        qr->canvas[translate(qr, 8, c)] = read_bit(stream, i);

        //row for the vertical strip in the 9th column
        if (r == qr->size - 7) {
            r = 8;
        } else if (r == 7) {
            r = 5;
        } else {
            r--;
        }

        //column for the horizontal strip in the 9th row
        if (c == 5) {
            c = 7;
        } else if (c == 7) {
            c = qr->size - 8;
        } else {
            c++;
        }
    }
    qr->canvas[translate(qr, qr->size - 8, 8)] = BLACK; //the dark module
}

/**
 * @brief Fill in the version areas.
 */
static void fill_version(QR *qr, Bitstream *stream) {
    if (qr->version < 7) return;

    int bit_index = 0;
    for (int c = 0; c < 6; c++) {
        for (int r = 0; r < 3; r++) {
            int target_row = qr->size - 9 - r;
            int target_col = 5 - c;

            qr->canvas[translate(qr, target_row, target_col)] = read_bit(stream, bit_index);
            qr->canvas[translate(qr, target_col, target_row)] = read_bit(stream, bit_index);

            bit_index++;
        }
    }
}
