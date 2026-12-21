/*  dexp.h

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2018, 2019, 2026 Warren Pratt, NR0V

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at  

warren@pratt.one

*/

// Modification history (NereusSDR):
//   2026-12-20 - J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   Integrated with TAPR WDSP 2.2.0 [@92e842f]. See WDSP-PROVENANCE.md.

#ifndef _dexp_h
#define _dexp_h
#include "firmin.h"

typedef struct _delring* DELRING;

typedef struct _dexp
{
	int id;								// 'id' for this dexp
	int run_dexp;						// 0 if dexp is OFF; 1 if it's ON
	int size;							// size of input/output buffers
	double* in;							// audio input buffer
	double* out;						// audio output buffer; can be same as 'in'
	double rate;						// sample rate
	double dettau;						// detection averaging time constant
	double avm;							// averaging multiplier
	double onem_avm;					// one minus averaging multiplier
	double avsig;						// averaged detection signal
	int state;							// state machine control
	int count;							// count variable used within a state
	double tattack;						// attack time
	double tdecay;						// decay time
	int nattack;						// one less than total number of attack multipliers
	int ndecay;							// one less than total number of decay multipliers
	double* cattack;					// attack curve multipliers
	double* cdecay;						// decay curve multipliers
	double attack_thresh;				// attack threshold
	double hold_thresh;					// hold & decay threshold
	double thold;						// hold time
	int nhold;							// hold count
	double exp_ratio;					// expander ratio (high-gain to low-gain)
	double hysteresis_ratio;			// ratio hold_thresh/attack_thresh.  0.0 < ratio <= 1.0
	double low_gain;					// gain when gate is closed
	double* trigsig;					// buffer for trigger signal
	double* delsig;						// the audio, read from audring
	double* gbuf;						// this block's gains
	double* gdel;						// the gains in force, read from gainring
	double peak;						// peak signal value to return to console
	int run_filt;						// 1=>side-channel filter and compensating delay ON, 0=>OFF
	int nc;								// number of coefficients, as set
	int nc_use;							// number in use, raised to fit size
	int wintype;						// window type
	double low_cut;						// low cutoff frequency
	double high_cut;					// high cutoff frequency
	FIRCORE p;							// filter structure
	int ncomp;							// the filter delay, samples
	int run_audelay;					// 'run' variable for audio delay
	double audelay;						// audio output delay in seconds
	int naudelay;						// the audio delay, samples
	DELRING audring;					// the audio history
	DELRING gainring;					// the gains history
	int T;								// audio delay:  filter and look-ahead
	int Q;								// gain delay:  look-ahead after the gate
	int Lg;								// look-ahead before the gate
	int run_vox;
	void (__stdcall *pushvox)(int channel, int active);
	int vox_count;						// samples to VOX off;  -1, none due
	int vox_on;							// 1 from VOX 'on' until 'off'
	int vox_wait;						// samples from the release's end to VOX off
	CRITICAL_SECTION cs_update;
	int antivox_run;					// 'run' for anti-vox
	int antivox_new;					// new anti-vox data is available
	int antivox_size;					// size of anti-vox data buffer
	int antivox_n;						// samples of the latest anti-vox data
	double antivox_rate;				// sample-rate of anti-vox data
	double antivox_tau;					// time-constant of anti-vox smoothing
	double antivox_gain;				// anti-vox gain factor
	double antivox_mult;				// multiplier for anti-vox smoothing
	double antivox_onemmult;			// one minus antivox_mult
	double antivox_level;				// current anti-vox smoothed signal level
	double* antivox_data;				// buffer to hold new anti-vox data
} dexp, *DEXP;
extern DEXP pdexp[];

#include "wdsp_platform.h"

PORT void create_dexp (int id, int run_dexp, int size, double* in, double* out, int rate, double dettau, double tattack, double tdecay, 
	double thold, double exp_ratio, double hyst_ratio, double attack_thresh, int nc, int wtype, double lowcut, double highcut, 
	int run_filt, int run_vox, int run_audelay, double audelay, void (__stdcall *pushvox)(int id, int active),
	int antivox_run, int antivox_size, int antivox_rate, double antivox_gain, double antivox_tau);

PORT void destroy_dexp (int id);

PORT void xdexp (int id);

PORT void SetDEXPSize (int id, int size);

PORT void SetDEXPRate (int id, double rate);

PORT void SendAntiVOXData (int id, int nsamples, double* data);

#endif