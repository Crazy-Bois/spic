CC = gcc
CFLAGS = -O2 -Wall -Wextra -Wno-unused-parameter
CFLAGS += -I/usr/include/x86_64-linux-gnu/ImageMagick-6
CFLAGS += -I/usr/include/ImageMagick-6
CFLAGS += -DMAGICKCORE_HDRI_ENABLE=0
CFLAGS += -DMAGICKCORE_QUANTUM_DEPTH=16
CFLAGS += 

LDFLAGS = -lm -lMagickWand-6.Q16 -lMagickCore-6.Q16 

OBJS_ENC = img_encoder.o wav.o crc32.o
OBJS_DEC = img_decoder.o wav.o crc32.o

all: spic_encode spic_decode

spic_encode: $(OBJS_ENC)
	$(CC) $(OBJS_ENC) $(LDFLAGS) -o spic_encode

spic_decode: $(OBJS_DEC)
	$(CC) $(OBJS_DEC) $(LDFLAGS) -o spic_decode

img_encoder.o: img_encoder.c
	$(CC) $(CFLAGS) -c img_encoder.c

img_decoder.o: img_decoder.c
	$(CC) $(CFLAGS) -c img_decoder.c

wav.o: wav.c
	$(CC) $(CFLAGS) -c wav.c

crc32.o: crc32.c
	$(CC) $(CFLAGS) -c crc32.c

test: all
	convert -size 32x32 gradient:blue-red test.png
	./spic_encode test.png test.wav
	./spic_decode test.wav recovered.png
	@echo "Test complete! Check test.wav and recovered.png"
# Add to your existing Makefile

# Test targets
TEST_IMAGES = test_rgb.png test_rgba.png test_gray.png test_bw.jpg test_plasma.jpg

test-images: $(TEST_IMAGES)

test_rgb.png:
	convert -size 256x256 gradient:blue-red test_rgb.png

test_rgba.png:
	convert -size 256x256 gradient:blue-red -alpha set -channel A -evaluate set 50% test_rgba.png

test_gray.png:
	convert -size 256x256 gradient:gray-black -colorspace Gray test_gray.png

test_bw.jpg:
	convert -size 64x64 xc:white -fill black -draw "circle 32,32 16,32" test_bw.jpg

test_plasma.jpg:
	convert -size 512x512 plasma: -quality 90 test_plasma.jpg

test-basic: test-images
	@echo "=== BASIC FUNCTIONALITY TEST ==="
	@echo "Testing RGB image..."
	@./spic_encode test_rgb.png test_rgb.wav
	@./spic_decode test_rgb.wav test_rgb_decoded.png
	@echo "Testing RGBA image..."
	@./spic_encode test_rgba.png test_rgba.wav
	@./spic_decode test_rgba.wav test_rgba_decoded.png
	@echo "Testing Grayscale image..."
	@./spic_encode test_gray.png test_gray.wav
	@./spic_decode test_gray.wav test_gray_decoded.png
	@echo "=== TEST COMPLETE ==="
	@ls -la test_*.wav test_*decoded*.png

test-crc: test-images
	@echo "=== CRC INTEGRITY TEST ==="
	@echo "Encoding and decoding multiple times..."
	@for i in 1 2 3; do \
		./spic_encode test_rgb.png test_rgb_$$i.wav; \
		./spic_decode test_rgb_$$i.wav test_rgb_decoded_$$i.png; \
	done
	@echo "Checking file sizes..."
	@wc -c test_rgb_*.wav
	@echo "=== CRC TEST COMPLETE ==="

benchmark: test-images
	@echo "=== PERFORMANCE BENCHMARK ==="
	@echo "Testing encode performance..."
	@time ./spic_encode test_plasma.jpg benchmark.wav
	@echo "Testing decode performance..."
	@time ./spic_decode benchmark.wav benchmark_decoded.png
	@echo "=== BENCHMARK COMPLETE ==="

clean-tests:
	rm -f test_*.png test_*.jpg test_*.wav test_*decoded*.png benchmark*.wav benchmark*.png

clean:
	rm -f *.o spic_encode spic_decode *.wav test*.png recovered*.png

.PHONY: all clean test-images test-basic test-crc benchmark clean-tests
