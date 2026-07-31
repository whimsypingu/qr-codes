if [[ "$OSTYPE" == "msys" || "$OSTYPE" == "cygwin" || "$OSTYPE" == "win32" ]]; then
    BINARY="./qr.exe"
else
    BINARY="./qr"
fi

#exit status codes
STATUS_SUCCESS=0
STATUS_FAILURE=1

#arguments
OUTPUT_DIR="tests/outputs"

echo "Cleaning and preparing output folder: $OUTPUT_DIR"
rm -rf "$OUTPUT_DIR"
mkdir -p "$OUTPUT_DIR"

#track total failures and successes
PASSED_COUNT=0
FAILED_COUNT=0

echo
echo "======================================================="
echo "  Running Edge-Case and Invalid Argument Tests"
echo "======================================================="
echo

TEST_CASES=(
    "$STATUS_SUCCESS ||| Valid short flags |||              -v 1 -l L -a target_image.png -m x -o tests/outputs/short_flags.png -k 3 -d 200"
    "$STATUS_SUCCESS ||| Valid long flags |||              --version 1 --ec_level L --art target_image.png --message x --output tests/outputs/long_flags.png --kernel 3 --dimension 200"
    "$STATUS_SUCCESS ||| Explicit help long flag |||        --help"
    "$STATUS_SUCCESS ||| Explicit help short flag |||       -h"
    "$STATUS_SUCCESS ||| Help flag with arguments |||       --version 1 --ec_level X --art target_image.png --message x --output tests/outputs/fail.png --help"    

    "$STATUS_FAILURE ||| Missing art file |||               --version 1 --ec_level L --message x --output tests/outputs/fail.png"
    "$STATUS_FAILURE ||| Missing message payload |||        --version 1 --ec_level L --art target_image.png --output tests/outputs/fail.png"
    "$STATUS_FAILURE ||| Missing output file |||            --version 1 --ec_level L --art target_image.png --message x"
    "$STATUS_FAILURE ||| Invalid version < 1 |||            --version 0 --ec_level L --art target_image.png --message x --output tests/outputs/fail.png"
    "$STATUS_FAILURE ||| Invalid version > 40 |||           --version 41 --ec_level L --art target_image.png --message x --output tests/outputs/fail.png"
    "$STATUS_FAILURE ||| Invalid EC level |||               --version 1 --ec_level X --art target_image.png --message x --output tests/outputs/fail.png"
    "$STATUS_FAILURE ||| Invalid output file |||            --version 1 --ec_level X --art target_image.png --message x --output tests/outputs/fail.jpg"

    "$STATUS_SUCCESS ||| Invalid small kernel |||           --version 1 --ec_level L --art target_image.png --message x --output tests/outputs/small_kernel.png --kernel 0"
    "$STATUS_SUCCESS ||| Invalid even kernel |||            --version 1 --ec_level L --art target_image.png --message x --output tests/outputs/even_kernel.png --kernel 6"
    "$STATUS_SUCCESS ||| Invalid small dimensions |||       --version 1 --ec_level L --art target_image.png --message x --output tests/outputs/small_dimension.png --dimension 0"
    "$STATUS_SUCCESS ||| Useless flags |||                  --version 1 -x --ec_level L -y --art target_image.png -z --message x --output tests/outputs/useless_flags.png"
)

for CASE in "${TEST_CASES[@]}"; do
    #parse components using custom ||| delimiter
    EXPECTED_EXIT=$(echo "$CASE" | awk -F ' \\|\\|\\| ' '{print $1}')
    TEST_NAME=$(echo "$CASE" | awk -F ' \\|\\|\\| ' '{print $2}')
    TEST_ARGS=$(echo "$CASE" | awk -F ' \\|\\|\\| ' '{print $3}')

    #format print the test case
    printf "Testing: %-32s ... " "$TEST_NAME"

    #run the command
    set +e
    eval "$BINARY $TEST_ARGS" > /dev/null 2>&1
    EXIT_CODE=$?
    set -e

    #evaluate exit code
    if [ $EXIT_CODE -eq $EXPECTED_EXIT ]; then
        echo "PASSED (Exited with expected code $EXPECTED_EXIT)"
        PASSED_COUNT=$((PASSED_COUNT + 1))
    else
        echo "CRITICAL FAILURE: Expected exit code $EXPECTED_EXIT, but got $EXIT_CODE instead"
        FAILED_COUNT=$((FAILED_COUNT + 1))
    fi
done

echo
echo "============================================================"
echo "TEST SUITE SUMMARY"
echo "  Passed: $PASSED_COUNT"
echo "  Failed: $FAILED_COUNT"
echo "============================================================"

if [ "$FAILED_COUNT" -gt 0 ]; then
    exit 1
else
    exit 0
fi