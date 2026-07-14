#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <string.h>

#include "encode.h"

#define SIZE 25
#define BLACK 1
#define WHITE 0


typedef struct {
    uint8_t canvas[SIZE][SIZE];
    bool reserved[SIZE][SIZE];
} QR;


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

int main() {

    QR qr = { .canvas = {WHITE}, .reserved = {false} };

    position_square(&qr, 0, 0); //top left
    position_square(&qr, 0, SIZE - 7); //top right
    position_square(&qr, SIZE - 7, 0); //bottom left

    alignment_square(&qr, 16, 16);

    timing_strips(&qr);

    printf("--- canvas ---\n");
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            if (qr.canvas[y][x] == WHITE) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }

    printf("--- reserved ---\n");
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            if (qr.reserved[y][x] == false) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }

    const char *message = "hello world";
    Bitstream stream = encode(message);
    print_bitstream(&stream);

    return 0;
}