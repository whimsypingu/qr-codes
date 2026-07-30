if [[ "$OSTYPE" == "msys" || "$OSTYPE" == "cygwin" || "$OSTYPE" == "win32" ]]; then
    BINARY="./qr.exe"
else
    BINARY="./qr"
fi

ECC_LEVELS=("L" "M" "Q" "H")
FIXED_PAYLOAD="X"
OUTPUT_DIR="tests/outputs"

echo "Cleaning and preparing output folder: $OUTPUT_DIR"
rm -rf "$OUTPUT_DIR"
mkdir -p "$OUTPUT_DIR"

PASSED_COUNT=0
SKIPPED_COUNT=0
FAILED_COUNT=0

echo "======================================================="
echo "  Running Full Matrix Test (Versions 1-40 x L/M/Q/H)"
echo "======================================================="

for V in {1..40}; do
    for E in "${ECC_LEVELS[@]}"; do
        OUT_FILE="$OUTPUT_DIR/qr_v${V}_${E}.png"

        set +e
        $BINARY --version "$V" --ec_level "$E" --art "target_image.png" --message "$FIXED_PAYLOAD" --output "$OUT_FILE" > /dev/null 2>&1
        EXIT_CODE=$?
        set -e

        if [ $EXIT_CODE -eq 0 ]; then
            if [ -s "$OUT_FILE" ]; then
                echo "Version $V-$E: IMPLEMENTED and SUCCESS"
                PASSED_COUNT=$((PASSED_COUNT + 1))
            else
                echo "Version $V-$E: FAILED (Exit 0 but file missing/empty)"
                FAILED_COUNT=$((FAILED_COUNT + 1))
            fi
        elif [ $EXIT_CODE -eq 2 ]; then
            echo "Version $V-$E: Skipped (Not yet implemented)"
            SKIPPED_COUNT=$((SKIPPED_COUNT + 1))
        else
            echo "Version $V-$E: CRITICAL FAILURE (Exited with code $EXIT_CODE)"
            FAILED_COUNT=$((FAILED_COUNT + 1))
        fi
    done

    echo
done

echo "============================================================"
echo "TEST SUITE SUMMARY"
echo "  Passed: $PASSED_COUNT"
echo "  Skipped: $SKIPPED_COUNT"
echo "  Failed: $FAILED_COUNT"
echo "============================================================"

if [ "$FAILED_COUNT" -gt 0 ]; then
    exit 1
else
    exit 0
fi