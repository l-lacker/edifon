/* MPEG audio waves of Mobile DLS banks (wFormatTag 0x0055 MPEG layer 3, 0x0050 MPEG layer 1/2), which the DLS loader
 * of FluidSynth decodes through libsndfile only. Most Mobile XMF files of real handsets carry their instruments this way
 * (they were made with Mobile Sound Builder): see docs/dev/soundfont-player.md. Built into the library together with
 * minimp3 (https://github.com/lieff/minimp3, CC0), see patches/fluidsynth-dls-mpeg.patch. */
#define MINIMP3_IMPLEMENTATION
/* the same arithmetic on every ABI */
#define MINIMP3_NO_SIMD
#include "minimp3.h"
#include <stdlib.h>
#include <string.h>

/* Decodes [size] bytes of MPEG audio to mono 16-bit samples (stereo is mixed down), at most [max_samples] of them.
 * Returns the number of samples with *out allocated by malloc() (NULL for 0), or -1. *rate is the sample rate of the
 * stream, 0 when no frame was found. */
int fluid_dls_decode_mpeg(const unsigned char *data, int size, int max_samples, short **out, int *rate)
{
    mp3dec_t dec;
    mp3d_sample_t frame[MINIMP3_MAX_SAMPLES_PER_FRAME];
    short *buf = NULL;
    int n = 0, cap = 0, at = 0;

    *out = NULL;
    *rate = 0;
    if(!data || size <= 0 || max_samples <= 0) return -1;
    mp3dec_init(&dec);

    while(at < size && n < max_samples)
    {
        mp3dec_frame_info_t info;
        int got = mp3dec_decode_frame(&dec, data + at, size - at, frame, &info);

        if(info.frame_bytes <= 0) break; /* nothing more that looks like a frame */
        at += info.frame_bytes;
        if(got <= 0 || info.channels < 1 || info.channels > 2) continue;
        if(!*rate) *rate = info.hz;
        if(got > max_samples - n) got = max_samples - n;

        if(n + got > cap)
        {
            int grown = cap ? cap * 2 : 4096;
            while(grown < n + got) grown *= 2;
            short *p = realloc(buf, (size_t)grown * sizeof(short));
            if(!p) { free(buf); return -1; }
            buf = p;
            cap = grown;
        }

        for(int i = 0; i < got; i++)
        {
            buf[n + i] = info.channels == 1 ? frame[i] : (short)(((int)frame[2 * i] + frame[2 * i + 1]) / 2);
        }
        n += got;
    }

    *out = buf;
    return n;
}
