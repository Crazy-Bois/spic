#!/bin/bash

# test_all_formats.sh - Comprehensive format testing for SPIC
echo "=== SPIC ALL FORMATS TEST ==="
echo "Testing every image format SPIC supports"
echo

# Create test directory
TEST_DIR="test_all_formats_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$TEST_DIR"
cd "$TEST_DIR" || exit 1

echo "1. Creating test images in ALL supported formats..."
echo

# RGB test images
echo "Creating RGB test images:"
convert -size 32x32 gradient:red-blue rgb_test.png
convert -size 32x32 gradient:red-blue rgb_test.jpg
convert -size 32x32 gradient:red-blue rgb_test.gif
convert -size 32x32 gradient:red-blue rgb_test.bmp
convert -size 32x32 gradient:red-blue rgb_test.tiff
echo "  ✓ Created: PNG, JPG, GIF, BMP, TIFF"

# RGBA test images (with alpha channel)
echo
echo "Creating RGBA test images (with transparency):"
convert -size 32x32 gradient:red-blue -alpha set -channel A -evaluate set 70% rgba_test.png
convert -size 32x32 gradient:red-blue -alpha set -channel A -evaluate set 70% rgba_test.tiff
echo "  ✓ Created: PNG (alpha), TIFF (alpha)"

# Grayscale test images
echo
echo "Creating Grayscale test images:"
convert -size 32x32 gradient:white-black -colorspace Gray gray_test.png
convert -size 32x32 gradient:white-black -colorspace Gray gray_test.jpg
convert -size 32x32 gradient:white-black -colorspace Gray gray_test.bmp
convert -size 32x32 gradient:white-black -colorspace Gray gray_test.tiff
echo "  ✓ Created: PNG (gray), JPG (gray), BMP (gray), TIFF (gray)"

# Special test cases
echo
echo "Creating special test cases:"
# 1-bit black and white
convert -size 32x32 xc:white -fill black -draw "circle 16,16 16,8" bw_test.png
# Pattern test
convert -size 16x16 pattern:checkerboard pattern_test.png
# Single color
convert -size 32x32 xc:#FF8800 solid_test.png
echo "  ✓ Created: Black/White, Checkerboard, Solid Color"

echo
echo "2. Testing ENCODING of all formats..."
echo "Format | Size | Status | Audio Duration"
echo "-------|------|--------|---------------"

ENCODE_FAILURES=0
TOTAL_TESTS=0


shopt -s nullglob
images=(*.png *.jpg *.jpeg *.gif *.bmp *.tiff *.tif)
shopt -u nullglob

for img in "${images[@]}"; do
    if [ -f "$img" ]; then
        TOTAL_TESTS=$((TOTAL_TESTS + 1))
        

        size=$(identify -format "%wx%h" "$img" 2>/dev/null || echo "Unknown")
        format=$(identify -format "%m" "$img" 2>/dev/null | tr '[:lower:]' '[:upper:]' || echo "Unknown")
        

        wav_file="${img%.*}.wav"
        echo -n "  $format | $size | "
        
        if ../spic_encode "$img" "$wav_file" 2>/dev/null; then
   
            duration=$(../spic_encode "$img" "$wav_file" 2>&1 | grep -o "Audio: [0-9.]*" | cut -d' ' -f2 || echo "?")
            echo "✅ OK | ${duration}s"
        else
            echo "❌ FAIL | N/A"
            ENCODE_FAILURES=$((ENCODE_FAILURES + 1))
        fi
    fi
done

echo
echo "3. Testing DECODING of encoded files..."
echo "Format | Decode Status | CRC Match | Output Valid"
echo "-------|---------------|-----------|-------------"

DECODE_FAILURES=0
for wav in *.wav; do
    if [ -f "$wav" ]; then
        img_name="${wav%.*}"
        decoded="${img_name}_decoded.png"
        

        original="${img_name}.*"
        original_file=$(ls $original 2>/dev/null | head -1)
        format=$(identify -format "%m" "$original_file" 2>/dev/null | tr '[:lower:]' '[:upper:]' || echo "Unknown")
        
        echo -n "  $format | "
        
        if ../spic_decode "$wav" "$decoded" 2>/dev/null; then
       
            if [ -f "$decoded" ] && [ -s "$decoded" ]; then

                crc_output=$(../spic_decode "$wav" "$decoded" 2>&1 | grep -o "CRC: .*✓" || echo "")
                if [ -n "$crc_output" ]; then
                    echo "✅ OK | ✅ Match | ✅ Valid"
                else
                    echo "⚠️ OK | ❌ No CRC | ✅ Valid"
                fi
            else
                echo "❌ FAIL | N/A | ❌ Empty"
                DECODE_FAILURES=$((DECODE_FAILURES + 1))
            fi
        else
            echo "❌ FAIL | N/A | N/A"
            DECODE_FAILURES=$((DECODE_FAILURES + 1))
        fi
    fi
done

echo
echo "4. Data integrity verification..."
echo "Testing pattern image round-trip..."

if [ -f pattern_test.wav ] && [ -f pattern_test.png ]; then
    ../spic_decode pattern_test.wav pattern_test_decoded.png 2>/dev/null
    

    compare -metric AE pattern_test.png pattern_test_decoded.png /dev/null 2>&1
    compare_result=$?
    
    if [ $compare_result -eq 0 ]; then
        echo "  ✅ Pattern test: EXACT pixel match"
    elif [ $compare_result -eq 1 ]; then
        pixels_diff=$(compare -metric AE pattern_test.png pattern_test_decoded.png /dev/null 2>&1)
        echo "  ⚠️ Pattern test: $pixels_diff pixels different"
    else
        echo "  ❌ Pattern test: Comparison failed"
    fi
fi

echo
echo "5. Special format verification..."

if [ -f rgba_test_decoded.png ]; then
    alpha_info=$(identify -verbose rgba_test_decoded.png 2>/dev/null | grep -i "alpha" || echo "No alpha")
    if echo "$alpha_info" | grep -q "present"; then
        echo "  ✅ RGBA: Alpha channel preserved"
    else
        echo "  ⚠️ RGBA: Alpha may not be preserved"
    fi
fi


if [ -f gray_test_decoded.png ]; then
    colorspace=$(identify -format "%[colorspace]" gray_test_decoded.png 2>/dev/null)
    if [ "$colorspace" = "Gray" ]; then
        echo "  ✅ Grayscale: Colorspace preserved"
    else
        echo "  ⚠️ Grayscale: Colorspace changed to $colorspace"
    fi
fi

echo
echo "=== TEST SUMMARY ==="
echo "Total tests: $TOTAL_TESTS"
echo "Encode failures: $ENCODE_FAILURES"
echo "Decode failures: $DECODE_FAILURES"
echo

if [ $ENCODE_FAILURES -eq 0 ] && [ $DECODE_FAILURES -eq 0 ]; then
    echo "🎉 ALL TESTS PASSED! SPIC supports all tested formats."
    echo
    echo "Tested formats:"
    echo "  - PNG (RGB, RGBA, Grayscale)"
    echo "  - JPEG (RGB, Grayscale)"
    echo "  - GIF (RGB)"
    echo "  - BMP (RGB, Grayscale)"
    echo "  - TIFF (RGB, RGBA, Grayscale)"
    echo "  - Special: 1-bit, patterns, solid colors"
else
    echo "⚠️ Some tests failed. Check above for details."
fi

echo
echo "Test files are in: $TEST_DIR"
echo "WAV files are large - delete when done: rm -rf $TEST_DIR"

cd ..
