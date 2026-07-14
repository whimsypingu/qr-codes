#include "canvas.h"
#include "encode.h"


//required sections
void position_square(QR *qr, int start_row, int start_col) {
    for (int r = -1; r <= 7; r++) {
        for (int c = -1; c <= 7; c++) {

            int target_row = start_row + r;
            int target_col = start_col + c;

            if (target_row < 0 || target_row >= SIZE || target_col < 0 || target_col >= SIZE) {
                continue;
            }

            if (((r == 0 || r == 6 || c == 0 || c == 6) && (r != -1 && r != 7 && c != -1 && c != 7)) || (r >= 2 && r <= 4 && c >=2 && c <= 4)) {
                qr->canvas[target_row][target_col] = BLACK;
            }
            qr->reserved[target_row][target_col] = true;
        }
    }
}

void alignment_square(QR *qr, int start_row, int start_col) {
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 5; c++) {
            if (r == 0 || r == 4 || c == 0 || c == 4) {
                qr->canvas[start_row + r][start_col + c] = BLACK;
            }
            qr->reserved[start_row + r][start_col + c] = true;
        }
    }
    qr->canvas[start_row + 2][start_col + 2] = BLACK;
}

void timing_strips(QR *qr) {
    for (int i = 8; i < SIZE - 8; i++) {
        if (i % 2 == 0) {
            qr->canvas[i][6] = BLACK;
            qr->canvas[6][i] = BLACK;
        }
        qr->reserved[i][6] = true;
        qr->reserved[6][i] = true;
    }
}


//actual data
void fill(QR *qr, Bitstream *stream) {
    int bit_index = 0;

    bool moving_up = true;
    for (int col = SIZE - 1; col > 0; col -= 2) {

        if (col == 6) {
            col--;
        }

        int row_start = moving_up ? (SIZE - 1) : 0;
        int row_end = moving_up ? -1 : SIZE;
        int row_step = moving_up ? -1 : 1;

        for (int r = row_start; r != row_end; r += row_step) {
            for (int i = 0; i < 2; i++) {
                int c = col - i;

                if (!qr->reserved[r][c]) {
                    qr->reserved[r][c] = true;
                    qr->canvas[r][c] = read_bit(stream, bit_index);
                    bit_index++;
                }
            }
        }

        moving_up = !moving_up;
    }
}


//prepare a qr
QR build() {
    QR qr = { .canvas = {WHITE}, .reserved = {false} };

    position_square(&qr, 0, 0); //top left
    position_square(&qr, 0, SIZE - 7); //top right
    position_square(&qr, SIZE - 7, 0); //bottom left

    alignment_square(&qr, 16, 16);

    timing_strips(&qr);

    Bitstream stream = encode("hello world");
    fill(&qr, &stream);

    return qr;
}


void print_qr(const QR *qr) {
    printf("\n--- canvas ---\n");
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            if (qr->canvas[y][x] == WHITE) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }

    printf("\n--- reserved ---\n");
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            if (qr->reserved[y][x] == false) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }
}

