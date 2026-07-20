#ifndef CANVAS_H
#define CANVAS_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int version;
    int size;
    uint8_t *canvas;
    bool *reserved;
    BitOrigin *map;
} QR;

QR* generate_qr(const int version, const char *text, Target *target);
void free_qr(QR *qr);

//helper functions
void set_pixel(QR *qr, int r, int c, uint8_t color);
uint8_t get_pixel(const QR *qr, int r, int c);
void set_reserved(QR *qr, int r, int c, bool val);
bool is_reserved(const QR *qr, int r, int c);

void print_canvas(const QR *qr, Target *target);
void print_reserved(const QR *qr);

#endif