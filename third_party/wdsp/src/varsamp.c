/*  varsamp.c

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2017, 2026 Warren Pratt, NR0V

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

// NereusSDR modifications (2026-10-09, J.J. Boyd KG4VCF, with Anthropic Claude
// Code; against the pinned TAPR WDSP 2.10 tree at b02d5bac, whose varsamp.c and
// varsamp.h match Thetis v2.10.3.15): varsamp keeps a second, phase-major copy
// of its coefficients (ht) beside h, and hshift reads its taps from that copy.
// Upstream reads rsize taps R doubles apart (8 KB at R = 1024) for every output
// sample; with 4 KB pages that touches a different page for each tap, which made
// a 48 kHz rmatch stream cost about ten times the processor time on aarch64
// Linux it costs on macOS. The values read and the arithmetic are unchanged, so
// the output is bit-identical (R-AUD-15).

#include "comm.h"

typedef struct _varsamp
{
	double* ht;
	int run;
	int size;
	double* in;
	double* out;
	int in_rate;
	int out_rate;
	double fcin;
	double fc;
	double fc_low;
	double gain;
	int idx_in;
	int ncoef;
	double* h;
	int rsize;
	double* ring;
	double var;
	int varmode;
	double cvar;
	double inv_cvar;
	double old_inv_cvar;
	double dicvar;
	double delta;
	double* hs;
	int R;
	double h_offset;
	double isamps;
	double nom_ratio;
} varsamp, *VARSAMP;

static void calc_varsamp (VARSAMP a)
{
	double min_rate, norm_rate;
	double fc_norm_high, fc_norm_low;
	a->h = NULL;
	a->hs = NULL;
	a->ring = NULL;
	a->rsize = 0;
	a->ncoef = 0;
	a->idx_in = 0;
	a->h_offset = 0.0;
	a->isamps = 0.0;
	if (a->in_rate <= 0 || a->out_rate <= 0 || a->R < 1)
	{
		a->nom_ratio = 1.0;
		a->cvar = a->inv_cvar = a->old_inv_cvar = 1.0;
		a->dicvar = a->delta = 0.0;
		return;
	}
	a->nom_ratio = (double)a->out_rate / (double)a->in_rate;
	a->cvar = a->var * a->nom_ratio;
	a->inv_cvar = 1.0 / a->cvar;
	a->old_inv_cvar = a->inv_cvar;
	a->dicvar = 0.0;
	a->delta = fabs (1.0 / a->cvar - 1.0);
	a->fc = a->fcin;
	if (a->out_rate >= a->in_rate)
	{
		min_rate = (double)a->in_rate;
		norm_rate = min_rate;
	}
	else
	{
		min_rate = (double)a->out_rate;
		norm_rate = (double)a->in_rate;
	}
	if (a->fc == 0.0) a->fc = 0.95 * 0.45 * min_rate;
	fc_norm_high = a->fc / norm_rate;
	if (a->fc_low < 0.0)
		fc_norm_low = - fc_norm_high;
	else
		fc_norm_low = a->fc_low / norm_rate;
	a->rsize = (int)(140.0 * norm_rate / min_rate);
	a->ncoef = a->rsize + 1;
	a->ncoef += (a->R - 1) * (a->ncoef - 1);
	a->h = fir_bandpass(a->ncoef, fc_norm_low, fc_norm_high, (double)a->R, 1, 0, (double)a->R * a->gain);
	a->ring = (double *)malloc0(2 * a->rsize * sizeof(complex));
	a->idx_in = a->rsize - 1;
	a->h_offset = 0.0;
	a->hs = (double *)malloc0 (a->rsize * sizeof (double));
	// NereusSDR: hshift's taps for phase p are h[p], h[p + R], ... h[p + (rsize - 1) * R];
	// keep them side by side. p runs to R: hshift reads row hidx + 1, and hidx <= R - 1.
	{
		int p, m;
		a->ht = (double *)malloc0 ((size_t)(a->R + 1) * a->rsize * sizeof (double));
		for (p = 0; p <= a->R; p++)
			for (m = 0; m < a->rsize; m++)
				a->ht[p * a->rsize + m] = a->h[p + m * a->R];
	}
	a->isamps = 0.0;
}

static void decalc_varsamp (VARSAMP a)
{
	_aligned_free (a->ht);
	_aligned_free (a->hs);
	_aligned_free (a->ring);
	_aligned_free (a->h);
	a->hs = NULL;
	a->ring = NULL;
	a->h = NULL;
}

VARSAMP create_varsamp ( int run, int size, double* in, double* out, 
	int in_rate, int out_rate, double fc, double fc_low, int R, double gain, double var, int varmode)
{
	VARSAMP a = (VARSAMP) malloc0 (sizeof (varsamp));
	
	a->run = run;
	a->size = size;
	a->in = in;
	a->out = out;
	a->in_rate = in_rate;
	a->out_rate = out_rate;
	a->fcin = fc;
	a->fc_low = fc_low;
	a->R = R;
	a->gain = gain;
	a->var = var;
	a->varmode = varmode;
	calc_varsamp (a);
	return a;
}

void destroy_varsamp (VARSAMP a)
{
	decalc_varsamp (a);
	_aligned_free (a);
}

static void flush_varsamp (VARSAMP a)
{
	if (a->ring) memset (a->ring, 0, 2 * a->rsize * sizeof (complex));
	a->idx_in = a->rsize - 1;
	a->h_offset = 0.0;
	a->isamps = 0.0;
}

static void hshift (VARSAMP a)
{
	int i, j, k;
	int hidx;
	double frac, pos;
	pos = (double)a->R * a->h_offset;
	hidx = (int)(pos);
	frac = pos - (double)hidx;
	// NereusSDR: the same taps as upstream's loop below, read from ht's rows hidx and
	// hidx + 1 (h[j] is ht[hidx * rsize + m], h[k] is ht[(hidx + 1) * rsize + m]).
	// for (i = a->rsize - 1, j = hidx, k = hidx + 1; i >= 0; i--, j += a->R, k += a->R)
	// 	a->hs[i] = a->h[j] + frac * (a->h[k] - a->h[j]);
	const double* hj = a->ht + hidx * a->rsize;
	const double* hk = hj + a->rsize;
	(void)j;
	(void)k;
	for (i = a->rsize - 1; i >= 0; i--)
	{
		const int m = a->rsize - 1 - i;
		a->hs[i] = hj[m] + frac * (hk[m] - hj[m]);
	}
}

int xvarsamp (VARSAMP a, double var)
{
	int outsamps = 0;
	uint64_t N;
	if (is_finite (var) && var > 0.0)
		a->var = var;
	a->old_inv_cvar = a->inv_cvar;
	a->cvar = a->var * a->nom_ratio;
	a->inv_cvar = 1.0 / a->cvar;
	if (a->varmode)
	{
		a->dicvar = (a->inv_cvar - a->old_inv_cvar) / (double)a->size;
		a->inv_cvar = a->old_inv_cvar;
	}
	else            a->dicvar = 0.0;
	if (a->run && a->ring)
	{
		int i, j;
		double I, Q;
		const double* w;
		for (i = 0; i < a->size; i++)
		{
			a->ring[2 * a->idx_in + 0] = a->ring[2 * (a->idx_in + a->rsize) + 0] = a->in[2 * i + 0];
			a->ring[2 * a->idx_in + 1] = a->ring[2 * (a->idx_in + a->rsize) + 1] = a->in[2 * i + 1];
			w = a->ring + 2 * a->idx_in;
			a->inv_cvar += a->dicvar;
			memcpy (&N, &a->inv_cvar, sizeof (N));
			N &= 0xffffffffffff0000ULL;
			memcpy (&a->inv_cvar, &N, sizeof (N));
			a->delta = 1.0 - a->inv_cvar;
			while (a->isamps < 1.0)
			{
				I = 0.0;
				Q = 0.0;
				hshift (a);
				a->h_offset += a->delta;
				while (a->h_offset >= 1.0) a->h_offset -= 1.0;
				while (a->h_offset <  0.0) a->h_offset += 1.0;
				for (j = 0; j < a->rsize; j++)
				{
					I += a->hs[j] * w[2 * j + 0];
					Q += a->hs[j] * w[2 * j + 1];
				}
				a->out[2 * outsamps + 0] = I;
				a->out[2 * outsamps + 1] = Q;
				outsamps++;
				a->isamps += a->inv_cvar;
			}
			a->isamps -= 1.0;
			if (--a->idx_in < 0) a->idx_in = a->rsize - 1;
		}
	}
	else if (a->run)
		;
	else if (a->in != a->out)
		memcpy (a->out, a->in, a->size * sizeof (complex));
	return outsamps;
}

void setBuffers_varsamp (VARSAMP a, double* in, double* out)
{
	a->in = in;
	a->out = out;
}

void setSize_varsamp (VARSAMP a, int size)
{
	a->size = size;
	flush_varsamp (a);
}

void setInRate_varsamp (VARSAMP a, int rate)
{
	if (rate <= 0) return;
	decalc_varsamp (a);
	a->in_rate = rate;
	calc_varsamp (a);
}

void setOutRate_varsamp (VARSAMP a, int rate)
{
	if (rate <= 0) return;
	decalc_varsamp (a);
	a->out_rate = rate;
	calc_varsamp (a);
}

void setFCLow_varsamp (VARSAMP a, double fc_low)
{
	if (fc_low != a->fc_low)
	{
		decalc_varsamp (a);
		a->fc_low = fc_low;
		calc_varsamp (a);
	}
}

void setBandwidth_varsamp (VARSAMP a, double fc_low, double fc_high)
{
	if (fc_low != a->fc_low || fc_high != a->fcin)
	{
		decalc_varsamp (a);
		a->fc_low = fc_low;
		a->fcin = fc_high;
		calc_varsamp (a);
	}
}

PORT
void* create_varsampV (int in_rate, int out_rate, int R)
{
	return (void *)create_varsamp (1, 0, 0, 0, in_rate, out_rate, 0.0, -1.0, R, 1.0, 1.0, 1);
}

PORT
void xvarsampV (double* input, double* output, int numsamps, double var, int* outsamps, void* ptr)
{
	VARSAMP a = (VARSAMP)ptr;
	a->in = input;
	a->out = output;
	a->size = numsamps;
	*outsamps = xvarsamp(a, var);
}

PORT
void destroy_varsampV (void* ptr)
{
	destroy_varsamp ( (VARSAMP)ptr );
}

void setIn_varsamp (VARSAMP a, double* in)
{
	a->in = in;
}
