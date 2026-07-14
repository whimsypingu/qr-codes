#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MATRIX_SIZE 21

int main() {
    srand(time(NULL)); //seed randomizer
    unsigned char matrix[MATRIX_SIZE][MATRIX_SIZE];

    for (int y = 0; y < MATRIX_SIZE; y++) {
        for (int x = 0; x < MATRIX_SIZE; x++) {
            matrix[y][x] = rand() % 2;
        }
    }

    printf("--- matrix ---\n");
    for (int y = 0; y < MATRIX_SIZE; y++) {
        for (int x = 0; x < MATRIX_SIZE; x++) {
            if (matrix[y][x] == 1) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }

    return 0;
}