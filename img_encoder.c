#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <unistd.h>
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

static void emit_bit(int bit, int16_t *buffer, int *idx, WavWriter *wav) {
    int tone = SAMPLE_RATE * BIT_TONE_MS / 1000;
    double freq = bit ? FREQ_1 : FREQ_0;
    
    for (int i = 0; i < tone; i++) {
        double t = (double)i / SAMPLE_RATE;
        buffer[(*idx)++] = (int16_t)(30000 * sin(2 * PI * freq * t));
        
        if (*idx >= BUFFER_SAMPLES) {
            wav_writer_write(wav, buffer, *idx);
            *idx = 0;
        }
    }
}

static void emit_byte(uint8_t b, int16_t *buffer, int *idx, WavWriter *wav) {
    for (int i = 7; i >= 0; i--) {
        emit_bit((b >> i) & 1, buffer, idx, wav);
    }
}

static void emit_uint32(uint32_t val, int16_t *buffer, int *idx, WavWriter *wav) {
    for (int i = 24; i >= 0; i -= 8) {
        emit_byte((val >> i) & 0xFF, buffer, idx, wav);
    }
}

int main(int argc, char **argv) {
    printf("=== SPIC ULTIMATE ENCODER ===\n");
    printf("WARNING: Raw audio mode - WAV files will be LARGE!\n\n");
    
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input_image> <output.wav>\n", argv[0]);
        fprintf(stderr, "Example: %s photo.jpg transmission.wav\n", argv[0]);
        return 1;
    }

    MagickWandGenesis();
    
    printf("[1/5] Loading image: %s\n", argv[1]);
    
    MagickWand *wand = NewMagickWand();
    if (!wand) {
        fprintf(stderr, "Failed to create MagickWand\n");
        MagickWandTerminus();
        return 1;
    }

    if (MagickReadImage(wand, argv[1]) == MagickFalse) {
        fprintf(stderr, "Failed to read image: %s\n", argv[1]);
        

        ExceptionType severity;
        char *description = MagickGetException(wand, &severity);
        fprintf(stderr, "ImageMagick error: %s (severity: %d)\n",
                description ? description : "Unknown error", severity);
        if (description) MagickRelinquishMemory(description);
        
        DestroyMagickWand(wand);
        MagickWandTerminus();
        return 1;
    }
    
    size_t width = MagickGetImageWidth(wand);
    size_t height = MagickGetImageHeight(wand);
    char *format = MagickGetImageFormat(wand);
    
    printf("    Size: %zux%zu pixels\n", width, height);
    printf("    Original format: %s\n", format);
    
    ImageFormat img_format;
    int channels;
    int has_alpha = 0;

    has_alpha = MagickGetImageAlphaChannel(wand);
    
    if (has_alpha) {

        img_format = FORMAT_RGBA;
        channels = 4;
        printf("    Format: RGBA (4 channels with alpha)\n");

        MagickTransformImageColorspace(wand, sRGBColorspace);
    } else {

        ColorspaceType colorspace = MagickGetImageColorspace(wand);
        
        if (colorspace == GRAYColorspace) {
    
            img_format = FORMAT_GRAY;
            channels = 1;
            printf("    Format: Grayscale (1 channel)\n");
            MagickTransformImageColorspace(wand, GRAYColorspace);
        } else {
 
            MagickWand *gray_wand = CloneMagickWand(wand);
            if (gray_wand) {
                MagickTransformImageColorspace(gray_wand, GRAYColorspace);
                
                double diff = 0;
                MagickCompareImages(wand, gray_wand, MeanAbsoluteErrorMetric, &diff);
                DestroyMagickWand(gray_wand);
                
                if (diff < 0.01) {  
                    img_format = FORMAT_GRAY;
                    channels = 1;
                    printf("    Format: Grayscale (1 channel, converted from RGB)\n");
                    MagickTransformImageColorspace(wand, GRAYColorspace);
                } else {

                    img_format = FORMAT_RGB;
                    channels = 3;
                    printf("    Format: RGB (3 channels)\n");
                    MagickTransformImageColorspace(wand, sRGBColorspace);
                }
            } else {
       
                img_format = FORMAT_RGB;
                channels = 3;
                printf("    Format: RGB (3 channels, default)\n");
                MagickTransformImageColorspace(wand, sRGBColorspace);
            }
        }
    }
    

    MagickSetImageDepth(wand, 8);
    

    printf("[2/5] Extracting pixel data...\n");
    size_t pixel_count = width * height;
    size_t data_size = pixel_count * channels;
    
    uint8_t *pixels = safe_malloc(data_size);
    
 
    const char *map;
    switch (img_format) {
        case FORMAT_GRAY:
            map = "I";
            break;
        case FORMAT_RGB:
            map = "RGB";
            break;
        case FORMAT_RGBA:
            map = "RGBA";
            break;
        default:
            map = "RGB"; 
            printf("    Warning: Unknown format, using RGB as fallback\n");
    }
    
    if (MagickExportImagePixels(wand, 0, 0, width, height, map, CharPixel, pixels) == MagickFalse) {
        fprintf(stderr, "Failed to export pixel data\n");
        free(pixels);
        if (format) MagickRelinquishMemory(format);
        DestroyMagickWand(wand);
        MagickWandTerminus();
        return 1;
    }
    
    printf("[3/5] Calculating audio requirements...\n");
    int symbol = SAMPLE_RATE * BIT_TONE_MS / 1000;

    size_t total_bytes = 4 + 4 + 4 + 4 + 4 + 4 + 8 + 4 + 1 + data_size;
    uint64_t total_bits = total_bytes * 8;
    uint64_t total_samples = total_bits * symbol;
    double duration = (double)total_samples / SAMPLE_RATE;
    double minutes = duration / 60;
    double hours = duration / 3600;
    
    printf("    Audio: %.1f seconds (%.1f minutes, %.2f hours)\n", duration, minutes, hours);
    printf("    Bit rate: %d bps (%.1f bytes/sec)\n", 
           1000 / BIT_TONE_MS, (1000.0 / BIT_TONE_MS) / 8);
    
    if (hours > 1.0) {
        printf("    WARNING: Audio will be over %.1f hours long!\n", hours);
        printf("    Press Ctrl+C to cancel or wait...\n");
        sleep(2); 
    }
    

    int16_t *buffer = safe_malloc(BUFFER_SAMPLES * sizeof(int16_t));
    int buf_idx = 0;
    

    printf("[4/5] Creating WAV file: %s\n", argv[2]);
    WavWriter *wav = wav_writer_open(argv[2], SAMPLE_RATE);
    if (!wav) {
        fprintf(stderr, "Failed to create WAV file\n");
        free(pixels);
        free(buffer);
        if (format) MagickRelinquishMemory(format);
        DestroyMagickWand(wand);
        MagickWandTerminus();
        return 1;
    }
    
 
    for (int i = 0; i < PREAMBLE_LEN; i++) {
        emit_byte(PREAMBLE_BYTE, buffer, &buf_idx, wav);
    }
    

    emit_uint32(PROTOCOL_VERSION, buffer, &buf_idx, wav);
    emit_uint32(img_format, buffer, &buf_idx, wav);
    emit_uint32(width, buffer, &buf_idx, wav);
    emit_uint32(height, buffer, &buf_idx, wav);
    emit_uint32(channels, buffer, &buf_idx, wav);
    

    emit_uint32(data_size >> 32, buffer, &buf_idx, wav); 
    emit_uint32(data_size & 0xFFFFFFFF, buffer, &buf_idx, wav);  
    

    printf("[5/5] Encoding image data...\n");
    

    uint32_t crc = spic_crc32(pixels, data_size);
    
    for (size_t i = 0; i < data_size; i++) {
        uint8_t byte = pixels[i];
        
 
        emit_byte(byte, buffer, &buf_idx, wav);
        

        if (data_size > 10000) {
            if (i % (data_size / 20) == 0) {  
                int percent = (int)((i * 100) / data_size);
                printf("\r    Progress: %d%% (byte %zu of %zu)", percent, i, data_size);
                fflush(stdout);
            }
        }
    }
    printf("\r    Progress: 100%% (byte %zu of %zu)\n", data_size, data_size);
    

    emit_uint32(crc, buffer, &buf_idx, wav);
    emit_byte(END_MARK, buffer, &buf_idx, wav);
    

    if (buf_idx > 0) {
        wav_writer_write(wav, buffer, buf_idx);
    }
    

    wav_writer_close(wav);
    free(buffer);
    free(pixels);
    if (format) MagickRelinquishMemory(format);
    DestroyMagickWand(wand);
    MagickWandTerminus();
    
    printf("\n✅ ENCODING COMPLETE!\n");
    printf("   Input: %s (%zux%zu, %d channel%s)\n", 
           argv[1], width, height, channels, channels > 1 ? "s" : "");
    printf("   Output: %s (%.1f seconds = %.2f hours)\n", argv[2], duration, hours);
    printf("   Format: %s\n", 
           img_format == FORMAT_GRAY ? "Grayscale" : 
           img_format == FORMAT_RGB ? "RGB" : "RGBA");
    printf("   CRC: 0x%08X\n", crc);
    
    return 0;
}
