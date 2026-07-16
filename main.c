#include <stdio.h>
#include <stdlib.h>
#include "canvas.h"
#include "encode.h"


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
    printf("\n");
    print_reserved(qr);

    export_to_pbm(qr, "test_qr");

    return 0;
}