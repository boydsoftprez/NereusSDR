/* PACE: the voice networks alone, encoder and decoder, in plain C. See net.h. */
#include "net.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------ numerology */
#define VOICED_ABOVE -2.0f    /* voicing score from which a frame gets tones: under 0, breathy voice is heard more than the reverse */
#define NV 14                 /* complex values in a latent */

#define HOP 160
#define AWIN 640
#define NBIN (AWIN / 2 + 1)
#define NFEAT (3 * NBIN)      /* log magnitude, then phase advance as cos and sin */
#define RATIO 3
#define DWK 7
#define MEM 96

typedef struct { float re, im; } cpx;

/* ------------------------------------------------------------------- FFT */
/* Small mixed-radix complex FFT (any length; used for 288, 640 and 1152). */
typedef struct { int n; cpx *tw; cpx *tmp; } fft_t;

static void fft_init(fft_t *f, int n) {
    f->n = n;
    f->tw = malloc(sizeof(cpx) * n);
    f->tmp = malloc(sizeof(cpx) * n);
    for (int i = 0; i < n; i++) {
        double a = -2.0 * M_PI * i / n;
        f->tw[i].re = (float)cos(a);
        f->tw[i].im = (float)sin(a);
    }
}

static void fft_free(fft_t *f) { free(f->tw); free(f->tmp); }

static void fft_rec(const fft_t *f, const cpx *in, cpx *out, int n, int stride) {
    if (n == 1) { out[0] = in[0]; return; }
    int p = 2;
    while (n % p) p++;
    int m = n / p, ts = f->n / n;
    for (int q = 0; q < p; q++) fft_rec(f, in + q * stride, out + q * m, m, stride * p);
    cpx t[8];
    if (p == 2) {
        for (int k = 0; k < m; k++) {
            cpx a = out[k], b = out[k + m], w = f->tw[k * ts];
            float br = b.re * w.re - b.im * w.im, bi = b.re * w.im + b.im * w.re;
            out[k].re = a.re + br; out[k].im = a.im + bi;
            out[k + m].re = a.re - br; out[k + m].im = a.im - bi;
        }
        return;
    }
    for (int k = 0; k < m; k++) {
        for (int q = 0; q < p; q++) t[q] = out[k + q * m];
        for (int r = 0; r < p; r++) {
            int idx = k + r * m;
            float sr = t[0].re, si = t[0].im;
            for (int q = 1; q < p; q++) {
                cpx w = f->tw[(int)(((long)q * idx * ts) % f->n)];
                sr += t[q].re * w.re - t[q].im * w.im;
                si += t[q].re * w.im + t[q].im * w.re;
            }
            out[idx].re = sr; out[idx].im = si;
        }
    }
}

/* Forward transform, unscaled. */
static void fft_fwd(const fft_t *f, const cpx *in, cpx *out) { fft_rec(f, in, out, f->n, 1); }

/* Inverse transform, unscaled (sum of X[k] e^{+j...}). in is clobbered. */
static void fft_inv(const fft_t *f, cpx *in, cpx *out) {
    for (int i = 0; i < f->n; i++) in[i].im = -in[i].im;
    fft_rec(f, in, out, f->n, 1);
    for (int i = 0; i < f->n; i++) out[i].im = -out[i].im;
}

/* -------------------------------------------------------------------- NN */
#if defined(__GNUC__) || defined(__clang__)
/* Eight sums of four floats each: one sum alone waits for its own last
 * addition, so the processor's multipliers would be idle most of the time. */
