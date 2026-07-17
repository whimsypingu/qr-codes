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
static void position_square(QR *qr, int start_row, int start_col);
static void set_position_squares(QR *qr);
static void alignment_square(QR *qr, int start_row, int start_col);
static void set_alignment_squares(QR *qr);

static void set_timing_strips(QR *qr);
static void reserve_format_strips(QR *qr);
static void reserve_version_areas(QR *qr);
static void fill_meat(QR *qr, Bitstream *stream);
static void mask(QR *qr);

static void fill_format(QR *qr, Bitstream *stream);
static void fill_version(QR *qr, Bitstream *stream);


/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

/**
 * @brief Generates a QR.
 * @param version   Version number
 * @param text      Pointer to text to encode
 * @retval Pointer to generated QR
 */
QR* generate_qr(const int version, const char *text) {
    QR *qr = malloc(sizeof(QR));
    if (!qr) return NULL;

    //metadata and internal allocations
    qr->version = version;

    int size = 21 + (version - 1) * 4;
    qr->size = size;
    
    qr->canvas = calloc(size * size, sizeof(uint8_t));
    qr->reserved = calloc(size * size, sizeof(bool));

    //build out initial functional elements
    set_position_squares(qr);
    set_alignment_squares(qr);

    set_timing_strips(qr);
    reserve_format_strips(qr); //reserve areas for now, no placement
    reserve_version_areas(qr);

    //populate with data
    Bitstream stream = encode_meat(version, text);
    fill_meat(qr, &stream);

    //mask
    mask(qr); //currently hard coded to mask 0 (0b000)

    //format strips
    clear_stream(&stream);
    stream = encode_format(0x02, 0x00); //hard coded H (0b10) and mask 0 (0b000)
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
        free(qr);
    }
}

/**
 * @brief Sets a pixel in the canvas.
 * @param qr    Pointer to QR
 * @param r     Row
 * @param c     Column
 * @param color Black/white
 * @retval None
 */
void set_pixel(QR *qr, int r, int c, uint8_t color) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        qr->canvas[r * qr->size + c] = color;
    }
}

/**
 * @brief Gets the pixel value at the canvas.
 * @param qr    Pointer to QR
 * @param r     Row
 * @param c     Column
 * @retval Black/white
 */
uint8_t get_pixel(const QR *qr, int r, int c) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        return qr->canvas[r * qr->size + c];
    }
    return WHITE;
}

/**
 * @brief Sets a reserved spot.
 * @param qr    Pointer to QR
 * @param r     Row
 * @param c     Column
 * @param val   True/false
 * @retval None
 */
void set_reserved(QR *qr, int r, int c, bool val) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        qr->reserved[r * qr->size + c] = val;
    }
}

/**
 * @brief Checks if spot is reserved.
 * @param qr    Pointer to QR
 * @param r     Row
 * @param c     Column
 * @retval True/false
 */
bool is_reserved(const QR *qr, int r, int c) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        return qr->reserved[r * qr->size + c];
    }
    return false;
}

/**
 * @brief Print canvas matrix.
 * @param qr    Pointer to QR
 * @retval None
 */
void print_canvas(const QR *qr, Target *target) {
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
            uint8_t pixel = get_pixel(qr, r, c);

            uint8_t expected_pixel = get_target(target, r, c);
            uint8_t score = get_score(target, r, c);

            if (score > 0 && pixel != expected_pixel) {
                printf("XX");
            } else {
                printf(pixel == WHITE ? "██" : "  ");
            }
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
}

/**
 * @brief Print reserved matrix.
 * @param qr    Pointer to QR
 * @retval None
 */
void print_reserved(const QR *qr) {
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            printf(!is_reserved(qr, r, c) ? "██" : "  ");
        }
        printf("\n");
    }
}

/**
 * @brief Export to a portable bitmap
 */
