#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <wand/MagickWand.h>
#include "wav.h"
#include "spic_common.h"
#include "crc32.h"

#define PI 3.141592653589793


static void *safe_malloc(size_t size) {
    if (size == 0) return NULL;
    void *ptr = malloc(size);
    if (!ptr && size > 0) {
        fprintf(stderr, "Memory allocation failed (%zu bytes)\n", size);
        exit(1);
    }
    return ptr;
}


static double goertzel(int16_t *samples, int pos, int n, double freq) {
    double w = 2.0 * PI * freq / SAMPLE_RATE;
    double cosw = cos(w);
    double coeff = 2.0 * cosw;
    
    double q0 = 0, q1 = 0, q2 = 0;
    
    for (int i = 0; i < n; i++) {
        q0 = coeff * q1 - q2 + samples[pos + i];
        q2 = q1;
        q1 = q0;
    }
    return q1*q1 + q2*q2 - q1*q2*coeff;
}


static int read_bit(int16_t *samples, int pos, int symbol) {
    double e0 = goertzel(samples, pos, symbol, FREQ_0);
    double e1 = goertzel(samples, pos, symbol, FREQ_1);
    return (e1 > e0) ? 1 : 0;
}


static uint8_t read_byte(int16_t *samples, int *pos, int symbol) {
    uint8_t byte = 0;
    for (int i = 0; i < 8; i++) {
        byte = (byte << 1) | read_bit(samples, *pos, symbol);
        *pos += symbol;
    }
    return byte;
}


static uint32_t read_uint32(int16_t *samples, int *pos, int symbol) {
    uint32_t val = 0;
    for (int i = 0; i < 4; i++) {
        val = (val << 8) | read_byte(samples, pos, symbol);
    }
    return val;
}

