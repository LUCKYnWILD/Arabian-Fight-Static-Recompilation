/* Mixes the three sound chips into 48 kHz stereo, one video frame at a time */
#include <stdio.h>

#include "audio.h"
#include "sound/chips.h"

/* board clocks between a chip's samples, as fractions */
#define FM_STEP  (48000.0 * 288.0 / S32_CPU_CLOCK)                      /* output samples per FM sample */
#define PCM_STEP (48000.0 * 384.0 / S32_PCM_CLOCK)

/* volumes from MAME's System 32 */
static const double gain[3] = { 0.30, 0.30, 0.40 };

typedef struct source
{
    double position;          /* of the next output sample, in input samples after 'last' */
    int32_t last[2];
} source;

static source sources[3];
static int16_t out[AUDIO_MAX_SAMPLES * 2];
static int loudest[3];
static uint64_t written;

/* add one chip's samples of this frame into mix, 'count' output samples of it */
static void resample(int chip, double *mix, int count)
{
    source *s = &sources[chip];
    size_t available;
    const int32_t *in = sound_chips_frame_samples(chip, &available);
    const double step = 1.0 / (chip < 2 ? FM_STEP : PCM_STEP);    /* input samples per output sample */

    for (size_t i = 0; i < available * 2; i++)
    {
        const int level = in[i] < 0 ? -in[i] : in[i];
        if (level > loudest[chip]) loudest[chip] = level;
    }
    for (int i = 0; i < count; i++)
    {
        const double at = s->position + i * step;
        const size_t k = at > 0 ? (size_t)at : 0;      /* sample k-1 and k, where -1 is 'last' */
        const double part = at - (double)k;
        for (int side = 0; side < 2; side++)
        {
            double a = s->last[side], b = s->last[side];
            if (available)
            {
                if (k > 0) a = in[2 * (k - 1 < available ? k - 1 : available - 1) + side];
                b = in[2 * (k < available ? k : available - 1) + side];
            }
            mix[2 * i + side] += gain[chip] * (a + (b - a) * part);
        }
    }
    s->position += count * step - (double)available;
    if (s->position < 0) s->position = 0;
    if (s->position > 2) s->position = 2;
    if (available)
    {
        s->last[0] = in[2 * (available - 1)];
        s->last[1] = in[2 * (available - 1) + 1];
    }
}

const int16_t *audio_frame(uint64_t time, int *count)
{
    static double mix[AUDIO_MAX_SAMPLES * 2];
    static uint64_t done;                              /* output samples made so far */
    const uint64_t due = (uint64_t)((double)time * 48000.0 / S32_CPU_CLOCK + 0.5);
    int n = (int)(due - done);

    done = due;
    if (n > AUDIO_MAX_SAMPLES) n = AUDIO_MAX_SAMPLES;
    sound_chips_end_frame(time);
    for (int i = 0; i < n * 2; i++) mix[i] = 0;
    for (int chip = 0; chip < 3; chip++) resample(chip, mix, n);
    for (int i = 0; i < n * 2; i++)
        out[i] = (int16_t)(mix[i] > 32767 ? 32767 : mix[i] < -32768 ? -32768 : mix[i]);
    written += n;
    *count = n;
    return out;
}

void audio_report(FILE *file)
{
    fprintf(file, "Loudest sample: FM chip 1 %d, FM chip 2 %d, sample chip %d  (%llu samples mixed)\n",
            loudest[0], loudest[1], loudest[2], (unsigned long long)written);
}