typedef float v4_t __attribute__((vector_size(16), aligned(4), may_alias));
static float dot(const float *restrict a, const float *restrict b, int n) {
    v4_t s0 = {0}, s1 = s0, s2 = s0, s3 = s0, s4 = s0, s5 = s0, s6 = s0, s7 = s0;
    int i = 0;
    for (; i + 31 < n; i += 32) {
        const v4_t *p = (const v4_t *)(a + i), *q = (const v4_t *)(b + i);
        s0 += p[0] * q[0]; s1 += p[1] * q[1]; s2 += p[2] * q[2]; s3 += p[3] * q[3];
        s4 += p[4] * q[4]; s5 += p[5] * q[5]; s6 += p[6] * q[6]; s7 += p[7] * q[7];
    }
    s0 += s1 + s2 + s3 + s4 + s5 + s6 + s7;
    float t = s0[0] + s0[1] + s0[2] + s0[3];
    for (; i < n; i++) t += a[i] * b[i];
    return t;
}
#else
static float dot(const float *restrict a, const float *restrict b, int n) {
    float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
    int i = 0;
    for (; i + 3 < n; i += 4) {
        s0 += a[i] * b[i]; s1 += a[i + 1] * b[i + 1];
        s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3];
    }
    for (; i < n; i++) s0 += a[i] * b[i];
    return (s0 + s1) + (s2 + s3);
}
#endif

/* y = W x + b (or y += W x when b is NULL) */
static void matvec(const float *W, const float *b, const float *x, float *y, int out, int in) {
    for (int o = 0; o < out; o++) y[o] = (b ? b[o] : y[o]) + dot(W + (size_t)o * in, x, in);
}

static void layernorm(const float *w, const float *b, const float *x, float *y, int n) {
    float mean = 0, var = 0;
    for (int i = 0; i < n; i++) mean += x[i];
    mean /= n;
    for (int i = 0; i < n; i++) var += (x[i] - mean) * (x[i] - mean);
    float inv = 1.0f / sqrtf(var / n + 1e-5f);
    for (int i = 0; i < n; i++) y[i] = (x[i] - mean) * inv * w[i] + b[i];
}

typedef struct {
    int dim, hid;
    const float *dw, *dwb, *nw, *nb, *w1, *b1, *w2, *b2, *gamma;
    float *hist; /* DWK frames of dim, oldest first */
} block_t;

static const float *take(const float **p, size_t n) { const float *r = *p; *p += n; return r; }

static void block_init(block_t *b, const float **p, int dim, int mult) {
    b->dim = dim; b->hid = dim * mult;
    b->dw = take(p, (size_t)dim * DWK); b->dwb = take(p, dim);
    b->nw = take(p, dim); b->nb = take(p, dim);
    b->w1 = take(p, (size_t)b->hid * dim); b->b1 = take(p, b->hid);
    b->w2 = take(p, (size_t)dim * b->hid); b->b2 = take(p, dim);
    b->gamma = take(p, dim);
    b->hist = calloc((size_t)DWK * dim, sizeof(float));
}

/* One frame through a ConvNeXt block, in place. scratch needs 2*dim + hid. */
static void block_step(block_t *b, float *x, float *scratch) {
    int d = b->dim;
    float *y = scratch, *z = scratch + d, *h = scratch + 2 * d;
    memmove(b->hist, b->hist + d, sizeof(float) * (size_t)(DWK - 1) * d);
    memcpy(b->hist + (size_t)(DWK - 1) * d, x, sizeof(float) * d);
    for (int c = 0; c < d; c++) {
        float s = b->dwb[c];
        for (int t = 0; t < DWK; t++) s += b->dw[c * DWK + t] * b->hist[(size_t)t * d + c];
        y[c] = s;
    }
    layernorm(b->nw, b->nb, y, z, d);
    matvec(b->w1, b->b1, z, h, b->hid, d);
    for (int i = 0; i < b->hid; i++) h[i] = 0.5f * h[i] * (1.0f + erff(h[i] * 0.70710678f));
    matvec(b->w2, b->b2, h, y, d, b->hid);
    for (int c = 0; c < d; c++) x[c] += y[c] * b->gamma[c];
}

/* ----------------------------------------------------------------- state */

struct pace {
    float *weights;
    int edim, en1, en2, ddim, ddim2, dn1, dn2, mult;   /* ddim at 33 frames/s, ddim2 at 100 */
    int big;                   /* the largest width */
    fft_t f640;
    float win[AWIN];
    float *scratch;

