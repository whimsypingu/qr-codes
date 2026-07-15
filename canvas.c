#include <stdlib.h>
#include "canvas.h"
#include "encode.h"


//required sections
void position_square(QR *qr, int start_row, int start_col) {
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

void alignment_square(QR *qr, int start_row, int start_col) {
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 5; c++) {

            int target_row = start_row + r;
            int target_col = start_col + c;

            if (r == 0 || r == 4 || c == 0 || c == 4 || (r == 2 && c == 2)) {
                set_pixel(qr, target_row, target_col, BLACK);
            }
            set_reserved(qr, target_row, target_col, true);
        }
    }
}

void timing_strips(QR *qr) {
    for (int i = 8; i < qr->size - 8; i++) {
        if (i % 2 == 0) {
            set_pixel(qr, i, 6, BLACK);
            set_pixel(qr, 6, i, BLACK);
        }
        set_reserved(qr, i, 6, true);
        set_reserved(qr, 6, i, true);
    }
}


//actual data
void fill(QR *qr, Bitstream *stream) {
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
}


//prepare a qr
QR* generate_qr(int version, const char *text) {
    QR *qr = malloc(sizeof(QR));
    if (!qr) return NULL;

    //calculate size dynamically
    int s = 21 + (version - 1) * 4;
    qr->size = s;

    int total_pixels = s * s;
    
    //allocate flat arrays
    qr->canvas = calloc(total_pixels, sizeof(uint8_t));
    qr->reserved = calloc(total_pixels, sizeof(bool));

    if (!qr->canvas || !qr->reserved) {
        free_qr(qr); //clean up
        return NULL;
    }

    //build out initial functional elements
    position_square(qr, 0, 0);          //top left
    position_square(qr, 0, s - 7);      //top right
    position_square(qr, s - 7, 0);      //bottom left

    alignment_square(qr, 26, 26);

    timing_strips(qr);

    //populate with data
    Bitstream stream = encode(text);
    fill(qr, &stream);

    return qr;
}

void free_qr(QR *qr) {
    if (qr) {
        free(qr->canvas);
        free(qr->reserved);
        free(qr);
    }
}


//helper functions
void set_pixel(QR *qr, int r, int c, uint8_t color) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        qr->canvas[r * qr->size + c] = color;
    }
}

uint8_t get_pixel(const QR *qr, int r, int c) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        return qr->canvas[r * qr->size + c];
    }
    return WHITE;
}

void set_reserved(QR *qr, int r, int c, bool val) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        qr->reserved[r * qr->size + c] = val;
    }
}

bool is_reserved(const QR *qr, int r, int c) {
    if (r >= 0 && r < qr->size && c >= 0 && c < qr->size) {
        return qr->reserved[r * qr->size + c];
    }
    return false;
}

void print_canvas(const QR *qr) {
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            printf(get_pixel(qr, r, c) == WHITE ? "██" : "  ");
        }
        printf("\n");
    }
}
