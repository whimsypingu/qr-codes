#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "encode.h"
#include "target.h"
#include "canvas.h"

/*----------------------------------------------------
* PRIVATE FUNCTION PROTOTYPES
*----------------------------------------------------*/
static void print_help(char *argv[]);
// static int check_validity(char *argv[]);

static int parse_args(int argc, char *argv[], 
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
    // if (argc < 6 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
    //     print_help(argv);
    //     return 1;
    // }

    // int valid_status = check_validity(argv);
    // if (valid_status == 1) {
    //     return 1;
    // }

    //parse inputs for use
    // int version = atoi(argv[1]);
    // char ec_level = argv[2][0];
    // const char *src = argv[3]; 
    // const char *text = argv[4];
    // const char *out_file = argv[5];

    int version = 0;
    char ec_level = '\0';
    char *art_file = NULL;
    char *message = NULL;
    char *out_file = NULL;
    int kernel_size = DEFAULT_KERNEL_SIZE;
    int out_dim = DEFAULT_OUTPUT_SIZE;

    int parse_status = parse_args(argc, argv, &version, &ec_level, &art_file, &message, &out_file, &kernel_size, &out_dim);
   
    if (parse_status != 0) {
        print_help(argv);
        return 1;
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

    printf("%d", out_dim);

    return 0;
}


/*====================================================
* PRIVATE FUNCTIONS
*====================================================*/

static void print_help(char *argv[]) {
    printf("\n=== QR Code Generation Help ===\n");
    printf("Usage: %s <version> <ec_level> \"<target_file_path>\" \"<text_to_encode>\" \"<output_file_path>\" [dimension]\n", argv[0]);
    printf("Example: %s 4 H \"logo.png\" \"hello world\" \"output.png\" 300\n\n", argv[0]);

    printf("=== Required Parameters ===\n");
    printf("  <version>                     QR version number. Must be between 1 and 40 (inclusive).\n\n");

    printf("  <ec_level>                    Error Correction level. L recommended for target image generation.\n");
    printf("                                - L : Low\n");
    printf("                                - M : Medium\n");
    printf("                                - Q : Quality\n");
    printf("                                - H : High\n\n");

    printf("  \"<target_file_path>\"        Path to an image asset (.png, .jpg) to read as the target art. Recommended to have a black design on white background.\n\n");

    printf("  \"<text_to_encode>\"          The character data string payload to embed into the QR code.\n");
    printf("                                - Exits if the selected version and ec_level can't accommodate the size of the text.\n\n");

    printf("  \"<output_file_path>\"        Output file path. Must end with a '.png' extension.\n\n");

    printf("=== Optional Parameters ===\n");
    printf("  [kernel_size]                 Kernel size when calculating importance scores of target art pixels.\n");
    printf("                                - Must be a positive odd integer. 5 or 7 is recommended.\n");
    printf("                                - Defaults to %d.\n\n", DEFAULT_KERNEL_SIZE);

    printf("  [dimension]                   Output canvas footprint boundary limit in pixels.\n");
    printf("                                - Includes quiet zone padding.\n");
    printf("                                - If higher versions require larger footprints, dimensions automatically expand.\n");
    printf("                                - Minimum %d and defaults to %d.\n\n", MINIMUM_OUTPUT_SIZE, DEFAULT_OUTPUT_SIZE);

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
static int parse_args(int argc, char *argv[], 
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
            return 2;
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
            return 1;
        }
    }

    // We do this out here so the user can pass flags in absolutely ANY order.
    if (*version == 0 || *ec_level == '\0' || *art_file == NULL || *message == NULL || *out_file == NULL) {
        printf("Error: Missing required configuration flags.\n");
        return 1;
    }

    //version check
    if (*version < 1 || *version > 40) {
        printf("Error: Invalid version '%s'. QR versions must be between 1 and 40.\n", *version);
        return 1;
    }

    //ec check
    if (*ec_level != 'L' && *ec_level != 'M' && *ec_level != 'Q' && *ec_level != 'H') {
        printf("Error: Invalid EC level '%c'. Choose from L, M, Q, or H.\n", *ec_level);
        return 1;
    }

    //valid configuration implemented check
    const RS_Block_Info *info = get_block_info(*version, *ec_level);
    if (info == NULL) {
        printf("Error: Version %d-%c not yet implemented.\n", *version, *ec_level);
        return 1;
    }

    //message character out of bounds recommendation
    int max_characters = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) - 2;
    int msg_len = (int)strlen(*message);
    if (msg_len > max_characters) {
        printf("Error: \"%s\" is %d characters, but Version %d-%c only supports %d character payloads.\n", *message, msg_len, *version, *ec_level, max_characters);
        return 1;
    }

    //output filename
    int out_len = (int)strlen(*out_file);
    if (out_len < 5 || strcmp(*out_file + out_len - 4, ".png") != 0) {
        printf("Error: Invalid output filename '%s'. File must end in '.png' extension and be at least one character.\n", *out_file);
        printf("See --help for supported file types.\n");
        return 1;
    }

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

    return 0;
}


// /**
//  * @brief Analyze given version and EC level and abort if malformed.
//  */
// static int check_validity(char *argv[]) {
//     //invalid version
//     int version = atoi(argv[1]);
//     if (version < 1 || version > 40) {
//         printf("Error: Invalid version '%s'. QR versions must be between 1 and 40.\n", argv[1]);
//         return 1;
//     }

//     //invalid ec level
//     char ec_level = argv[2][0]; 
//     if (ec_level != 'L' && ec_level != 'M' && ec_level != 'Q' && ec_level != 'H') {
//         printf("Error: Invalid EC level '%s'. Choose from L, M, Q, or H.\n", argv[2]);
//         return 1;
//     }
    
//     //valid configuration implemented check
//     const RS_Block_Info *info = get_block_info(version, ec_level);

//     if (info == NULL) {
//         printf("Error: Version %d-%c not yet implemented.\n", version, ec_level);
//         printf("See --help for available configurations.\n");
//         return 1;
//     }

//     //character out of bounds recommendation
//     int max_characters = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) - 2;
//     const char *text = argv[4];

//     int text_len = (int)strlen(text);
//     if (text_len > max_characters) {
//         printf("Error: \"%s\" is %d characters, but Version %d-%c only supports %d character payloads.\n", text, text_len, version, ec_level, max_characters);
//         printf("See --help for available configurations.\n");
//         return 1;
//     }

//     //output filename
//     const char *out_file = argv[5];
//     int out_file_len = (int)strlen(out_file);
//     if (out_file_len < 5 || strcmp(out_file + out_file_len - 4, ".png") != 0) {
//         printf("Error: Invalid output filename '%s'. File must end in '.png' extension.\n", out_file);
//         printf("See --help for supported file types.\n");
//         return 1;
//     }

//     return 0;
// }

// /**
//  * @brief Check optional fields.
//  */
// static void parse_optional(int argc, char *argv[], int *kernel_size, int *out_dim) {
//     if (argc >= 7) {
//         int parsed_dim = atoi(argv[6]);
//         if (parsed_dim <= MINIMUM_OUTPUT_SIZE) {
//             printf("Warning: Invalid output target dimension '%s'. Defaulting to 300px.\n", argv[5]);
//             *out_dim = DEFAULT_OUTPUT_SIZE;
//         } else {
//             *out_dim = parsed_dim;
//         } 
//     } else {
//         *out_dim = DEFAULT_OUTPUT_SIZE;
//     }
// }
