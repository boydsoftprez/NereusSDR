// SPDX-License-Identifier: GPL-3.0-or-later
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <fftw3.h>
#include "../../../src/core/wdsp_api.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed %s at %d\n", #x, __LINE__); exit(1); } } while (0)
int main(void)
{
    fftw_set_timelimit(0.01);
    CHECK(GetWDSPVersion()==220);
    CHECK(OpenChannel(0,256,511,48000,48000,48000,0,0,0,0,0,0,1)==-5);
    double left[4]={1,2,3,4}, right[4]={4,3,2,1}, mixed[4]={};
    double *inputs[]={left,right};
    double real[]={1,1},imag[]={0,0};
    create_divEXT(0,0,2,2);
    SetEXTDIVNr(0,2);
    SetEXTDIVOutput(0,2);
    SetEXTDIVRotate(0,2,real,imag);
    SetEXTDIVRun(0,1);
    xdivEXT(0,2,inputs,mixed);
    for (double value : mixed) CHECK(fabs(value-5)<1e-10);
    SetEXTDIVRun(0,0);
    destroy_divEXT(0);
    for (int tx=0; tx<=1; ++tx) {
        const int rate = tx ? 96000 : 48000;
        CHECK(OpenChannel(0,256,1024,48000,rate,48000,tx,0,0,.01,0,.01,1)==0);
        if (tx) SetTXAMode(0,1);
        else SetRXAMode(0,1);
        CHECK(SetChannelState(0,1,0)==0);
        double input[512],output[512],peak=0;
        for (int k=0;k<100;++k) {
            for (int i=0;i<256;++i) {
                double phase=6.283185307179586*(k*256+i)/48.;
                input[2*i]=.05*cos(phase);
                input[2*i+1]=tx ? 0 : .05*sin(phase);
            }
            int error=0;
            fexchange0(0,input,output,&error);
            CHECK(error==0);
            for (int i=0;i<512;++i) {
                CHECK(isfinite(output[i]));
                if (k>50) peak=fmax(peak,fabs(output[i]));
            }
        }
        fprintf(stderr,"%s peak %g\n",tx?"TX":"RX",peak);
        CHECK(peak>1e-7);
        CHECK(SetChannelState(0,0,1)==1);
        if (!tx) {
            CHECK(SetAllRates(0,192000,48000,48000)==0);
            CHECK(SetAllRates(0,44100,48000,48000)==-6);
            CHECK(SetAllRates(0,48000,48000,48000)==0);
        }
        CHECK(CloseChannel(0)==0);
    }
    return 0;
}
