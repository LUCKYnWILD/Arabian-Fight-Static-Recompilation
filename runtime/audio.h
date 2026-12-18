/* The sound chips mixed to 48 kHz stereo */
#ifndef AUDIO_H
#define AUDIO_H
#include <stdint.h>
#include <stdio.h>

#define AUDIO_MAX_SAMPLES 4096

/* the samples (left, right pairs) of the frame that ends at this board time */
const int16_t *audio_frame(uint64_t time, int *count);
void audio_report(FILE *file);
#endif
