#ifndef CANVAS_H
#define CANVAS_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t block_index;
    bool is_data;
    bool is_message;
    uint8_t byte_index;
    uint8_t mask; //optimal XOR mask to reach the target byte
    int flip_count; //popcount of mask
    int total_score; //sum of scores for all bits that do not match target
    bool safe_demolish;
} ByteEvaluation;

typedef struct {
    int total_earned_score;
    int average_block_score;
    double average_block_intensity;
} QREvaluation;

typedef struct {
    int version;
    int size;
    uint8_t *canvas;
    bool *reserved;
    BitOrigin *map;
} QR;

QR* generate_qr(const int version, const char ec_level, const char *text, Target *target);
void free_qr(QR *qr);

void print_canvas(const QR *qr, Target *target);
void export_png(const QR *qr, const char *output_filename, int output_target_size);

#endif