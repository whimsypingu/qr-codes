/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/
#include <stdlib.h>
#include <math.h>

#include "constants.h"
#include "encode.h"
#include "target.h"
#include "canvas.h"

#define QUIET_ZONE_PADDING 4


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static int translate(const QR *qr, int r, int c);

static void position_square(QR *qr, int start_row, int start_col);
static void set_position_squares(QR *qr);
static void alignment_square(QR *qr, int start_row, int start_col);
static void set_alignment_squares(QR *qr);

static void set_timing_strips(QR *qr);
static void reserve_format_strips(QR *qr);
static void reserve_version_areas(QR *qr);

static void apply_mask(QR *qr, uint8_t pattern_id);
static uint8_t apply_best_mask(QR *qr, Target *target);

static void fill_format(QR *qr, Bitstream *stream);
static void fill_version(QR *qr, Bitstream *stream);

static void process_metadata(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks);
static ByteEvaluation* evaluate(QR *qr, Target *target, const RS_Block_Info *info);


/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

/**
 * @brief Generates a QR.
 * @param version   Version number
 * @param text      Pointer to text to encode
 * @retval Pointer to generated QR
 */
QR* generate_qr(const int version, const char *text, Target *target) {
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
    set_alignment_squares(qr);

    set_timing_strips(qr);
    reserve_format_strips(qr); //reserve areas for now, no placement
    reserve_version_areas(qr);

    //initial encoding and processing
    const RS_Block_Info *info = get_block_info(version, 'H'); //hard coded H

    RS_Block *blocks = make_blocks(info, text);
    process_blocks(info, blocks);


    process_metadata(qr, target, info, blocks);

    evaluate(qr, target, info);

    //mask
    uint8_t best_mask_id = apply_best_mask(qr, target);

    //format strips
    Bitstream stream = encode_format(0x02, best_mask_id); //hard coded H (0b10)
    fill_format(qr, &stream);

    //version areas
    if (version >= 7) {
        clear_stream(&stream);
        stream = encode_version(version);
        fill_version(qr, &stream);
    }
    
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

            uint8_t expected_pixel = get_target(target, r, c);
            uint8_t score = get_score(target, r, c);

            // printf(pixel == WHITE ? "██" : "  ");

            //debug
            if ((r == test_r && c == test_c)) {
                printf("%02x", score);
            } else if (qr->map[translate(qr, r, c)].block_index == qr->map[translate(qr, test_r, test_c)].block_index
                && qr->map[translate(qr, r, c)].byte_index == qr->map[translate(qr, test_r, test_c)].byte_index
                && qr->map[translate(qr, r, c)].is_data == qr->map[translate(qr, test_r, test_c)].is_data
            ) {
                printf("XX");
            } else {
                printf(pixel == WHITE ? "██" : "  ");
            }

            //debug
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


    //debug
    BitOrigin origin = qr->map[translate(qr, test_r, test_c)];
    printf("[r:%2d, c:%2d] Val: %d | Block: %d | Type: %s | ByteIdx: %3d | BitOff: %d\n",
       test_r, test_c, 
       origin.value, 
       origin.block_index, 
       origin.is_data ? (origin.is_message ? "Msg " : "Data") : "EC  ", 
       origin.byte_index, 
       origin.bit_offset
    );
}

/**
 * @brief Print reserved matrix.
 * @param qr    Pointer to QR
 * @retval None
 */
void print_reserved(const QR *qr) {
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            printf(!qr->reserved[translate(qr, r, c)] ? "██" : "  ");
        }
        printf("\n");
    }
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
static void alignment_square(QR *qr, int start_row, int start_col) {
    //reserved check
    for (int r = -2; r <= 2; r++) {
        for (int c = -2; c <= 2; c++) {
            int target_row = start_row + r;
            int target_col = start_col + c;

            if (qr->reserved[translate(qr, target_row, target_col)]) {
                return;
            }
        }
    }

    //put the square down in the center
    for (int r = -2; r < 3; r++) {
        for (int c = -2; c < 3; c++) {

            int target_row = start_row + r;
            int target_col = start_col + c;

            if (r == -2 || r == 2 || c == -2 || c == 2 || (r == 0 && c == 0)) {
                qr->canvas[translate(qr, target_row, target_col)] = BLACK;
            }
            qr->reserved[translate(qr, target_row, target_col)] = true;
        }
    }
}

/**
 * @brief Places all alignment squares based on QR version.
 */
