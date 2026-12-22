// no-port-check: NereusSDR-original test access to the native WDSP stages.
// 2026-12-21 J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
#include "comm.h"

int nereus_generate_cached_filter(void)
{
    double* impulse = fir_bandpass(65, -3000.0, 3000.0, 48000, 1, 1, 1.0);
    if (!impulse) {
        return 0;
    }
    _aligned_free(impulse);
    return 1;
}

// The channel is open but idle. Exercise just the real bp1 stage to avoid
// measuring gain changes from the noise reducers themselves or from AGC.
double nereus_bp1_peak(int channel)
{
    BANDPASS bp = rxa[channel].bp1.p;
    double* samples = rxa[channel].midbuff;
    const int size = ch[channel].dsp_size;
    double peak = 0.0;
    EnterCriticalSection(&ch[channel].csDSP);
    if (getRun_bandpass(bp)) {
        flush_bandpass(bp);
        // 1500 Hz at 48 kHz. Whole periods in every 4096-sample block.
        // A real tone splits equally into the two sidebands.
        for (int block = 0; block < 3; ++block) {
            for (int i = 0; i < size; ++i) {
                samples[2*i] = 0.125 * cos(TWOPI * i / 32.0);
                samples[2*i+1] = 0.0;
            }
            xbandpass(bp, getPosition_bandpass(bp));
        }
        for (int i = 0; i < size; ++i) {
            const double level = fabs(samples[2*i]);
            if (level > peak) {
                peak = level;
            }
        }
    }
    LeaveCriticalSection(&ch[channel].csDSP);
    return peak;
}

// TXA.c:412-430 creates CALCC before IQC. Stop at that boundary, before
// any TX audio or calibration request, and exercise the normal destructor.
int nereus_close_partial_ps(int channel)
{
    if (txa[channel].iqc.p || txa[channel].calcc.p) {
        return 0;
    }
    CALCC a = create_calcc(channel, 0, 1024, 48000, 1.0, 0.0, 0.0, 0);
    if (!a) {
        return 0;
    }
    destroy_calcc(a);
    return 1;
}
