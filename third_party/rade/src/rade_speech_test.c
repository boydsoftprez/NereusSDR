/*---------------------------------------------------------------------------*\

  rade_speech_test.c

  Checks that rade_speech.h gives exactly what calling the vocoders inside
  Opus directly gives, set up and reset the way freedv-gui and
  freedv-backend do it today, so moving them onto the API changes nothing.

  usage: rade_speech_test [speech.s16]

  With no argument, a synthetic voiced/unvoiced signal is used; otherwise
  the file is read as raw 16-bit, 16 kHz mono samples.

\*---------------------------------------------------------------------------*/

/*
  Copyright (C) 2026 Mooneer Salem

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:

  - Redistributions of source code must retain the above copyright
  notice, this list of conditions and the following disclaimer.

  - Redistributions in binary form must reproduce the above copyright
  notice, this list of conditions and the following disclaimer in the
  documentation and/or other materials provided with the distribution.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
  ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
  A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR
  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

*/

#include "config.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rade_speech.h"

#include "arch.h"
#include "cpu_support.h"
#include "lpcnet.h"
#include "fargan.h"
#ifdef ENABLE_OSCE_BWE
#include "osce.h"
#endif

#define FRAME RADE_SPEECH_FRAME_SAMPLES
#define NFEAT RADE_SPEECH_NB_FEATURES

static int failures = 0;

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) failures++;
}

/* Pitch pulses through two resonators, alternating with noise, with a slow
   amplitude swell: enough for the pitch and spectral features to move. */
static int16_t *synthetic_speech(int n)
{
    int16_t *s = (int16_t *)malloc(sizeof(int16_t) * n);
    unsigned int seed = 12345;
    float y1 = 0, y2 = 0, z1 = 0, z2 = 0, phase = 0;

    for (int i = 0; i < n; i++)
    {
        float t = (float)i / 16000.f;
        int voiced = ((i / 4000) % 3) != 2;
        float f0 = 110.f + 60.f * sinf(2.f * (float)M_PI * 0.7f * t);
        float x;

        seed = seed * 1103515245u + 12345u;
        float noise = ((float)((seed >> 9) & 0xffff) / 32768.f) - 1.f;

        phase += f0 / 16000.f;
        if (voiced && phase >= 1.f)
        {
            phase -= 1.f;
            x = 1.f;
        }
        else
        {
            x = voiced ? 0.f : 0.3f * noise;
        }

        /* resonators near 700 Hz and 1200 Hz */
        float a = 0.97f, w1 = 2.f * (float)M_PI * 700.f / 16000.f, w2 = 2.f * (float)M_PI * 1200.f / 16000.f;
        float y = x + 2.f * a * cosf(w1) * y1 - a * a * y2;
        y2 = y1; y1 = y;
        float z = y + 2.f * a * cosf(w2) * z1 - a * a * z2;
        z2 = z1; z1 = z;

        float env = 0.5f + 0.5f * sinf(2.f * (float)M_PI * 0.4f * t);
        float v = 300.f * env * z;
        if (v > 32767.f) v = 32767.f;
        if (v < -32767.f) v = -32767.f;
        s[i] = (int16_t)v;
    }
    return s;
}

static int16_t *read_speech(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    long bytes = ftell(f);
    fseek(f, 0, SEEK_SET);
    *n = (int)(bytes / 2);
    int16_t *s = (int16_t *)malloc(sizeof(int16_t) * (*n));
    if (fread(s, 2, *n, f) != (size_t)*n) *n = 0;
    fclose(f);
    return s;
}

