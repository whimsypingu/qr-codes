#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "encode.h"
#include "target.h"
#include "canvas.h"

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define EXIT_NOT_IMPLEMENTED 2

typedef enum {
    PARSE_SUCCESS,
    PARSE_HELP_REQUESTED,
    PARSE_ERR_MISSING_FLAG,
    PARSE_ERR_UNKNOWN_ARG,
    PARSE_ERR_BAD_VALUE,
    PARSE_ERR_NOT_IMPLEMENTED
} ParseStatus;

/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static void print_help(char *argv[]);

static ParseStatus parse_args(int argc, char *argv[], 
    int *version, 
    char *ec_level, 
    char **art_file, 
    char **message, 
    char **out_file, 
    int *kernel_size, 
    int *out_dim
);

/*====================================================
* MAIN
*====================================================*/
int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    int version = 0;
    char ec_level = '\0';
    char *art_file = NULL;
    char *message = NULL;
    char *out_file = NULL;
    int kernel_size = DEFAULT_KERNEL_SIZE;
    int out_dim = DEFAULT_OUTPUT_SIZE;

    //handle all invalida arguments here, assume it works the checks
    ParseStatus p = parse_args(argc, argv, &version, &ec_level, &art_file, &message, &out_file, &kernel_size, &out_dim);
   
    if (p == PARSE_HELP_REQUESTED) {
        print_help(argv);
        return EXIT_SUCCESS;
    }
    
    if (p == PARSE_ERR_NOT_IMPLEMENTED) {
        return EXIT_NOT_IMPLEMENTED;
    }

    if (p != PARSE_SUCCESS) {
        return EXIT_FAILURE;
    }

    //confirm inputs to the console
    printf("Generating QR Code:\n");
    printf("  - Version:    %d\n", version);
    printf("  - EC Level:   %c\n", ec_level);
    printf("  - Art file: \"%s\"\n", art_file);
    printf("  - Data Payload: \"%s\"\n", message);
    printf("  - Output file: \"%s\"\n\n", out_file);

    //image processing
    Target *target = build_target(version, art_file, kernel_size); //"C:/Projects/qrcodes/logo.png");//"logo.png");

    //encode into bitstream
    QR *qr = generate_qr(version, ec_level, message, target);

    print_canvas(qr, target);
    export_png(qr, out_file, out_dim);

    //memory management
    free_target(target);
    free_qr(qr);

    return EXIT_SUCCESS;
}


/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

static void print_help(char *argv[]) {
    printf("\n=== QR Code Generation Help ===\n");
    printf("Usage:      %s [options]\n", argv[0]);
    printf("Example:    %s -v 4 -l H -a \"logo.png\" -m \"hello world\" -o \"output.png\" -k 3 -d 500\n\n", argv[0]);

    printf("=== Required Parameters ===\n");
    printf("  -v, --version <num>               QR version number. Must be between 1 and 40 (inclusive).\n");
    printf("  -l, --ec_level <char>             Error Correction level. L recommended for target image generation.\n");
    printf("                                    - L : Low\n");
    printf("                                    - M : Medium\n");
    printf("                                    - Q : Quality\n");
    printf("                                    - H : High\n");
    printf("  -a, --art <path>                  Path to an image asset (.png, .jpg) to read as the target art.\n");
    printf("                                    - Recommended to have a black design on white background.\n");
    printf("  -m, --message <string>            The character data string payload to embed into the QR code.\n");
    printf("                                    - Exits if the selected version and ec_level can't accommodate the size of the text.\n");
    printf("  -o, --output <path>               Output file path. Must end with a '.png' extension.\n\n");

    printf("=== Optional Parameters ===\n");
    printf("  -k, --kernel <num>                Kernel size when calculating importance scores of target art pixels.\n");
    printf("                                    - Must be a positive odd integer. 3, 5, or 7 is recommended.\n");
    printf("                                    - Defaults to %d.\n", DEFAULT_KERNEL_SIZE);
    printf("  -d, --dimension <num>             Output canvas footprint boundary limit in pixels.\n");
    printf("                                    - Includes quiet zone padding.\n");
    printf("                                    - If higher versions require larger footprints, dimensions automatically expand.\n");
    printf("                                    - Minimum %d and defaults to %d.\n\n", MINIMUM_OUTPUT_SIZE, DEFAULT_OUTPUT_SIZE);

    printf("=== Supported QR Code Configurations ===\n");
    char ec_levels[4] = { 'L', 'M', 'Q', 'H' };
    for (int v = 1; v <= 40; v++) {
        for (int l = 0; l < 4; l++) {
            char ecl = ec_levels[l];

            const RS_Block_Info *info = get_block_info(v, ecl);

            if (info != NULL) {
                //calculate the number of characters available in a string to be properly encoded with byte-encoding
                //0.5 bytes for byte-encoding formatting, 1 byte for length of string, 0.5 bytes for terminator
                int max_characters = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) - 2;

                printf("  Version %2d-%c (Character limit: %d)\n", 
                    info->version, info->ec_level, max_characters);
            }
        }
    }
}

