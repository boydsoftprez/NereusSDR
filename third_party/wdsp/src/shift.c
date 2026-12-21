/*  shift.c

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013, 2026 Warren Pratt, NR0V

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

// Modification history (NereusSDR)
// 2026-12-16: Sigi (DH1KLM), integrated by J.J. Boyd with OpenAI Codex.
// Preserve oscillator phase and ramp small RX retunes over one block.

#include "comm.h"

typedef struct _shift
{
	int run;
	int size;
	double* in;
	double* out;
	double rate;
	double shift;
	double phase;
	double delta;
	double cos_delta;
	double sin_delta;
	double previous_delta;
} shift, *SHIFT;

static void calc_shift (SHIFT a)
{
	a->delta = TWOPI * a->shift / a->rate;
	a->previous_delta = a->delta;
	a->cos_delta = cos (a->delta);
	a->sin_delta = sin (a->delta);
}

SHIFT create_shift (int run, int size, double* in, double* out, int rate, double fshift)
{
	SHIFT a = (SHIFT) malloc0 (sizeof (shift));
	a->run = run;
	a->size = size;
	a->in = in;
	a->out = out;
	a->rate = (double)rate;
	a->shift = fshift;
	a->phase = 0.0;
	calc_shift (a);
	return a;
}

void destroy_shift (SHIFT a)
{
	_aligned_free (a);
}

void flush_shift (SHIFT a)
{
	a->phase = 0.0;
	a->previous_delta = a->delta;
}

void xshift (SHIFT a)
{
	if (a->run)
	{
		int i;
		double I1, Q1, t1, t2;
		double cos_phase = cos (a->phase);
		double sin_phase = sin (a->phase);
		// Decide from the last rendered block, after any coalesced writes.
		// A large jump must not sweep through intervening stations.
		if (a->previous_delta != a->delta &&
			fabs (a->delta - a->previous_delta) > TWOPI * 5000.0 / a->rate)
		{
			a->previous_delta = a->delta;
		}
		// During a small RX retune, ease the phase increment over one
		// input block. A hard frequency corner spreads strong out-of-band
		// carriers into the receive passband even with continuous phase.
		if (a->previous_delta != a->delta)
		{
			for (i = 0; i < a->size; ++i)
			{
				double t = (double)(i + 1) / a->size;
				double w = t * t * t * (10.0 + t * (6.0 * t - 15.0));
				I1 = a->in[2 * i];
				Q1 = a->in[2 * i + 1];
				a->out[2 * i] = I1 * cos_phase - Q1 * sin_phase;
				a->out[2 * i + 1] = I1 * sin_phase + Q1 * cos_phase;
				a->phase += a->previous_delta + w * (a->delta - a->previous_delta);
				if (a->phase >= TWOPI) { a->phase -= TWOPI; }
				if (a->phase < 0.0) { a->phase += TWOPI; }
				cos_phase = cos (a->phase);
				sin_phase = sin (a->phase);
			}
			a->previous_delta = a->delta;
			return;
		}
		for (i = 0; i < a->size; i++)
		{
			I1 = a->in[2 * i + 0];
			Q1 = a->in[2 * i + 1];
			a->out[2 * i + 0] = I1 * cos_phase - Q1 * sin_phase;
			a->out[2 * i + 1] = I1 * sin_phase + Q1 * cos_phase;
			t1 = cos_phase;
			t2 = sin_phase;
			cos_phase = t1 * a->cos_delta - t2 * a->sin_delta;
			sin_phase = t1 * a->sin_delta + t2 * a->cos_delta;
			a->phase += a->delta;
			if (a->phase >= TWOPI) a->phase -= TWOPI;
			if (a->phase <   0.0 ) a->phase += TWOPI;
		}
	}
	else if (a->in != a->out)
		memcpy (a->out, a->in, a->size * sizeof (complex));
}

void setBuffers_shift(SHIFT a, double* in, double* out)
{
	a->in = in;
	a->out = out;
}

void setSamplerate_shift (SHIFT a, int rate)
{
	a->rate = rate;
	a->phase = 0.0;
	calc_shift(a);
}

void setSize_shift (SHIFT a, int size)
{
	a->size = size;
	flush_shift (a);
}

PORT
void SetRXAShiftRun (int channel, int run)
{
	if (!unit_open (channel, 0)) return;
	EnterCriticalSection (&ch[channel].csDSP);
	rxa[channel].shift.p->run = run;
	LeaveCriticalSection (&ch[channel].csDSP);
}

PORT
void SetRXAShiftFreq (int channel, double fshift)
{
	if (!unit_open (channel, 0)) return;
	if (!is_finite (fshift)) return;
	EnterCriticalSection (&ch[channel].csDSP);
	{
		double nyq = 0.5 * rxa[channel].shift.p->rate;
		if (fshift < -nyq) fshift = -nyq;
		if (fshift > nyq) fshift = nyq;
	}
	rxa[channel].shift.p->shift = fshift;
	calc_shift (rxa[channel].shift.p);
	LeaveCriticalSection (&ch[channel].csDSP);
}

PORT
void SetRXAShiftFreqSmooth (int channel, double fshift)
{
	SHIFT a;
	double previous;
	EnterCriticalSection (&ch[channel].csDSP);
	a = rxa[channel].shift.p;
	previous = a->previous_delta;
	a->shift = fshift;
	calc_shift (a);
	a->previous_delta = previous;
	a->run = 1;
	LeaveCriticalSection (&ch[channel].csDSP);
}