int main(int argc, char *argv[])
{
    int n;
    int16_t *speech;

    if (argc > 1)
    {
        speech = read_speech(argv[1], &n);
        if (speech == NULL || n < FRAME)
        {
            fprintf(stderr, "can't read speech from %s\n", argv[1]);
            return 2;
        }
    }
    else
    {
        n = 16000 * 6;
        speech = synthetic_speech(n);
    }

    int frames = n / FRAME;
    int resetAt = frames / 2;   /* both resets are exercised mid-stream */
    int arch = opus_select_arch();

    /* ---- encoder ---- */

    float *featApi = (float *)calloc((size_t)frames * NFEAT, sizeof(float));
    float *featDirect = (float *)calloc((size_t)frames * NFEAT, sizeof(float));

    rade_speech_enc *enc = rade_speech_enc_open();
    check(enc != NULL, "encoder opens");
    LPCNetEncState *encDirect = lpcnet_encoder_create();

    for (int f = 0; f < frames; f++)
    {
        if (f == resetAt)
        {
            rade_speech_enc_reset(enc);
            lpcnet_encoder_init(encDirect);
        }
        rade_speech_enc_frame(enc, &speech[f * FRAME], &featApi[f * NFEAT]);
        lpcnet_compute_single_frame_features(encDirect, &speech[f * FRAME], &featDirect[f * NFEAT], arch);
    }
    check(memcmp(featApi, featDirect, sizeof(float) * frames * NFEAT) == 0,
          "features match lpcnet_compute_single_frame_features(), including after a reset");

    int moving = 0;
    for (int f = 1; f < frames; f++)
    {
        if (featApi[f * NFEAT] != featApi[(f - 1) * NFEAT]) moving++;
    }
    check(moving > frames / 2, "features follow the speech");

    rade_speech_enc_close(enc);
    lpcnet_encoder_destroy(encDirect);

    /* ---- decoder, fed the features above ---- */

    float *pcmApi = (float *)calloc((size_t)frames * FRAME, sizeof(float));
    float *pcmDirect = (float *)calloc((size_t)frames * FRAME, sizeof(float));

    rade_speech_dec *dec = rade_speech_dec_open();
    check(dec != NULL, "decoder opens");

    /* As freedv-gui's FreeDVInterface::start() sets it up. */
    FARGANState *decDirect = (FARGANState *)calloc(1, sizeof(FARGANState));
    float zeros[320] = {0};
    float in_features[5 * NB_TOTAL_FEATURES] = {0};
    fargan_init(decDirect);
    fargan_cont(decDirect, zeros, in_features);

    for (int f = 0; f < frames; f++)
    {
        if (f == resetAt)
        {
            rade_speech_dec_reset(dec);
            fargan_init(decDirect);
            fargan_cont(decDirect, zeros, in_features);
        }
        rade_speech_dec_frame(dec, &featApi[f * NFEAT], &pcmApi[f * FRAME]);
        fargan_synthesize(decDirect, &pcmDirect[f * FRAME], &featDirect[f * NFEAT]);
    }
    check(memcmp(pcmApi, pcmDirect, sizeof(float) * frames * FRAME) == 0,
          "speech matches fargan_synthesize(), including after a reset");

    double energy = 0;
    for (int i = 0; i < frames * FRAME; i++) energy += (double)pcmApi[i] * pcmApi[i];
    check(energy > 1e-3, "synthesized speech isn't silent");

    rade_speech_dec_close(dec);
    free(decDirect);

    /* ---- bandwidth expansion ---- */

#ifdef ENABLE_OSCE_BWE
    rade_bwe *bwe = rade_bwe_open();
    check(bwe != NULL, "bandwidth expansion opens");

    /* As freedv-backend's BandwidthExpandStep sets it up and resets it. */
    OSCEModel *model = (OSCEModel *)calloc(1, sizeof(OSCEModel));
    silk_OSCE_BWE_struct *bweDirect = (silk_OSCE_BWE_struct *)calloc(1, sizeof(silk_OSCE_BWE_struct));
    osce_load_models(model, NULL, arch);
    osce_bwe_reset(bweDirect);

    int16_t outApi[3 * RADE_BWE_MAX_FRAME_SAMPLES];
    int16_t outDirect[3 * RADE_BWE_MAX_FRAME_SAMPLES];
    int same = 1, written = 1, total = 0;
    double bweEnergy = 0;
    int pos = 0, chunk = 0;

    /* Mostly 20 ms frames, with some 10 ms ones mixed in. */
    while (pos + RADE_BWE_MAX_FRAME_SAMPLES <= n)
    {
        int len = (chunk % 5 == 4) ? 160 : 320;
        if (chunk == 40)
        {
            rade_bwe_reset(bwe);
            osce_load_models(model, NULL, arch);
            osce_bwe_reset(bweDirect);
        }
        int got = rade_bwe_process(bwe, &speech[pos], len, outApi);
        osce_bwe(model, bweDirect, outDirect, &speech[pos], len, arch);
        written &= (got == 3 * len);
        same &= memcmp(outApi, outDirect, sizeof(int16_t) * 3 * len) == 0;
        for (int i = 0; i < 3 * len; i++) bweEnergy += (double)outApi[i] * outApi[i];
        total += got;
        pos += len;
        chunk++;
    }
    check(written, "bandwidth expansion writes three samples for each one in");
    check(same, "48 kHz output matches osce_bwe(), including after a reset");
    check(bweEnergy > 0, "48 kHz output isn't silent");
    check(rade_bwe_process(bwe, speech, 240, outApi) == -1, "a frame that isn't 10 or 20 ms is refused");
    printf("      (%d frames analysed and synthesized, %d samples expanded)\n", frames, total);

    rade_bwe_close(bwe);
    free(model);
    free(bweDirect);
#else
    check(rade_bwe_open() == NULL, "built without bandwidth expansion, so it doesn't open");
#endif

    free(featApi);
    free(featDirect);
    free(pcmApi);
    free(pcmDirect);
    free(speech);

    printf("%s\n", failures == 0 ? "ALL PASSED" : "FAILED");
    return failures == 0 ? 0 : 1;
}