static void set_alignment_squares(QR *qr) {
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

            alignment_square(qr, row, col);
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
 * @brief Apply best mask.
 * @retval Pattern ID of the best mask
 */
static uint8_t apply_best_mask(QR *qr, Target *target) {
    uint8_t best_mask = 0;
    int best_penalty = 0xffff;

    for (int pattern_id = 0; pattern_id < 8; pattern_id++) {
        int penalty = 0;
        int penalty_count = 0;

        apply_mask(qr, pattern_id);

        for (int r = 0; r < qr->size; r++) {
            for (int c = 0; c < qr->size; c++) {
                if (qr->reserved[translate(qr, r, c)]) continue;

                if (qr->canvas[translate(qr, r, c)] != get_target(target, r, c)) {
                    penalty += get_score(target, r, c);
                    penalty_count++;
                }
            }
        }

        printf("Mask ID %d total penalty and number of penalties: %d, %d\n", pattern_id, penalty, penalty_count);

        apply_mask(qr, pattern_id); //undo the mask for the next round
    }

    //apply_mask(qr, 0);
    return 0;
}


/**
 * @brief Prepare metadata
 */
static void process_metadata(QR *qr, Target *target, const RS_Block_Info *info, RS_Block *blocks) {
    BitOrigin *interleave_map = interleave_blocks(info, blocks);

    //debug
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int max_bytes = info->g1_data_bytes > info->g2_data_bytes ? info->g1_data_bytes : info->g2_data_bytes;
    if (info->ec_codewords > max_bytes) {
        max_bytes = info->ec_codewords;
    }
    int ***flip_matrix = calloc(total_blocks, sizeof(int**));
    for (int b = 0; b < total_blocks; b++) {
        flip_matrix[b] = calloc(2, sizeof(int*));
        flip_matrix[b][0] = calloc(max_bytes, sizeof(int)); // Data byte slots
        flip_matrix[b][1] = calloc(max_bytes, sizeof(int)); // EC byte slots
    }
    int ***score_matrix = calloc(total_blocks, sizeof(int**));
    for (int b = 0; b < total_blocks; b++) {
        score_matrix[b] = calloc(2, sizeof(int*));
        score_matrix[b][0] = calloc(max_bytes, sizeof(int)); // Data byte slots
        score_matrix[b][1] = calloc(max_bytes, sizeof(int)); // EC byte slots
    }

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

                    qr->canvas[translate(qr, r, c)] = interleave_map[map_index].value;
                    qr->map[translate(qr, r, c)] = interleave_map[map_index];

                    //debug
                    // 2. O(1) MATRIX BUMP
                    // Compare the QR bit against your background target canvas module
                    BitOrigin *persist_ref = &qr->map[translate(qr, r, c)];
                    uint8_t target_pixel_val = get_target(target, r, c);
                    uint8_t target_pixel_score = get_score(target, r, c);
                    if (persist_ref->value != target_pixel_val) {
                        
                        // Direct lookups! No complex hashing formulas needed.
                        int b_idx  = persist_ref->block_index;
                        int ec_flag = persist_ref->is_data ? 0 : 1;
                        int byte_idx = persist_ref->byte_index;

                        flip_matrix[b_idx][ec_flag][byte_idx]++;
                        score_matrix[b_idx][ec_flag][byte_idx] += target_pixel_score;

                    }

                    map_index++;
                }
            }
        }

        moving_up = !moving_up;
    }

    free(interleave_map);

    //debug
    // --- Diagnostic Printout Using the Matrix ---
    printf("\n=== FLIP-HEAVY DIAGNOSTIC MATRIX REPORT ===\n");
    for (int b = 0; b < total_blocks; b++) {
        // Scan Data bytes for this block
        for (int d = 0; d < blocks[b].data_len; d++) {
            if (flip_matrix[b][0][d] > 0) {
                printf("Block %02d | Data Byte %3d | Flips: %d | Score: %3d\n", b, d, flip_matrix[b][0][d], score_matrix[b][1][d]);
            }
        }
        // Scan EC bytes for this block
        for (int e = 0; e < info->ec_codewords; e++) {
            if (flip_matrix[b][1][e] > 0) {
                printf("Block %02d | EC   Byte %3d | Flips: %d | Score: %3d\n", b, e, flip_matrix[b][1][e], score_matrix[b][1][e]);
            }
        }
    }
}

/**
 * @brief 
 */
static inline int translate_byte_id(int block_index, bool is_data, int byte_index, const RS_Block_Info *info) {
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
static ByteEvaluation* evaluate(QR *qr, Target *target, const RS_Block_Info *info) {
    int total_blocks = (info->g1_blocks + info->g2_blocks);
    int total_bytes = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) + (total_blocks * info->ec_codewords);

    ByteEvaluation *list = calloc(total_bytes, sizeof(ByteEvaluation));

    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (qr->reserved[translate(qr, r, c)]) continue;

            BitOrigin origin = qr->map[translate(qr, r, c)];
            int byte_id = translate_byte_id(origin.block_index, origin.is_data, origin.byte_index, info);

            ByteEvaluation *entry = &list[byte_id];

            entry->block_index = origin.block_index; //overwrite some stuff but it's all the same for the same byte anyway
            entry->is_data = origin.is_data;
            entry->is_message = origin.is_message;
            entry->byte_index = origin.byte_index;

            if (qr->canvas[translate(qr, r, c)] != get_target(target, r, c)) {
                entry->mask |= (1 << origin.bit_offset);
                entry->flip_count++;
                entry->total_score += get_score(target, r, c);
            }
        }
    }

    //debug
    // --- Diagnostic Printout Using the Matrix ---
    printf("\n=== EVALUATION REPORT RESULTS ===\n");
    for (int i = 0; i < total_bytes; i++) {
        int b = list[i].block_index;
        char *type = list[i].is_data ? "Data" : "EC  ";
        int de = list[i].byte_index;
        int m = list[i].mask;
        int f = list[i].flip_count;
        int s = list[i].total_score;
        
        printf("%2d | Block %2d | %s Byte %3d | Mask: 0x%02x | Flips: %3d | Score: %3d\n", i, b, type, de, m, f, s);
    }

    return list;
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