int main(int argc, char **argv) {
    printf("=== SPIC ULTIMATE DECODER ===\n");
    
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input.wav> <output_image>\n", argv[0]);
        fprintf(stderr, "Example: %s transmission.wav recovered.png\n", argv[0]);
        return 1;
    }
    
    printf("[1/5] Reading WAV file: %s\n", argv[1]);
    

    uint32_t total_samples, sample_rate;
    int16_t *samples = wav_read(argv[1], &total_samples, &sample_rate);
    if (!samples) {
        fprintf(stderr, "Failed to read WAV file\n");
        return 1;
    }
    
    printf("    Samples: %u (%.1f seconds)\n", 
           total_samples, (double)total_samples / sample_rate);
    
    if (sample_rate != SAMPLE_RATE) {
        fprintf(stderr, "Error: Wrong sample rate (%u Hz, expected %d Hz)\n",
                sample_rate, SAMPLE_RATE);
        free(samples);
        return 1;
    }
    
    int symbol = SAMPLE_RATE * BIT_TONE_MS / 1000;
    printf("    Symbol length: %d samples\n", symbol);
    

    printf("[2/5] Finding preamble...\n");
    int pos = 0;
    int preamble_found = 0;
    
    for (int start = 0; start < total_samples - 100 * symbol; start++) {
        int valid = 1;
        int test_pos = start;
        
        for (int i = 0; i < PREAMBLE_LEN; i++) {
            uint8_t byte = 0;
            for (int j = 0; j < 8; j++) {
                if (test_pos + symbol > total_samples) {
                    valid = 0;
                    break;
                }
                byte = (byte << 1) | read_bit(samples, test_pos, symbol);
                test_pos += symbol;
            }
            if (byte != PREAMBLE_BYTE) {
                valid = 0;
                break;
            }
        }
        
        if (valid) {
            pos = start + PREAMBLE_LEN * 8 * symbol;
            preamble_found = 1;
            printf("    Preamble found at sample %d\n", start);
            break;
        }
    }
    
    if (!preamble_found) {
        fprintf(stderr, "Error: Preamble not found\n");
        free(samples);
        return 1;
    }
    

    printf("[3/5] Reading header...\n");
    
    uint32_t version = read_uint32(samples, &pos, symbol);
    if (version != PROTOCOL_VERSION) {
        fprintf(stderr, "Error: Protocol version mismatch (got %u, expected %u)\n",
                version, PROTOCOL_VERSION);
        free(samples);
        return 1;
    }
    
    ImageFormat format = read_uint32(samples, &pos, symbol);
    uint32_t width = read_uint32(samples, &pos, symbol);
    uint32_t height = read_uint32(samples, &pos, symbol);
    uint32_t channels = read_uint32(samples, &pos, symbol);
    

    uint32_t size_high = read_uint32(samples, &pos, symbol);
    uint32_t size_low = read_uint32(samples, &pos, symbol);
    uint64_t data_size = ((uint64_t)size_high << 32) | size_low;
    
    printf("    Image: %ux%u, %d channels, %llu bytes\n",
           width, height, channels, (unsigned long long)data_size);
    

    if (width == 0 || height == 0 || width > 100000 || height > 100000) {
        fprintf(stderr, "Error: Invalid image dimensions\n");
        free(samples);
        return 1;
    }
    
    if (data_size != (uint64_t)width * height * channels) {
        fprintf(stderr, "Error: Data size mismatch\n");
        free(samples);
        return 1;
    }
    
 
    printf("[4/5] Decoding pixel data...\n");
    uint8_t *pixels = safe_malloc(data_size);
    
    for (uint64_t i = 0; i < data_size; i++) {
        pixels[i] = read_byte(samples, &pos, symbol);
        

        if (data_size > 1000000 && i % (data_size / 100) == 0) {
            int percent = (int)((i * 100) / data_size);
            printf("\r    Progress: %d%%", percent);
            fflush(stdout);
        }
    }
    printf("\r    Progress: 100%%\n");
    

    uint32_t received_crc = read_uint32(samples, &pos, symbol);
    uint32_t calculated_crc = spic_crc32(pixels, data_size);  
    
    if (received_crc != calculated_crc) {
        fprintf(stderr, "Error: CRC mismatch (got 0x%08X, expected 0x%08X)\n",
                received_crc, calculated_crc);
        free(pixels);
        free(samples);
        return 1;
    }
    

    uint8_t end_marker = read_byte(samples, &pos, symbol);
    if (end_marker != END_MARK) {
        fprintf(stderr, "Warning: End marker not found (got 0x%02X)\n", end_marker);
    }
    
    free(samples);
    

    printf("[5/5] Creating image: %s\n", argv[2]);
    
    MagickWandGenesis();
    MagickWand *wand = NewMagickWand();
    

    MagickSetImageDepth(wand, 8);
    MagickSetSize(wand, width, height);
    

    const char *map;
    StorageType storage = CharPixel;
    
    switch (format) {
        case FORMAT_GRAY:
            map = "I";
            MagickSetImageColorspace(wand, GRAYColorspace);
            break;
        case FORMAT_RGB:
            map = "RGB";
            MagickSetImageColorspace(wand, sRGBColorspace);
            break;
        case FORMAT_RGBA:
            map = "RGBA";
            MagickSetImageColorspace(wand, sRGBColorspace);
            MagickSetImageAlphaChannel(wand, ActivateAlphaChannel);
            break;
        default:
            fprintf(stderr, "Error: Unknown image format %d\n", format);
            free(pixels);
            DestroyMagickWand(wand);
            MagickWandTerminus();
            return 1;
    }
    

    MagickReadImage(wand, "xc:black");
    MagickSetImageExtent(wand, width, height);
    MagickImportImagePixels(wand, 0, 0, width, height, map, storage, pixels);
    

    char *dot = strrchr(argv[2], '.');
    if (dot && strcmp(dot + 1, "pgm") == 0) {

        MagickSetImageFormat(wand, "pgm");
        MagickSetImageDepth(wand, 8);
    } else if (dot) {
        MagickSetImageFormat(wand, dot + 1);
    }
    

    if (MagickWriteImage(wand, argv[2]) == MagickFalse) {
        fprintf(stderr, "Failed to write image\n");
    }
    

    free(pixels);
    DestroyMagickWand(wand);
    MagickWandTerminus();
    
    printf("\n✅ DECODING COMPLETE!\n");
    printf("   Output: %s (%ux%u, %d channels)\n", 
           argv[2], width, height, channels);
    printf("   CRC: 0x%08X ✓\n", calculated_crc);
    
    return 0;
}
