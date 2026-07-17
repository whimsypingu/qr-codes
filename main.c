#include <stdio.h>
#include <stdlib.h>
#include "encode.h"
#include "target.h"
#include "canvas.h"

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
    
    //image processing
    Target *target = build_target(version, "logo.png");

    //encode into bitstream
    QR *qr = generate_qr(version, text, target);

    print_canvas(qr, target);

    //memory management
    free_target(target);
    free_qr(qr);

    return 0;
}
