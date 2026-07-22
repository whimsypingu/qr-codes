#include <stdio.h>
#include <stdlib.h>
#include "encode.h"
#include "target.h"
#include "canvas.h"

int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("Usage: %s <version_number> <ec_level> \"<text_to_encode>\"\n", argv[0]);
        printf("Example: %s 2 H \"hello world\"\n", argv[0]);
        return 1;
    }

    //version number
    int version = atoi(argv[1]);
    if (version < 1 || version > 40) {
        printf("Error: Invalid version '%s'. QR versions must be between 1 and 40.\n", argv[1]);
        return 1;
    }
    
    //ec level
    char ec_level = argv[2][0]; 
    if (ec_level != 'L' && ec_level != 'M' && ec_level != 'Q' && ec_level != 'H') {
        printf("Error: Invalid EC level '%s'. Choose from L, M, Q, or H.\n", argv[2]);
        return 1;
    }

    //input text
    const char *text = argv[3];

    //confirm inputs to the console
    printf("Generating QR Code:\n");
    printf("  - Version:    %d\n", version);
    printf("  - EC Level:   %c\n", ec_level);
    printf("  - Data Payload: \"%s\"\n\n", text);

    //image processing
    Target *target = build_target(version, "logo.png");

    //encode into bitstream
    QR *qr = generate_qr(version, ec_level, text, target);

    print_canvas(qr, target);

    //memory management
    free_target(target);
    free_qr(qr);

    return 0;
}
