#ifndef WAV_H
#define WAV_H

#include <stdint.h>
#include <stdio.h>  

typedef struct {
    FILE *file;
    uint32_t sample_count;
    uint32_t sample_rate;
} WavWriter;


void wav_write(const char *filename, int16_t *samples, uint32_t count, uint32_t rate);
int16_t *wav_read(const char *filename, uint32_t *count, uint32_t *rate);


WavWriter *wav_writer_open(const char *filename, uint32_t sample_rate);
void wav_writer_write(WavWriter *w, int16_t *samples, uint32_t count);
void wav_writer_close(WavWriter *w);


typedef struct {
    FILE *file;
    uint32_t total_samples;
    uint32_t sample_rate;
    uint32_t position;
} WavReader;

WavReader *wav_reader_open(const char *filename);
uint32_t wav_reader_read(WavReader *r, int16_t *buffer, uint32_t max_samples);
void wav_reader_seek(WavReader *r, uint32_t sample_position);
void wav_reader_close(WavReader *r);

#endif
