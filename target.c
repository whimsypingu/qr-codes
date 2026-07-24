/*----------------------------------------------------
* INCLUDES
*----------------------------------------------------*/

#include "constants.h"
#include "target.h"

#include "stb_image.h"

#include "stb_image_resize2.h"


/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/

static void resize(Target *target, const char *src);
static void score(Target *target, const int kernel_size);
static void randomize_zero_score(Target *target);
static void preview(Target *target);


/*====================================================
* PUBLIC FUNCTIONS
*====================================================*/

/**
 * @brief Constructs a Target struct that processes an image into the target size with scores
 * @param size      Target size dimensions
 * @param src       Image filename
 * @retval Target with pre-calculated expected pixel canvas and scores
 */
Target* build_target(const int version, const char *src, const int kernel_size) {
    Target *target = malloc(sizeof(Target));

    //metadata and internal allocations
    target->version = version;

    int size = 21 + (version - 1) * 4;
    target->size = size;
    
    target->canvas = calloc(size * size, sizeof(uint8_t));
    target->score = calloc(size * size, sizeof(uint8_t));

    //scale
    resize(target, src);
    
    // //debug
    // preview(target);

    //scoring
    score(target, kernel_size);

    //randomize unimportant pixels
    randomize_zero_score(target);

    // //debug
    // preview(target);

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

/**
 * @brief Gets the pixel value at the canvas.
 * @param target    Pointer to Target
 * @param r         Row
 * @param c         Column
 * @retval Black/white
 */
uint8_t get_target(const Target *target, int r, int c) {
    if (r >= 0 && r < target->size && c >= 0 && c < target->size) {
        uint8_t pixel = target->canvas[r * target->size + c];
        return (pixel > 0x7F ? WHITE : BLACK);
    }
    return WHITE;
}

/**
 * @brief Gets the score of a pixel.
 * @param target    Pointer to Target
 * @param r         Row
 * @param c         Column
 * @retval Black/white
 */
uint8_t get_score(const Target *target, int r, int c) {
    if (r >= 0 && r < target->size && c >= 0 && c < target->size) {
        return target->score[r * target->size + c];
    }
    return 0;
}


/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

/**
 * @brief Grayscales and resizes a file image
 */
static void resize(Target *target, const char *src) {
    int width, height, n;
    uint8_t *src_img = stbi_load(src, &width, &height, &n, 1); //load in src image

    //threshold in place to black and white
    for (int i = 0; i < width * height; i++) {
        src_img[i] = (src_img[i] >= 0x7F) ? 0xFF : 0x00;
    }

    //resize
    int margin = 7;
    int inner_size = target->size - (2 * margin);
    uint8_t *inner_canvas = malloc(inner_size * inner_size);

    stbir_resize_uint8_srgb(
        src_img, width, height, 0, 
        inner_canvas, inner_size, inner_size, 0, 
        STBIR_1CHANNEL
    );

    //populate final target canvas with padding
    for (int r = 0; r < target->size; r++) {
        for (int c = 0; c < target->size; c++) {
            if (r >= margin && r < (margin + inner_size) && c >= margin && c < (margin + inner_size)) {
                int inner_r = r - margin;
                int inner_c = c - margin;
                target->canvas[r * target->size + c] = inner_canvas[inner_r * inner_size + inner_c];
            } else {
                target->canvas[r * target->size + c] = 0xFF;
            }
        }
    }

    stbi_image_free(src_img); //free now that we're done with loading the source
    free(inner_canvas);
}

/**
 * @brief Scores the pixels in the target image canvas based on nearness to edges
 */
static void score(Target *target, const int kernel_size) {
    //determine kernel width and height: ex: value of 5 = 3x3 kernel
    int max_delta = kernel_size / 2;

    //run a simple edge detection kernel across each pixel
    for (int y = 0; y < target->size; y++) {
        for (int x = 0; x < target->size; x++) {
            int pixel_index = (y * target->size) + x;
            uint8_t pixel = target->canvas[pixel_index];

            int neighbor_diff = 0;
            int neighbor_count = 0;

            //loop through each neighbor pixel in a 3x3 kernel
            for (int dy = -max_delta; dy <= max_delta; dy++) {
                for (int dx = -max_delta; dx <= max_delta; dx++) {
                    if (dx == 0 && dy == 0) continue; //skip center pixel

                    //neighbor pixel coordinates
                    int nx = x + dx;
                    int ny = y + dy;

                    //skip if out of bounds
                    if (nx >= 0 && nx < target->size && ny >= 0 && ny < target->size) {
                        int neighbor_index = (ny * target->size) + nx;
                        uint8_t neighbor = target->canvas[neighbor_index];

                        neighbor_diff += abs(pixel - neighbor);
                        neighbor_count++;
                    }
                }
            }

            int average_diff = neighbor_diff / neighbor_count; //guaranteed to fit uint8_t, and truncates to int

            target->score[pixel_index] = average_diff;
        }
    }
}

/**
 * @brief Assign randomized values (0-255) to pixels in the canvas that have a score of 0
 */
static void randomize_zero_score(Target *target) {
    for (int r = 0; r < target->size; r++) {
        for (int c = 0; c < target->size; c++) {
            int pixel_index = (r * target->size) + c;

            if (target->score[pixel_index] == 0) {
                uint8_t random_val = rand() & 0xFF; //assign a random 8 bit value
                target->canvas[pixel_index] = random_val;
            }
        }
    }
}


/**
 * @brief Preview Target
 */
static void preview(Target *target) {
    for (int r = 0; r < target->size; r++) {
    
        //preview thresholded canvas
        for (int c = 0; c < target->size; c++) {
            uint8_t pixel = target->canvas[r * target->size + c];

            //debug
            printf("%02x", pixel);

            // //debug
            // if (pixel > 0x7f) {
            //     printf("██");
            // } else {
            //     printf("  ");
            // }
        }

        //scores
        for (int c = 0; c < target->size; c++) {
            uint8_t pixel = target->score[r * target->size + c];

            if (pixel > 60) {
                printf("██");
            } else {
                printf("%02x", pixel);
            }
        }
        printf("\n");
    }
}
