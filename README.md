# QR Code Generator

[![Latest Release](https://img.shields.io/github/v/release/whimsypingu/qr-codes?label=Latest%20Release&color=brightgreen)](https://github.com/YOUR_GITHUB_USERNAME/YOUR_REPO_NAME/releases/latest)

Simple dependency-free program that generates functional QR codes and embeds a target image silhouette into the pixels of the code, while maintaining scanner readability.

| Target Image (`target_image.png`) | Generated QR Code (`output_image.png`) |
| :---: | :---: |
| <img src="target_image.png" width="250" style="background-color:white"/> | <img src="output_image.png" width="250"/> |

```
./qr -v 7 -l L -a "target_image.png" -m "https://github.com/whimsypingu/scuttle-it" -o "output_image.png" -k 3
```


## Algorithm:

1. First builds the basic components for a standard QR code given the version, error correction level, and message. This involves finder patterns, timing strips, alignment squares, and version information.

2. Prepares the data by converting to a binary sequence using byte-encoding, padding the data bytes, and calculates Reed-Solomon parity bytes. Separates the data into blocks based on the version and error correction level.

3. Scales the target art image to match the output QR size and uses a kernel sweep to calculate importance scores for each pixel.

4. Temporarily places the data onto the canvas using the interleaved zig-zag pattern. Applies the standard 8 masks, and instead selects the optimal mask based on how much cumulative score can be erased by fixing the data bytes.

5. Selects the optimal mask, and then applies the byte-wise mask to fix data bytes. Re-calculates the error correction bytes and prepares data again.

6. Places data back onto the canvas, applies the optimal mask, and then fixes as many error correction bytes as possible without losing readability.


## Options:

```
-h, --help          Help

-v, --version       QR version number (1-40)
-l, --ec_level      Error correction level (L, M, Q, H)
-a, --art           Path to target image asset
-m, --message       Payload
-o, --output        Path to output file (must end in .png)

-k, --kernel        Kernel size for target image scoring
-d, --dimension     Output boundary limit in pixels
```


## Recommendations:

Since I didn't make a solver to reverse engineer the parity bytes (so that we could possible fix the error correction bytes first, and then calculate a combination of data bytes that would fit that), I recommend using a **high version number** and **low error correction level**. This will result in most of the QR code being data bytes, which are easily fixed, and half of the remaining error correction bytes are then destroyed, which still covers most of the canvas.

Additionally, a kernel size that roughly scales with the version number will also help. When version<=7, I think kernel size of 3 looks pretty good. It also depends on the target image.