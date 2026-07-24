#ifndef TARGET_H
#define TARGET_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
    int version;
    int size;
    uint8_t *canvas;
    uint8_t *score;
} Target;

Target* build_target(const int version, const char *src, const int kernel_size);
void free_target(Target *target);

uint8_t get_target(const Target *target, int r, int c);
uint8_t get_score(const Target *target, int r, int c);

#endif