#ifndef CANVAS_H
#define CANVAS_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define SIZE 25
#define WHITE 0
#define BLACK 1

typedef struct {
    uint8_t canvas[SIZE][SIZE];
    bool reserved[SIZE][SIZE];
} QR;

QR build();
void print_qr(const QR *qr);

#endif