    /* encoder */
    const float *e_inp, *e_inpb, *e_down, *e_downb, *e_nw, *e_nb, *e_out, *e_outb;
    block_t *eb1, *eb2;
    float abuf[AWIN];          /* last 640 speech samples */
    float fhist[3][NFEAT];     /* last 3 feature frames */
    float prev_re[NBIN], prev_im[NBIN];   /* previous spectrum, for the phase advance */
    float *e3;                 /* 3 frames of edim for the stride-3 conv */

    /* decoder */
    const float *d_inp, *d_inpb, *d_up, *d_upb, *d_nw, *d_nb, *d_out, *d_outb;
    const float *m_nw, *m_nb, *m_val, *m_valb, *m_tr, *m_trb, *m_out, *m_outb;
    block_t *db1, *db2;
    double mem_c[MEM], mem_a[MEM];   /* voice memory: trust so far, and trust times feature */
    float *mem_o;
    float dhist[3][3 * NV];
    float ola[AWIN];
    int d_skip;                /* hops still to drop at the start */
    const float *d_pit, *d_pitb, *d_hout, *d_houtb, *d_voi, *d_voib;
    uint32_t rng;              /* phases of the noise part in voiced frames */
    float *hq;                 /* 2 * NBIN gains, then PBINS pitch scores */
    float srcbuf[AWIN];        /* last 640 samples of the source */
    double src_ph;             /* phase of the fundamental */
    float src_prev;            /* pitch of the previous frame, Hz; < 0 at the start */

};

/* ---------------------------------------------------------------- encoder */
static void enc_reset(pace_net_t *m) {
    memset(m->abuf, 0, sizeof m->abuf);
    memset(m->fhist, 0, sizeof m->fhist);
    memset(m->prev_re, 0, sizeof m->prev_re); memset(m->prev_im, 0, sizeof m->prev_im);
    for (int i = 0; i < m->en1; i++) memset(m->eb1[i].hist, 0, sizeof(float) * DWK * m->edim);
    for (int i = 0; i < m->en2; i++) memset(m->eb2[i].hist, 0, sizeof(float) * DWK * m->edim);
}

void pace_encode_frame(pace_net_t *m, const float *speech, float *sym) {
    int d = m->edim;
    cpx tin[AWIN], tout[AWIN];
    float *x = m->scratch + 3 * (size_t)m->big * (m->mult + 2);
    for (int h = 0; h < RATIO; h++) {
        memmove(m->abuf, m->abuf + HOP, sizeof(float) * (AWIN - HOP));
        memcpy(m->abuf + AWIN - HOP, speech + h * HOP, sizeof(float) * HOP);
        for (int i = 0; i < AWIN; i++) { tin[i].re = m->abuf[i] * m->win[i]; tin[i].im = 0; }
        fft_fwd(&m->f640, tin, tout);
        memmove(m->fhist[0], m->fhist[1], sizeof(float) * 2 * NFEAT);
        for (int k = 0; k < NBIN; k++) {
            static const float RC[4] = {1, 0, -1, 0}, RS[4] = {0, 1, 0, -1};   /* centre advance: k * 90 degrees */
            float re = tout[k].re, im = tout[k].im;
            m->fhist[2][k] = logf(sqrtf(re * re + im * im + 1e-9f) + 1e-2f);
            /* phase advance since the previous frame, minus the bin centre's */
            float ur = re * m->prev_re[k] + im * m->prev_im[k], ui = im * m->prev_re[k] - re * m->prev_im[k];
            float vr = ur * RC[k & 3] + ui * RS[k & 3], vi = ui * RC[k & 3] - ur * RS[k & 3];
            float a = sqrtf(vr * vr + vi * vi + 1e-12f) + 1e-4f;
            m->fhist[2][NBIN + k] = vr / a;
            m->fhist[2][2 * NBIN + k] = vi / a;
            m->prev_re[k] = re; m->prev_im[k] = im;
        }
        for (int t = 0; t < 3; t++)
            matvec(m->e_inp + (size_t)t * d * NFEAT, t == 0 ? m->e_inpb : NULL, m->fhist[t], x, d, NFEAT);
        for (int i = 0; i < m->en1; i++) block_step(&m->eb1[i], x, m->scratch);
        memcpy(m->e3 + (size_t)h * d, x, sizeof(float) * d);
    }
    for (int t = 0; t < RATIO; t++)
        matvec(m->e_down + (size_t)t * d * d, t == 0 ? m->e_downb : NULL, m->e3 + (size_t)t * d, x, d, d);
    for (int i = 0; i < m->en2; i++) block_step(&m->eb2[i], x, m->scratch);
    layernorm(m->e_nw, m->e_nb, x, m->scratch, d);
    matvec(m->e_out, m->e_outb, m->scratch, sym, 2 * NV, d);
}