void export_to_pbm(const QR *qr, const char *filename) {
    FILE *f = fopen(filename, "w");

    int scale = 8;
    int quiet_zone = 4;
    int image_size = (qr->size + (2 * quiet_zone)) * scale;
    
    //P1 header means ASCII black-and-white bitmap
    fprintf(f, "P1\n%d %d\n", image_size, image_size);

    for (int r = 0; r < image_size; r++) {
        int qr_r = (r / scale) - quiet_zone;
        for (int c = 0; c < image_size; c++) {
            int qr_c = (c / scale) - quiet_zone;

            // Quiet zone boundaries default to white (0 in PBM)
            if (qr_r < 0 || qr_r >= qr->size || qr_c < 0 || qr_c >= qr->size) {
                fprintf(f, "0 ");
            } else {
                // In PBM format, 1 is black, 0 is white
                fprintf(f, "%d ", get_pixel(qr, qr_r, qr_c) == BLACK ? 1 : 0);
            }
        }
        fprintf(f, "\n");
    }
    fclose(f);
}


/*====================================================
* PRIVATE FUNCTIONS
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
                set_pixel(qr, target_row, target_col, BLACK);
            }
            set_reserved(qr, target_row, target_col, true);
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

            if (is_reserved(qr, target_row, target_col)) {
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
                set_pixel(qr, target_row, target_col, BLACK);
            }
            set_reserved(qr, target_row, target_col, true);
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
            set_pixel(qr, i, 6, BLACK);
            set_pixel(qr, 6, i, BLACK);
        }
        set_reserved(qr, i, 6, true);
        set_reserved(qr, 6, i, true);
    }
}

/**
 * @brief Reserves format strips.
 */
static void reserve_format_strips(QR *qr) {
    for (int i = 0; i <= 8; i++) {
        set_reserved(qr, 8, i, true); //top left format areas
        set_reserved(qr, i, 8, true);
    }

    for (int i = qr->size - 8; i < qr->size; i++) {
        set_reserved(qr, 8, i, true); //top right format area
        set_reserved(qr, i, 8, true); //bottom left format area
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
            set_reserved(qr, r, c, true); //top right block
            set_reserved(qr, c, r, true); //bottom left block
        }
    }
}

/**
 * @brief Fills in non-reserved area of the canvas with a given Bitstream.
 */
static void fill_meat(QR *qr, Bitstream *stream) {
    int bit_index = 0;

    bool moving_up = true;
    for (int col = qr->size - 1; col > 0; col -= 2) {

        if (col == 6) {
            col--;
        }

        int row_start = moving_up ? (qr->size - 1) : 0;
        int row_end = moving_up ? -1 : qr->size;
        int row_step = moving_up ? -1 : 1;

        for (int r = row_start; r != row_end; r += row_step) {
            for (int i = 0; i <= 1; i++) {
                int c = col - i;

                if (!is_reserved(qr, r, c)) {
                    set_pixel(qr, r, c, read_bit(stream, bit_index++));
                }
            }
        }

        moving_up = !moving_up;
    }

    //sanity check
    if (stream->bit_count != bit_index) {
        printf("\nMismatch! Bitstream has %d bits, but filled in %d bits!\n", stream->bit_count, bit_index);
    }
}


/**
 * @brief Apply mask. Currently hard coded to mask 0b000
 */
static void mask(QR *qr) {
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (!is_reserved(qr, r, c) && ((r + c) % 2 == 0)) {
                uint8_t flipped = get_pixel(qr, r, c) ^ 0x01;
                set_pixel(qr, r, c, flipped);
            }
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
        set_pixel(qr, r, 8, read_bit(stream, i));
        set_pixel(qr, 8, c, read_bit(stream, i));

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
    set_pixel(qr, qr->size - 8, 8, BLACK); //the dark module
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

            set_pixel(qr, target_row, target_col, read_bit(stream, bit_index));
            set_pixel(qr, target_col, target_row, read_bit(stream, bit_index));

            bit_index++;
        }
    }
}