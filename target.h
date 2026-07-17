#ifndef TARGET_H
#define TARGET_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
    int size;
    uint8_t *canvas;
    uint8_t *score;
} Target;

Target* build_target(const int size, const char *src);
void free_target(Target *target);

#endif