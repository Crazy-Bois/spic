#ifndef SPIC_COMMON_H
#define SPIC_COMMON_H

#include <stdint.h>

#define SAMPLE_RATE 44100
#define BIT_TONE_MS 5
#define FREQ_0 1200.0
#define FREQ_1 2200.0

#define PROTOCOL_VERSION 3
#define PREAMBLE_BYTE 0xAA
#define PREAMBLE_LEN 4
#define END_MARK 0x55

#define CHUNK_SIZE 65536
#define BUFFER_SAMPLES 44100

typedef enum {
    FORMAT_GRAY = 1,
    FORMAT_RGB = 2,
    FORMAT_RGBA = 3
} ImageFormat;

#endif
