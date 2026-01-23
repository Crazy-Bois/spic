#include "wav.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    char riff[4];
    uint32_t size;
    char wave[4];
    char fmt[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data[4];
    uint32_t data_size;
} WavHeader;
#pragma pack(pop)

void wav_write(const char *filename, int16_t *samples, uint32_t count, uint32_t rate) {
    FILE *f = fopen(filename, "wb");
    if (!f) { perror("fopen"); exit(1); }

    WavHeader h = {
        {'R','I','F','F'},
        36 + count * 2,
        {'W','A','V','E'},
        {'f','m','t',' '},
        16,
        1,
        1,
        rate,
        rate * 2,
        2,
        16,
        {'d','a','t','a'},
        count * 2
    };

    fwrite(&h, sizeof(h), 1, f);
    fwrite(samples, sizeof(int16_t), count, f);
    fclose(f);
}


WavWriter *wav_writer_open(const char *filename, uint32_t sample_rate) {
    WavWriter *w = malloc(sizeof(WavWriter));
    if (!w) return NULL;
    
    w->file = fopen(filename, "wb");
    if (!w->file) {
        free(w);
        return NULL;
    }
    
    w->sample_rate = sample_rate;
    w->sample_count = 0;
    

    WavHeader h = {
        {'R','I','F','F'},
        0,
        {'W','A','V','E'},
        {'f','m','t',' '},
        16,
        1,
        1,
        sample_rate,
        sample_rate * 2,
        2,
        16,
        {'d','a','t','a'},
        0
    };
    
    fwrite(&h, sizeof(h), 1, w->file);
    return w;
}

void wav_writer_write(WavWriter *w, int16_t *samples, uint32_t count) {
    if (!w || !w->file || !samples || count == 0) return;
    
    fwrite(samples, sizeof(int16_t), count, w->file);
    w->sample_count += count;
}

void wav_writer_close(WavWriter *w) {
    if (!w) return;
    
    if (w->file) {

        uint32_t data_size = w->sample_count * 2;
        uint32_t file_size = 36 + data_size;
        
        fseek(w->file, 4, SEEK_SET);
        fwrite(&file_size, 4, 1, w->file);
        
        fseek(w->file, 40, SEEK_SET);
        fwrite(&data_size, 4, 1, w->file);
        
        fclose(w->file);
    }
    
    free(w);
}

int16_t *wav_read(const char *filename, uint32_t *count, uint32_t *rate) {
    FILE *f = fopen(filename, "rb");
    if (!f) { 
        fprintf(stderr, "Error: Could not open file %s\n", filename);
        return NULL;
    }

    WavHeader h;
    if (fread(&h, sizeof(h), 1, f) != 1) {
        fprintf(stderr, "Error: Failed to read WAV header\n");
        fclose(f);
        return NULL;
    }

    if (memcmp(h.riff, "RIFF", 4) != 0 || memcmp(h.wave, "WAVE", 4) != 0) {
        fprintf(stderr, "Error: Not a valid WAV file\n");
        fclose(f);
        return NULL;
    }
    
    if (h.audio_format != 1 || h.channels != 1 || h.bits_per_sample != 16) {
        fprintf(stderr, "Error: Only 16-bit mono PCM supported\n");
        fclose(f);
        return NULL;
    }

    *rate = h.sample_rate;
    *count = h.data_size / 2;

    int16_t *samples = malloc(h.data_size);
    if (!samples) {
        fprintf(stderr, "Error: Memory allocation failed\n");
        fclose(f);
        return NULL;
    }

    if (fread(samples, sizeof(int16_t), *count, f) != *count) {
        fprintf(stderr, "Error: Failed to read sample data\n");
        free(samples);
        fclose(f);
        return NULL;
    }

    fclose(f);
    return samples;
}


WavReader *wav_reader_open(const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (!f) return NULL;
    
    WavHeader h;
    if (fread(&h, sizeof(h), 1, f) != 1) {
        fclose(f);
        return NULL;
    }
    
    if (memcmp(h.riff, "RIFF", 4) != 0 || memcmp(h.wave, "WAVE", 4) != 0 ||
        h.audio_format != 1 || h.channels != 1 || h.bits_per_sample != 16) {
        fclose(f);
        return NULL;
    }
    
    WavReader *r = malloc(sizeof(WavReader));
    if (!r) {
        fclose(f);
        return NULL;
    }
    
    r->file = f;
    r->total_samples = h.data_size / 2;
    r->sample_rate = h.sample_rate;
    r->position = 0;
    

    fseek(f, sizeof(WavHeader), SEEK_SET);
    
    return r;
}

uint32_t wav_reader_read(WavReader *r, int16_t *buffer, uint32_t max_samples) {
    if (!r || !r->file || !buffer || max_samples == 0) return 0;
    
    uint32_t remaining = r->total_samples - r->position;
    uint32_t to_read = (max_samples < remaining) ? max_samples : remaining;
    
    if (to_read == 0) return 0;
    
    size_t read = fread(buffer, sizeof(int16_t), to_read, r->file);
    r->position += read;
    
    return read;
}

void wav_reader_seek(WavReader *r, uint32_t sample_position) {
    if (!r || !r->file) return;
    
    if (sample_position > r->total_samples) {
        sample_position = r->total_samples;
    }
    
    fseek(r->file, sizeof(WavHeader) + sample_position * sizeof(int16_t), SEEK_SET);
    r->position = sample_position;
}

void wav_reader_close(WavReader *r) {
    if (!r) return;
    
    if (r->file) fclose(r->file);
    free(r);
}
