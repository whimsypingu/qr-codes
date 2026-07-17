/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/

#include "target.h"

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/

static void resize(Target *target, const char *src);



/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

Target* build_target(const int size, const char *src) {
    Target *target = malloc(sizeof(Target));

    //set the target size
    target->size = size;
    
    //allocate target fields
    target->canvas = calloc(size * size, sizeof(uint8_t));
    target->score = calloc(size * size, sizeof(uint8_t));

    resize(target, src);

    return target;
}

/**
 * @brief Frees memory.
 * @param target Pointer to Target
 * @retval None
 */
void free_target(Target *target) {
    if (target) {
        free(target->canvas);
        free(target->score);
        free(target);
    }
}


/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

static void resize(Target *target, const char *src) {
    int width, height, n;
    uint8_t *src_img = stbi_load(src, &width, &height, &n, 1); //load in src image
    
    // if (matrix == NULL) {
    //     printf("Error: Could not load the image.\n");
    //     return 1;
    // }

    // printf("Image loaded successfully!\n");
    // printf("Dimensions: %d x %d\n", width, height);
    // printf("Original file had %d channels.\n", n);

    // for (int y = 0; y < height; y++) {
    //     for (int x = 0; x < width; x++) {
    //         unsigned char pixel = matrix[(y * width) + x];
    //         printf("%02x", pixel);
    //     }
    //     printf("\n");
    // }

    //resize
    stbir_resize_uint8_srgb(
        src_img, width, height, 0, 
        target->canvas, target->size, target->size, 0, 
        STBIR_1CHANNEL
    );

    stbi_image_free(src_img); //free now that we're done with loading the source

    //threshold
    for (int y = 0; y < target->size; y++) {
        for (int x = 0; x < target->size; x++) {
            uint8_t pixel = target->canvas[(y * target->size) + x];

            if (pixel > 0x7f) {
                printf("██");
            } else {
                printf("  ");
            }
        }
        printf("\n");
    }


}
