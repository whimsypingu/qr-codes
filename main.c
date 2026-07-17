#include <stdio.h>
#include <stdlib.h>
#include "canvas.h"
#include "encode.h"

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: %s <version_number> \"<text_to_encode>\"\n", argv[0]);
        printf("Example: %s 2 \"hello world\"\n", argv[0]);
        return 1;
    }

    //version number
    int version = atoi(argv[1]);
    if (version < 1 || version > 40) {
        printf("Error: Invalid version '%s'. QR versions must be between 1 and 40.\n", argv[1]);
        return 1;
    }

    //input text
    const char *text = argv[2];

    printf("Generating QR Code (Version %d) for text: \"%s\"\n\n", version, text);
    
    //encode into bitstream
    QR *qr = generate_qr(version, text);
    print_canvas(qr);

    //memory management
    free_qr(qr);


    //toying
    int width, height, n;
    unsigned char *matrix = stbi_load("logo.png", &width, &height, &n, 1);
    
    if (matrix == NULL) {
        printf("Error: Could not load the image.\n");
        return 1;
    }

    printf("Image loaded successfully!\n");
    printf("Dimensions: %d x %d\n", width, height);
    printf("Original file had %d channels.\n", n);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            unsigned char pixel = matrix[(y * width) + x];
            printf("%02x", pixel);
        }
        printf("\n");
    }

    return 0;
}