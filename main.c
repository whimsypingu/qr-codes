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
static int check_validity(char *argv[]);
static void parse_optional(int argc, char *argv[], int *out_dim);


/*====================================================
* MAIN
*====================================================*/
int main(int argc, char *argv[]) {
    if (argc < 6 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_help(argv);
        return 1;
    }

    int valid_status = check_validity(argv);
    if (valid_status == 1) {
        return 1;
    }

    //parse inputs for use
    int version = atoi(argv[1]);
    char ec_level = argv[2][0];
    const char *src = argv[3]; 
    const char *text = argv[4];
    const char *out_file = argv[5];

    int out_dim = 0;
    parse_optional(argc, argv, &out_dim);
    
    //confirm inputs to the console
    printf("Generating QR Code:\n");
    printf("  - Version:    %d\n", version);
    printf("  - EC Level:   %c\n", ec_level);
    printf("  - Source file: \"%s\"\n", src);
    printf("  - Data Payload: \"%s\"\n", text);
    printf("  - Output file: \"%s\"\n\n", out_file);

    //image processing
    Target *target = build_target(version, src); //"C:/Projects/qrcodes/logo.png");//"logo.png");

    //encode into bitstream
    QR *qr = generate_qr(version, ec_level, text, target);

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
 * @brief Analyze given version and EC level and abort if malformed.
 */
static int check_validity(char *argv[]) {
    //invalid version
    int version = atoi(argv[1]);
    if (version < 1 || version > 40) {
        printf("Error: Invalid version '%s'. QR versions must be between 1 and 40.\n", argv[1]);
        return 1;
    }

    //invalid ec level
    char ec_level = argv[2][0]; 
    if (ec_level != 'L' && ec_level != 'M' && ec_level != 'Q' && ec_level != 'H') {
        printf("Error: Invalid EC level '%s'. Choose from L, M, Q, or H.\n", argv[2]);
        return 1;
    }
    
    //valid configuration implemented check
    const RS_Block_Info *info = get_block_info(version, ec_level);

    if (info == NULL) {
        printf("Error: Version %d-%c not yet implemented.\n", version, ec_level);
        printf("See --help for available configurations.\n");
        return 1;
    }

    //character out of bounds recommendation
    int max_characters = (info->g1_blocks * info->g1_data_bytes) + (info->g2_blocks * info->g2_data_bytes) - 2;
    const char *text = argv[4];

    int text_len = (int)strlen(text);
    if (text_len > max_characters) {
        printf("Error: \"%s\" is %d characters, but Version %d-%c only supports %d character payloads.\n", text, text_len, version, ec_level, max_characters);
        printf("See --help for available configurations.\n");
        return 1;
    }

    //output filename
    const char *out_file = argv[5];
    int out_file_len = (int)strlen(out_file);
    if (out_file_len < 5 || strcmp(out_file + out_file_len - 4, ".png") != 0) {
        printf("Error: Invalid output filename '%s'. File must end in '.png' extension.\n", out_file);
        printf("See --help for supported file types.\n");
        return 1;
    }

    return 0;
}

/**
 * @brief Check optional fields.
 */
static void parse_optional(int argc, char *argv[], int *out_dim) {
    if (argc >= 7) {
        int parsed_dim = atoi(argv[6]);
        if (parsed_dim <= MINIMUM_OUTPUT_SIZE) {
            printf("Warning: Invalid output target dimension '%s'. Defaulting to 300px.\n", argv[5]);
            *out_dim = DEFAULT_OUTPUT_SIZE;
        } else {
            *out_dim = parsed_dim;
        } 
    } else {
        *out_dim = DEFAULT_OUTPUT_SIZE;
    }
}