/* ---------------------------------------------------------------- decoder */
#define PBINS 181             /* pitch classes, 20 cents apart from 55 Hz */
#define PSTEP (1.0f / 60)
#define LF0_MIN 5.7813597f    /* log2(55) */
#define SRC_TOP 7600.0f
#define SRC_NH 138            /* harmonics at the lowest pitch */

/* Pitch from the class scores: best class, refined by the weighted mean of
 * the classes within 4 of it. Returns Hz. */
static float pitch_of(const float *s) {
    int b = 0;
    for (int i = 1; i < PBINS; i++) if (s[i] > s[b]) b = i;
    int lo = b - 4 < 0 ? 0 : b - 4, hi = b + 4 > PBINS - 1 ? PBINS - 1 : b + 4;
    float sw = 0, sx = 0;
    for (int i = lo; i <= hi; i++) {
        float w = expf(s[i] - s[b]);
        sw += w; sx += w * (LF0_MIN + PSTEP * (float)i);
    }
    return exp2f(sx / sw);
}

/* One hop of the harmonic source at pitch f0 (gliding from the previous
 * frame's pitch), then its windowed spectrum over the last 640 samples. */
static void source_step(pace_net_t *m, float f0, cpx *E) {
    cpx tm[AWIN];
    float prev = m->src_prev < 0 ? f0 : m->src_prev;
    memmove(m->srcbuf, m->srcbuf + HOP, sizeof(float) * (AWIN - HOP));
    for (int i = 0; i < HOP; i++) {
        float fs = prev + (f0 - prev) * (float)(i + 1) / HOP;
        m->src_ph += 2.0 * M_PI * fs / 16000.0;
        if (m->src_ph >= 2.0 * M_PI) m->src_ph -= 2.0 * M_PI;
        int nh = 0;
        while (nh < SRC_NH && (float)(nh + 1) * fs < SRC_TOP) nh++;
        /* sum of cos(k ph), k = 1..nh, by rotating a unit vector */
        double c1 = cos(m->src_ph), s1 = sin(m->src_ph), c = 1, sn = 0, acc = 0;
        for (int k = 1; k <= nh; k++) {
            double t = c * c1 - sn * s1;
            sn = sn * c1 + c * s1; c = t;
            acc += c;
        }
        m->srcbuf[AWIN - HOP + i] = (float)acc * (4.0f / AWIN);    /* a steady partial peaks at 1 */
    }
    m->src_prev = f0;
    for (int i = 0; i < AWIN; i++) { tm[i].re = m->srcbuf[i] * m->win[i]; tm[i].im = 0; }
    fft_fwd(&m->f640, tm, E);
}

static void dec_reset(pace_net_t *m) {
    memset(m->srcbuf, 0, sizeof m->srcbuf);
    m->src_ph = 0; m->src_prev = -1; m->rng = 1;
    memset(m->dhist, 0, sizeof m->dhist);
    memset(m->ola, 0, sizeof m->ola);
    m->d_skip = AWIN / HOP - 1;
    memset(m->mem_c, 0, sizeof m->mem_c); memset(m->mem_a, 0, sizeof m->mem_a);
    for (int i = 0; i < m->dn1; i++) memset(m->db1[i].hist, 0, sizeof(float) * DWK * m->ddim);
    for (int i = 0; i < m->dn2; i++) memset(m->db2[i].hist, 0, sizeof(float) * DWK * m->ddim2);
}