/**
 * @brief 
 */
static ParseStatus parse_args(int argc, char *argv[], 
    int *version, 
    char *ec_level, 
    char **art_file, 
    char **message, 
    char **out_file, 
    int *kernel_size, 
    int *out_dim
) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            return PARSE_HELP_REQUESTED;
        }

        if (i + 1 < argc) {
            if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
                *version = atoi(argv[++i]);
            } else if (strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--ec_level") == 0) {
                *ec_level = argv[++i][0];
            } else if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--art") == 0) {
                *art_file = argv[++i];
            } else if (strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--message") == 0) {
                *message = argv[++i];
            } else if (strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) {
                *out_file = argv[++i];
            } else if (strcmp(argv[i], "-k") == 0 || strcmp(argv[i], "--kernel") == 0) {
                *kernel_size = atoi(argv[++i]);
            } else if (strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--dimension") == 0) {
                *out_dim = atoi(argv[++i]);
            } else {
                printf("Warning: Unknown option '%s' skipped.\n", argv[i]);
            }
        } else {
            printf("Error: Option '%s' is missing a value.\n", argv[i]);
            return PARSE_ERR_UNKNOWN_ARG;
        }
    }

    // We do this out here so the user can pass flags in absolutely ANY order.
    if (*version == 0 || *ec_level == '\0' || *art_file == NULL || *message == NULL || *out_file == NULL) {
        printf("Error: Missing required configuration flags.\n");
        return PARSE_ERR_MISSING_FLAG;
    }

    //version check
    if (*version < 1 || *version > 40) {
        printf("Error: Invalid version '%d'. QR versions must be between 1 and 40.\n", *version);
        return PARSE_ERR_BAD_VALUE;
    }

    //ec check
    if (*ec_level != 'L' && *ec_level != 'M' && *ec_level != 'Q' && *ec_level != 'H') {
        printf("Error: Invalid EC level '%c'. Choose from L, M, Q, or H.\n", *ec_level);
        return PARSE_ERR_BAD_VALUE;
    }

    //valid configuration implemented check
    const RS_Block_Info *info = get_block_info(*version, *ec_level);
    if (info == NULL) {
        printf("Error: Version %d-%c not yet implemented.\n", *version, *ec_level);
        return PARSE_ERR_NOT_IMPLEMENTED;
    }

    //message character out of bounds recommendation
    int max_characters = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) - 2;
    int msg_len = (int)strlen(*message);
    if (msg_len > max_characters) {
        printf("Error: \"%s\" is %d characters, but Version %d-%c only supports %d character payloads.\n", *message, msg_len, *version, *ec_level, max_characters);
        return PARSE_ERR_BAD_VALUE;
    }

    //output filename
    int out_len = (int)strlen(*out_file);
    if (out_len < 5 || strcmp(*out_file + out_len - 4, ".png") != 0) {
        printf("Error: Invalid output filename '%s'. File must end in '.png' extension and be at least one character.\n", *out_file);
        printf("See --help for supported file types.\n");
        return PARSE_ERR_BAD_VALUE;
    }

    //defaults:
    //kernel size
    if (*kernel_size < 3 || *kernel_size % 2 != 1) {
        printf("Warning: Invalid kernel size %d. Defaulting to %d.\n", *kernel_size, DEFAULT_KERNEL_SIZE);
        *kernel_size = DEFAULT_KERNEL_SIZE;
    }

    //dimensions
    if (*out_dim <= MINIMUM_OUTPUT_SIZE) {
        printf("Warning: Invalid output target dimension '%d'. Defaulting to %d.\n", *out_dim, DEFAULT_OUTPUT_SIZE);
        *out_dim = DEFAULT_OUTPUT_SIZE;
    }

    return PARSE_SUCCESS;
}
