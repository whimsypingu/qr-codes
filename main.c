#include "canvas.h"
#include "encode.h"


int main() {

    QR qr = build();
    print_qr(&qr);

    const char *message = "hello world";
    Bitstream stream = encode(message);
    print_bitstream(&stream);

    return 0;
}