/* What the voice has been like so far: a running average over the whole over, each frame weighted by how much the
 * network trusts it. */
static void memory_step(pace_net_t *m, float *h) {
    int d = m->ddim;
    float x[1024], w[MEM], v[MEM + 1], *o = m->mem_o; double sum = 0;
    layernorm(m->m_nw, m->m_nb, h, x, d);
    matvec(m->m_tr, m->m_trb, x, w, MEM, d);
    matvec(m->m_val, m->m_valb, x, v, MEM, d);
    for (int i = 0; i < MEM; i++) {
        double t = (w[i] > 20 ? w[i] : log1p(exp(w[i]))) + 1e-4;
        m->mem_c[i] += t; m->mem_a[i] += t * tanh(v[i]);
        v[i] = (float)(m->mem_a[i] / m->mem_c[i]); sum += m->mem_c[i];
    }
    v[MEM] = 0.2f * (float)log1p(sum / MEM);
    matvec(m->m_out, m->m_outb, v, o, 2 * d, MEM + 1);
    for (int i = 0; i < d; i++) h[i] = h[i] * (1 + o[i]) + o[d + i];
}

int pace_decode_frame(pace_net_t *m, const float *sym, const float *csi, float *out) {
    int d = m->ddim, d2 = m->ddim2, nout = 0;
    float *x = m->scratch + 3 * (size_t)m->big * (m->mult + 2);
    float *lat = x + m->big, *o = lat + m->big;
    cpx spec[AWIN], tm[AWIN];
    memmove(m->dhist[0], m->dhist[1], sizeof(float) * 2 * 3 * NV);
    memcpy(m->dhist[2], sym, sizeof(float) * 2 * NV);
    for (int i = 0; i < NV; i++) m->dhist[2][2 * NV + i] = 0.5f * csi[i];
    for (int t = 0; t < 3; t++)
        matvec(m->d_inp + (size_t)t * d * 3 * NV, t == 0 ? m->d_inpb : NULL, m->dhist[t], lat, d, 3 * NV);
    for (int i = 0; i < m->dn1; i++) { block_step(&m->db1[i], lat, m->scratch); if (i == m->dn1 / 2 - 1) memory_step(m, lat); }
    for (int h = 0; h < RATIO; h++) {
        matvec(m->d_up + (size_t)h * d2 * d, m->d_upb, lat, x, d2, d);
        for (int i = 0; i < m->dn2; i++) block_step(&m->db2[i], x, m->scratch);
        layernorm(m->d_nw, m->d_nb, x, m->scratch, d2);
        matvec(m->d_out, m->d_outb, m->scratch, o, 2 * NBIN, d2);
        /* Voiced frame : harmonics from the source,
         * and the first head keeps its magnitudes but gets random phases, so
         * it adds noise only. Unvoiced: the first head alone. */
        float vs = 0;
        int voiced = 0;
        matvec(m->d_voi, m->d_voib, m->scratch, &vs, 1, d2); voiced = vs > VOICED_ABOVE;
        for (int k = 0; k < NBIN; k++) {
            float mag = expf(o[k] > 7.0f ? 7.0f : o[k]) - 1e-2f, ph = o[NBIN + k];
            if (voiced && m->rng) {
                m->rng = m->rng * 1664525u + 1013904223u; if (!m->rng) m->rng = 1;
                ph += (float)(m->rng >> 8) * (float)(2.0 * M_PI / 16777216.0);
            }
            spec[k].re = mag * cosf(ph);
            spec[k].im = mag * sinf(ph);
        }
        {
            cpx E[AWIN];
            float *q = m->hq;
            matvec(m->d_pit, m->d_pitb, m->scratch, q + 2 * NBIN, PBINS, d2);
            source_step(m, pitch_of(q + 2 * NBIN), E);       /* always: keeps the phase running */
            if (voiced) {
                matvec(m->d_hout, m->d_houtb, m->scratch, q, 2 * NBIN, d2);
                for (int k = 0; k < NBIN; k++) {
                    float g = expf(q[k] > 7.0f ? 7.0f : q[k]) - 1e-2f;
                    float gr = g * cosf(q[NBIN + k]), gi = g * sinf(q[NBIN + k]);
                    spec[k].re += gr * E[k].re - gi * E[k].im;
                    spec[k].im += gr * E[k].im + gi * E[k].re;
                }
            }
        }
        spec[0].im = 0; spec[AWIN / 2].im = 0;
        for (int k = 1; k < AWIN / 2; k++) { spec[AWIN - k].re = spec[k].re; spec[AWIN - k].im = -spec[k].im; }
        fft_inv(&m->f640, spec, tm);
        for (int i = 0; i < AWIN; i++) m->ola[i] += tm[i].re * m->win[i] * (0.5f / AWIN);
        if (m->d_skip > 0) m->d_skip--;
        else { memcpy(out + nout, m->ola, sizeof(float) * HOP); nout += HOP; }
        memmove(m->ola, m->ola + HOP, sizeof(float) * (AWIN - HOP));
        memset(m->ola + AWIN - HOP, 0, sizeof(float) * HOP);
    }
    return nout;
}

