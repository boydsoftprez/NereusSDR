#!/usr/bin/env python3
"""Exercise the vendored RX oscillator with no radio, Qt or audio device."""
# no-port-check: NereusSDR original offline probe.
# 2026-12-16: J.J. Boyd (KG4VCF) with OpenAI Codex.
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

# Compile the actual shift implementation. Only replace the channel table,
# lock and allocator in this single-threaded test process.
SHIM = r"""
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#define __declspec(x)
#define PORT
#include "shift.h"
typedef struct { double re, im; } complex;
static const double TWOPI = 6.2831853071795864;
static struct { struct { SHIFT p; } shift; } rxa[1];
static struct { int csDSP; } ch[1];
static void EnterCriticalSection(int* lock) { assert(!*lock); *lock = 1; }
static void LeaveCriticalSection(int* lock) { assert(*lock); *lock = 0; }
static void* malloc0(size_t n) { return calloc(1, n); }
static void _aligned_free(void* p) { free(p); }
"""
PROBE = r"""
#include "shift.c"
enum { count = 256, iterations = 5000 };
int main(void)
{
    double input[count * 2] = {0}, output[count * 2] = {0};
    for (int i = 0; i < count; ++i) { input[2*i] = 1.0; }
    SHIFT s = create_shift(1, count, input, output, 192000, -317.0);
    rxa[0].shift.p = s;
    xshift(s);
    const double offsets[] = {0, 1, -1, 100, 0, 5000, -37, -444, 20000, 0, 7000, 0, 100};
    for (size_t n = 0; n < sizeof(offsets)/sizeof(*offsets); ++n) {
        double phase = s->phase;
        double old = s->shift;
        // An intermediate request was never rendered. It cannot be
        // the start of either a 0 -> 7000 jump or a 0 -> 100 ramp.
        if (n >= 10 && old == 0) { SetRXAShiftFreqSmooth(0, 9000); }
        SetRXAShiftFreqSmooth(0, offsets[n]);
        assert(s->run && s->phase == phase && !ch[0].csDSP);
        double target = TWOPI * offsets[n] / s->rate;
        double start = fabs(offsets[n]-old) <= 5000 ? TWOPI * old / s->rate : target;
        assert(fabs(s->previous_delta-TWOPI*old/s->rate) < 1e-12);
        xshift(s);
        for (int i=0; i<count; ++i) {
            assert(fabs(hypot(output[i*2], output[i*2+1])-1) < 1e-10);
            if (i == 0) {
                assert(fabs(output[0]-cos(phase)) < 1e-10);
                assert(fabs(output[1]-sin(phase)) < 1e-10);
            }
            double next = i+1 == count ? s->phase : atan2(output[2*i+3], output[2*i+2]);
            double step = remainder(next-atan2(output[2*i+1], output[2*i]), TWOPI);
            assert(step >= fmin(start,target)-1e-10 && step <= fmax(start,target)+1e-10);
            if (i == 0 && start != target) { assert(fabs(step-start) < fabs(target-start)*0.01); }
            if (i == count-1) { assert(fabs(step-target) < 1e-10); }
            start = step;
        }
        assert(fabs(s->previous_delta-target) < 1e-12);
    }
    SetRXAShiftFreq(0, 0);
    SetRXAShiftFreqSmooth(0, 500);
    SetRXAShiftFreqSmooth(0, 700);
    assert(s->previous_delta == 0);
    flush_shift(s);
    assert(s->previous_delta == s->delta && s->phase == 0);
    for (int mode=0; mode<3; ++mode) {
        SetRXAShiftFreq(0, mode == 0 ? 0 : 100);
        double sum = 0;
        clock_t begin = clock();
        for (int i=0; i<iterations; ++i) {
            if (mode==2) { SetRXAShiftFreqSmooth(0, i%2 ? 100 : -100); }
            xshift(s);
            sum += output[2*(i%count)];
        }
        printf("%s %.3f us/block, checksum %.3f\n", mode==0 ? "zero" : mode==1 ? "fixed" : "retune",
               1e6 * (clock()-begin)/CLOCKS_PER_SEC/iterations, sum);
    }
    destroy_shift(s);
    puts("PASS phase, zero crossing, ramp, large jump, coalescing and flush");
}
"""
if __name__ == '__main__':
    source = Path(__file__).resolve().parents[2] / 'third_party/wdsp/src'
    with tempfile.TemporaryDirectory() as tmp:
        for name in ('shift.c', 'shift.h'):
            shutil.copyfile(source / name, Path(tmp, name))
        Path(tmp, 'comm.h').write_text(SHIM)
        Path(tmp, 'probe.c').write_text(PROBE)
        subprocess.run([os.environ.get('CC','cc'), '-std=c11', '-O2', 'probe.c', '-lm', '-o', 'probe'],
                       cwd=tmp, check=True)
        subprocess.run(['./probe'], cwd=tmp, check=True)
