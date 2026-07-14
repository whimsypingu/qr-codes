#include <stdio.h>
#include <stdlib.h>

void encode(int n) {
    char *bits = malloc(4 + 8 + 8*n);

    memcpy(bits, "0100", 4);
    
}    