void pace_decoder_noise(pace_net_t *m, int on) { m->rng = on ? 1 : 0; }


static int read_tables(FILE *f, float *w, size_t n) {
    while (n) {
        int32_t t[3];
        if (fread(t, 4, 3, f) != 3 || t[0] < 1 || t[1] < 1 || (size_t)t[0] > n / (size_t)t[1]) return 0;
        size_t rows = (size_t)t[0], cols = (size_t)t[1], k = rows * cols;
        if (t[2] == 32) { if (fread(w, sizeof(float), k, f) != k) return 0; }
        else if (t[2] == 8) {
            float *scale = malloc(rows * sizeof(float));
            int8_t *q = malloc(k);
            int ok = scale && q && fread(scale, sizeof(float), rows, f) == rows && fread(q, 1, k, f) == k;
            for (size_t r = 0; ok && r < rows; r++)
                for (size_t c = 0; c < cols; c++) w[r * cols + c] = scale[r] * q[r * cols + c];
            free(scale); free(q);
            if (!ok) return 0;
        } else return 0;
        w += k; n -= k;
    }
    return 1;
}
pace_net_t *pace_net_open(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    int32_t h[12];
    if (fread(h, 4, 12, f) != 12 || memcmp(h, "PACE", 4) || h[1] != 7 || h[10] != NV || h[11] != MEM) { fclose(f); return NULL; }
    for (int i = 2; i < 10; i++) if (h[i] < 1 || h[i] > 1024) { fclose(f); return NULL; }
    pace_net_t *m = calloc(1, sizeof *m);
    if (!m) { fclose(f); return NULL; }
    m->edim = h[2]; m->en1 = h[3]; m->en2 = h[4];
    m->ddim = h[5]; m->dn1 = h[6]; m->dn2 = h[7]; m->mult = h[8]; m->ddim2 = h[9];
    m->big = m->edim > m->ddim ? m->edim : m->ddim;
    if (m->ddim2 > m->big) m->big = m->ddim2;
    size_t e = (size_t)m->edim, d = (size_t)m->ddim, dd = (size_t)m->ddim2, x = (size_t)m->mult;
#define BLOCK(a) ((a) * (DWK + 5) + 2 * (a) * (a) * x + (a) * x)
    size_t n = 3 * e * NFEAT + e + (size_t)(m->en1 + m->en2) * BLOCK(e) + 3 * e * e + e + 2 * e + 2 * NV * e + 2 * NV
             + 3 * d * 3 * NV + d + (size_t)m->dn1 * BLOCK(d) + 2 * d + 2 * MEM * (d + 1) + 2 * d * (MEM + 2)
             + (size_t)m->dn2 * BLOCK(dd) + 3 * dd * d + dd + 2 * dd + 2 * NBIN * (dd + 1) + (PBINS + 2 * NBIN + 1) * (dd + 1);
    m->weights = malloc(n * sizeof(float));
    if (!m->weights || !read_tables(f, m->weights, n)) { fclose(f); free(m->weights); free(m); return NULL; }
    fclose(f);
    const float *p = m->weights;
    m->e_inp = take(&p, 3 * e * NFEAT); m->e_inpb = take(&p, e);
    m->eb1 = calloc((size_t)m->en1, sizeof(block_t));
    for (int i = 0; i < m->en1; i++) block_init(&m->eb1[i], &p, m->edim, m->mult);
    m->e_down = take(&p, 3 * e * e); m->e_downb = take(&p, e);
    m->eb2 = calloc((size_t)m->en2, sizeof(block_t));
    for (int i = 0; i < m->en2; i++) block_init(&m->eb2[i], &p, m->edim, m->mult);
    m->e_nw = take(&p, e); m->e_nb = take(&p, e);
    m->e_out = take(&p, 2 * NV * e); m->e_outb = take(&p, 2 * NV);
    m->d_inp = take(&p, 3 * d * 3 * NV); m->d_inpb = take(&p, d);
    m->db1 = calloc((size_t)m->dn1, sizeof(block_t));
    for (int i = 0; i < m->dn1; i++) block_init(&m->db1[i], &p, m->ddim, m->mult);
    m->m_nw = take(&p, d); m->m_nb = take(&p, d);
    m->m_val = take(&p, MEM * d); m->m_valb = take(&p, MEM);
    m->m_tr = take(&p, MEM * d); m->m_trb = take(&p, MEM);
    m->m_out = take(&p, 2 * d * (MEM + 1)); m->m_outb = take(&p, 2 * d);
    m->d_up = take(&p, 3 * dd * d); m->d_upb = take(&p, dd);
    m->db2 = calloc((size_t)m->dn2, sizeof(block_t));
    for (int i = 0; i < m->dn2; i++) block_init(&m->db2[i], &p, m->ddim2, m->mult);
    m->d_nw = take(&p, dd); m->d_nb = take(&p, dd);
    m->d_out = take(&p, 2 * NBIN * dd); m->d_outb = take(&p, 2 * NBIN);
    m->d_pit = take(&p, PBINS * dd); m->d_pitb = take(&p, PBINS);
    m->d_hout = take(&p, 2 * NBIN * dd); m->d_houtb = take(&p, 2 * NBIN);
    m->d_voi = take(&p, dd); m->d_voib = take(&p, 1);
    m->hq = calloc(2 * NBIN + PBINS, sizeof(float));
    m->mem_o = calloc(2 * d, sizeof(float));
    m->scratch = calloc((size_t)3 * m->big * (m->mult + 2) + 3 * (size_t)m->big + 2 * NBIN, sizeof(float));
    m->e3 = calloc(3 * e, sizeof(float));
    fft_init(&m->f640, AWIN);
    for (int i = 0; i < AWIN; i++) m->win[i] = (float)(0.5 - 0.5 * cos(2.0 * M_PI * i / AWIN));
    enc_reset(m); dec_reset(m);
    return m;
}

void pace_net_close(pace_net_t *m) {
    if (!m) return;
    for (int i = 0; i < m->en1; i++) free(m->eb1[i].hist);
    for (int i = 0; i < m->en2; i++) free(m->eb2[i].hist);
    for (int i = 0; i < m->dn1; i++) free(m->db1[i].hist);
    for (int i = 0; i < m->dn2; i++) free(m->db2[i].hist);
    free(m->eb1); free(m->eb2); free(m->db1); free(m->db2);
    fft_free(&m->f640);
    free(m->hq); free(m->mem_o); free(m->scratch); free(m->e3); free(m->weights); free(m);
}

void pace_reset_encoder(pace_net_t *m) { enc_reset(m); }
void pace_reset_decoder(pace_net_t *m) { dec_reset(m); }
