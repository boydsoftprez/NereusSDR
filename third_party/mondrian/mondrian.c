/* Mondrian: neural digital voice for HF radio. See mondrian.h. MIT license. */
#include "mondrian.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------ numerology */
#define FS 8000
#define NFFT 160
#define NCP 32
#define NSYM (NFFT + NCP)
#define K0 7
#define NC 47
#define ND 4
#define NF (ND + 1)
#define NSLOT 3
#define NV (NC - NSLOT)
#define OS 4
#define NBIG (OS * NFFT)
#define CLIP_DB 1.0
#define CLIP_ITERS 4
#define NWIN 4
#define TX_TAPS 71
#define TX_GAIN 0.5f /* modem audio = real(envelope) * TX_GAIN, peaks near 0.8 */
#define FRAME (NF * NSYM)

#define HOP 160
#define AWIN 640
#define NBIN (AWIN / 2 + 1)
#define NFEAT (3 * NBIN)      /* log magnitude, then phase advance as cos and sin */
#define RATIO 3
#define DWK 7
#define NBANK 4
#define ID_BLOCK 120

typedef struct { float re, im; } cpx;

/* ------------------------------------------------------------------- FFT */
/* Small mixed-radix complex FFT (any length; used for 160 and 640). */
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
struct mondrian {
    float *weights;
    int edim, en1, en2, ddim, ddim2, dn1, dn2, mult;   /* ddim at 33 frames/s, ddim2 at 100 */
    int big;                   /* the largest width */
    fft_t f160, f640;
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
    block_t *db1, *db2;
    float dhist[3][3 * NV];
    float ola[AWIN];
    int d_skip;                /* hops still to drop at the start */
    /* harmonic source (weight file version 3) */
    int harm;
    const float *d_pit, *d_pitb, *d_hout, *d_houtb, *d_voi, *d_voib;
    uint32_t rng;              /* phases of the noise part in voiced frames */
    float *hq;                 /* 2 * NBIN gains, then PBINS pitch scores */
    float srcbuf[AWIN];        /* last 640 samples of the source */
    double src_ph;             /* phase of the fundamental */
    float src_prev;            /* pitch of the previous frame, Hz; < 0 at the start */

    /* receiver tables */
    const float *bank;         /* NBANK x NC x NC complex */

    /* transmitter */
    cpx pilot[2][NC], eoo[NC];  /* frame pilots; end-of-transmission symbol */
    float fir[TX_TAPS], firhist[TX_TAPS];
    float carry[NWIN];
    float sbuf[MONDRIAN_SPEECH_FRAME];
    int sfill, tx_sym, tx_frame, id_on, id_pos;
    float id_bits[ID_BLOCK];

    void *rx;                  /* receiver state (rx.inc) */
};

static const int SLOT0[NSLOT] = {5, 20, 35};
static int slot_carrier(int j, int i) { return SLOT0[i] + 3 * j; }
static int is_slot(int j, int k) {
    for (int i = 0; i < NSLOT; i++) if (slot_carrier(j, i) == k) return 1;
    return 0;
}

/* ---------------------------------------------------------------- encoder */
static void enc_reset(mondrian_t *m) {
    memset(m->abuf, 0, sizeof m->abuf);
    memset(m->fhist, 0, sizeof m->fhist);
    memset(m->prev_re, 0, sizeof m->prev_re); memset(m->prev_im, 0, sizeof m->prev_im);
    for (int i = 0; i < m->en1; i++) memset(m->eb1[i].hist, 0, sizeof(float) * DWK * m->edim);
    for (int i = 0; i < m->en2; i++) memset(m->eb2[i].hist, 0, sizeof(float) * DWK * m->edim);
}

void mondrian_encode_frame(mondrian_t *m, const float *speech, float *sym) {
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
static void source_step(mondrian_t *m, float f0, cpx *E) {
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

static void dec_reset(mondrian_t *m) {
    memset(m->srcbuf, 0, sizeof m->srcbuf);
    m->src_ph = 0; m->src_prev = -1; m->rng = 1;
    memset(m->dhist, 0, sizeof m->dhist);
    memset(m->ola, 0, sizeof m->ola);
    m->d_skip = AWIN / HOP - 1;
    for (int i = 0; i < m->dn1; i++) memset(m->db1[i].hist, 0, sizeof(float) * DWK * m->ddim);
    for (int i = 0; i < m->dn2; i++) memset(m->db2[i].hist, 0, sizeof(float) * DWK * m->ddim2);
}

int mondrian_decode_frame(mondrian_t *m, const float *sym, const float *csi, float *out) {
    int d = m->ddim, d2 = m->ddim2, nout = 0;
    float *x = m->scratch + 3 * (size_t)m->big * (m->mult + 2);
    float *lat = x + m->big, *o = lat + m->big;
    cpx spec[AWIN], tm[AWIN];
    memmove(m->dhist[0], m->dhist[1], sizeof(float) * 2 * 3 * NV);
    memcpy(m->dhist[2], sym, sizeof(float) * 2 * NV);
    for (int i = 0; i < NV; i++) m->dhist[2][2 * NV + i] = 0.5f * csi[i];
    for (int t = 0; t < 3; t++)
        matvec(m->d_inp + (size_t)t * d * 3 * NV, t == 0 ? m->d_inpb : NULL, m->dhist[t], lat, d, 3 * NV);
    for (int i = 0; i < m->dn1; i++) block_step(&m->db1[i], lat, m->scratch);
    for (int h = 0; h < RATIO; h++) {
        matvec(m->d_up + (size_t)h * d2 * d, m->d_upb, lat, x, d2, d);
        for (int i = 0; i < m->dn2; i++) block_step(&m->db2[i], x, m->scratch);
        layernorm(m->d_nw, m->d_nb, x, m->scratch, d2);
        matvec(m->d_out, m->d_outb, m->scratch, o, 2 * NBIN, d2);
        /* Voiced frame (weight file version 3): harmonics from the source,
         * and the first head keeps its magnitudes but gets random phases, so
         * it adds noise only. Unvoiced: the first head alone. */
        float vs = 0;
        int voiced = 0;
        if (m->harm) { matvec(m->d_voi, m->d_voib, m->scratch, &vs, 1, d2); voiced = vs > 0; }
        for (int k = 0; k < NBIN; k++) {
            float mag = expf(o[k] > 7.0f ? 7.0f : o[k]) - 1e-2f, ph = o[NBIN + k];
            if (voiced && m->rng) {
                m->rng = m->rng * 1664525u + 1013904223u; if (!m->rng) m->rng = 1;
                ph += (float)(m->rng >> 8) * (float)(2.0 * M_PI / 16777216.0);
            }
            spec[k].re = mag * cosf(ph);
            spec[k].im = mag * sinf(ph);
        }
        if (m->harm) {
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

void mondrian_decoder_noise(mondrian_t *m, int on) { m->rng = on ? 1 : 0; }

/* ------------------------------------------------------------ station ID */
static const char A1[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char A4[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const int8_t ID_SYNC[12] = {1, 1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1};
#define ID_INFO 43
#define ID_CRC 11
#define ID_K (ID_INFO + ID_CRC)

static int idx_of(const char *alpha, char c) {
    const char *p = strchr(alpha, c);
    return (p && c) ? (int)(p - alpha) : -1;
}

static long pack_call(const char *call) {
    char c[8] = "      ";
    char u[16];
    int n = 0;
    for (; call[n] && n < 15; n++) u[n] = (char)((call[n] >= 'a' && call[n] <= 'z') ? call[n] - 32 : call[n]);
    u[n] = 0;
    int off;
    if (n >= 3 && u[2] >= '0' && u[2] <= '9') off = 0;
    else if (n >= 2 && u[1] >= '0' && u[1] <= '9') off = 1;
    else return -1;
    if (n + off > 6) return -1;
    memcpy(c + off, u, (size_t)n);
    int i0 = idx_of(A1, c[0]), i1 = idx_of(A1 + 1, c[1]), i2 = idx_of(A1 + 1, c[2]);
    if (i0 < 0 || i1 < 0 || i2 < 0 || i2 > 9) return -1;
    long v = ((long)i0 * 36 + i1) * 10 + i2;
    for (int i = 3; i < 6; i++) {
        int a = idx_of(A4, c[i]);
        if (a < 0) return -1;
        v = v * 27 + a;
    }
    return v;
}

static void unpack_call(long v, char *out) {
    char s[7];
    for (int i = 5; i >= 3; i--) { s[i] = A4[v % 27]; v /= 27; }
    s[2] = (char)('0' + v % 10); v /= 10;
    s[1] = A1[1 + v % 36]; v /= 36;
    s[0] = v < 37 ? A1[v] : '?';
    s[6] = 0;
    int a = 0, b = 5;
    while (s[a] == ' ') a++;
    while (b > a && s[b] == ' ') b--;
    memcpy(out, s + a, (size_t)(b - a + 1));
    out[b - a + 1] = 0;
}

static int pack_grid(const char *g) {
    if (!g || strlen(g) < 4) return 32400;
    int a = (g[0] | 32) - 'a', b = (g[1] | 32) - 'a';
    if (a < 0 || a > 17 || b < 0 || b > 17 || g[2] < '0' || g[2] > '9' || g[3] < '0' || g[3] > '9') return 32400;
    return (a * 18 + b) * 100 + (g[2] - '0') * 10 + (g[3] - '0');
}

static void unpack_grid(int v, char *out) {
    if (v >= 32400) { out[0] = 0; return; }
    out[0] = (char)('A' + v / 1800); out[1] = (char)('A' + v / 100 % 18);
    out[2] = (char)('0' + v % 100 / 10); out[3] = (char)('0' + v % 10); out[4] = 0;
}

static int id_crc(const int8_t *bits, int n) {
    int r = 0;
    for (int i = 0; i < n; i++) {
        r ^= bits[i] << (ID_CRC - 1);
        r = (r & (1 << (ID_CRC - 1))) ? ((r << 1) ^ 0x385) : (r << 1);
        r &= (1 << ID_CRC) - 1;
    }
    return r ^ 0x5A5;   /* so that all zeros (idle) is not a valid block */
}

static int parity(int v) { int p = 0; while (v) { p ^= v & 1; v >>= 1; } return p; }

int mondrian_tx_set_id(mondrian_t *m, const char *call, const char *grid) {
    m->id_on = 0;
    m->id_pos = 0;
    if (!call || !call[0]) return 0;
    long c = pack_call(call);
    if (c < 0) return -1;
    int g = pack_grid(grid);
    int8_t info[ID_K], cw[ID_BLOCK];
    for (int i = 0; i < 28; i++) info[i] = (int8_t)((c >> (27 - i)) & 1);
    for (int i = 0; i < 15; i++) info[28 + i] = (int8_t)((g >> (14 - i)) & 1);
    int r = id_crc(info, ID_INFO);
    for (int i = 0; i < ID_CRC; i++) info[ID_INFO + i] = (int8_t)((r >> (ID_CRC - 1 - i)) & 1);
    memcpy(cw, ID_SYNC, 12);
    int state = 0;
    for (int i = ID_K - 6; i < ID_K; i++) state = ((state << 1) | info[i]) & 0x3F;
    for (int i = 0; i < ID_K; i++) {
        int reg = (state << 1) | info[i];
        cw[12 + 2 * i] = (int8_t)parity(reg & 0133);
        cw[12 + 2 * i + 1] = (int8_t)parity(reg & 0171);
        state = reg & 0x3F;
    }
    for (int i = 0; i < ID_BLOCK; i++) m->id_bits[(i * 49) % ID_BLOCK] = 1.0f - 2.0f * cw[i];
    m->id_on = 1;
    return 0;
}

/* ------------------------------------------------------------ transmitter */
static double bessel_i0(double x) {
    double s = 1, t = 1;
    for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
    return s;
}

static void tx_tables(mondrian_t *m) {
    for (int r = 0; r < 2; r++)
        for (int k = 0; k < NC; k++) {
            double ph = (r ? 1.0 : -1.0) * M_PI * k * (k + 1) / NC;
            m->pilot[r][k].re = (float)cos(ph); m->pilot[r][k].im = (float)sin(ph);
        }
    for (int k = 0; k < NC; k++) {                   /* Zadoff-Chu root 2 */
        double ph = -2.0 * M_PI * k * (k + 1) / NC;
        m->eoo[k].re = (float)cos(ph); m->eoo[k].im = (float)sin(ph);
    }
    const double lo = 235.0, hi = 2765.0, beta = 2.4;
    for (int i = 0; i < TX_TAPS; i++) {
        double n = i - (TX_TAPS - 1) / 2.0, a = 2.0 * i / (TX_TAPS - 1) - 1.0;
        double sh = n == 0 ? 2 * hi / FS : sin(2 * M_PI * hi / FS * n) / (M_PI * n);
        double sl = n == 0 ? 2 * lo / FS : sin(2 * M_PI * lo / FS * n) / (M_PI * n);
        m->fir[i] = (float)((sh - sl) * bessel_i0(beta * sqrt(1 - a * a)) / bessel_i0(beta));
    }
}

void mondrian_tx_reset(mondrian_t *m) {
    enc_reset(m);
    memset(m->firhist, 0, sizeof m->firhist);
    memset(m->carry, 0, sizeof m->carry);
    m->sfill = m->tx_sym = m->tx_frame = 0;
    m->id_pos = 0;
}

static void normalize(cpx *X, int n) {
    float p = 0;
    for (int k = 0; k < n; k++) p += X[k].re * X[k].re + X[k].im * X[k].im;
    float g = 1.0f / sqrtf(p / n + 1e-9f);
    for (int k = 0; k < n; k++) { X[k].re *= g; X[k].im *= g; }
}

/* Unit power, then clip the envelope and drop the splatter, repeated. */
static void shape(mondrian_t *m, cpx *X) {
    cpx F[NBIG], x[NBIG];
    const float A = powf(10.0f, CLIP_DB / 20.0f), s = 1.0f / sqrtf((float)NC);
    normalize(X, NC);
    for (int it = 0; it < CLIP_ITERS; it++) {
        memset(F, 0, sizeof F);
        memcpy(F + K0, X, sizeof(cpx) * NC);
        fft_inv(&m->f640, F, x);
        for (int i = 0; i < NBIG; i++) {
            x[i].re *= s; x[i].im *= s;
            float mag = sqrtf(x[i].re * x[i].re + x[i].im * x[i].im);
            if (mag > A) { x[i].re *= A / mag; x[i].im *= A / mag; }
        }
        fft_fwd(&m->f640, x, F);
        memcpy(X, F + K0, sizeof(cpx) * NC);
        normalize(X, NC);
    }
}

/* One OFDM symbol -> 192 modem samples (prefix, taper, band-pass). */
static int emit_symbol(mondrian_t *m, const cpx *X, float *out) {
    cpx F[NFFT], x[NFFT];
    float ext[NCP + NFFT + NWIN];
    const float s = 1.0f / sqrtf((float)NC);
    memset(F, 0, sizeof F);
    memcpy(F + K0, X, sizeof(cpx) * NC);
    fft_inv(&m->f160, F, x);
    for (int i = 0; i < NCP; i++) ext[i] = x[NFFT - NCP + i].re * s;
    for (int i = 0; i < NFFT; i++) ext[NCP + i] = x[i].re * s;
    for (int i = 0; i < NWIN; i++) ext[NCP + NFFT + i] = x[i].re * s;
    for (int i = 0; i < NWIN; i++) {
        float r = 0.5f - 0.5f * cosf((float)M_PI * (i + 0.5f) / NWIN);
        ext[i] = ext[i] * r + m->carry[i];
        m->carry[i] = ext[NCP + NFFT + i] * (1.0f - r);
    }
    for (int i = 0; i < NSYM; i++) {
        memmove(m->firhist, m->firhist + 1, sizeof(float) * (TX_TAPS - 1));
        m->firhist[TX_TAPS - 1] = ext[i];
        out[i] = TX_GAIN * dot(m->fir, m->firhist, TX_TAPS);
    }
    return NSYM;
}

static int tx_latent(mondrian_t *m, const float *sym, float *out) {
    cpx X[NC], v[NV];
    int n = 0, j = m->tx_sym;
    if (j == 0) n += emit_symbol(m, m->pilot[m->tx_frame & 1], out);
    for (int i = 0; i < NV; i++) { v[i].re = sym[2 * i]; v[i].im = sym[2 * i + 1]; }
    normalize(v, NV);
    for (int k = 0, i = 0; k < NC; k++)
        if (!is_slot(j, k)) X[k] = v[i++];
    for (int i = 0; i < NSLOT; i++) {
        int b = (i + j) % NSLOT;
        float bit = m->id_on ? m->id_bits[(m->id_pos + b) % ID_BLOCK] : 1.0f;
        X[slot_carrier(j, i)].re = bit; X[slot_carrier(j, i)].im = 0;
    }
    shape(m, X);
    n += emit_symbol(m, X, out + n);
    if (++m->tx_sym == ND) { m->tx_sym = 0; m->tx_frame++; m->id_pos = (m->id_pos + NSLOT) % ID_BLOCK; }
    return n;
}

int mondrian_tx(mondrian_t *m, const float *speech, int n, float *out) {
    int nout = 0;
    float sym[2 * NV];
    while (n > 0) {
        int take_n = MONDRIAN_SPEECH_FRAME - m->sfill;
        if (take_n > n) take_n = n;
        memcpy(m->sbuf + m->sfill, speech, sizeof(float) * (size_t)take_n);
        m->sfill += take_n; speech += take_n; n -= take_n;
        if (m->sfill == MONDRIAN_SPEECH_FRAME) {
            mondrian_encode_frame(m, m->sbuf, sym);
            nout += tx_latent(m, sym, out + nout);
            m->sfill = 0;
        }
    }
    return nout;
}

int mondrian_tx_end(mondrian_t *m, float *out) {
    int nout = 0;
    float zero[MONDRIAN_SPEECH_FRAME] = {0};
    if (m->sfill) nout += mondrian_tx(m, zero, MONDRIAN_SPEECH_FRAME - m->sfill, out);
    while (m->tx_sym) nout += mondrian_tx(m, zero, MONDRIAN_SPEECH_FRAME, out + nout);
    nout += emit_symbol(m, m->pilot[m->tx_frame & 1], out + nout);
    nout += emit_symbol(m, m->eoo, out + nout);       /* end marker, sent twice */
    nout += emit_symbol(m, m->eoo, out + nout);
    for (int i = 0; i < NWIN + TX_TAPS - 1; i++) {      /* taper tail and filter tail */
        memmove(m->firhist, m->firhist + 1, sizeof(float) * (TX_TAPS - 1));
        m->firhist[TX_TAPS - 1] = i < NWIN ? m->carry[i] : 0;
        out[nout++] = TX_GAIN * dot(m->fir, m->firhist, TX_TAPS);
    }
    memset(m->carry, 0, sizeof m->carry);
    return nout;
}

/* --------------------------------------------------------------- receiver */
#include "rx.inc"

/* ------------------------------------------------------------- open/close */
/* Version 4 of the weights file: the same numbers as version 3, but as tables of
 * rows, columns and bits (int32). 32 bits: floats. 8 bits: one float scale per
 * row, then the rows as signed bytes. Version 5 (Mondrian Lite): the same with
 * one more number in the header, the decoder's width at 100 frames/s. */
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
mondrian_t *mondrian_open(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    int32_t hdr[9], d2 = 0;
    if (fread(hdr, 4, 9, f) != 9 || memcmp(hdr, "MDRN", 4) || hdr[1] < 2 || hdr[1] > 5 || (hdr[1] == 5 && (fread(&d2, 4, 1, f) != 1 || d2 < 1))) { fclose(f); return NULL; }
    mondrian_t *m = calloc(1, sizeof *m);
    m->edim = hdr[2]; m->en1 = hdr[3]; m->en2 = hdr[4];
    m->ddim = hdr[5]; m->dn1 = hdr[6]; m->dn2 = hdr[7]; m->mult = hdr[8];
    m->ddim2 = d2 ? d2 : m->ddim;
    m->harm = hdr[1] >= 3;
    m->big = m->edim > m->ddim ? m->edim : m->ddim;
    if (m->ddim2 > m->big) m->big = m->ddim2;
    size_t eb = (size_t)m->edim * (DWK + 5) + 2 * (size_t)m->edim * m->edim * m->mult + (size_t)m->edim * m->mult;
    size_t db = (size_t)m->ddim * (DWK + 5) + 2 * (size_t)m->ddim * m->ddim * m->mult + (size_t)m->ddim * m->mult;
    size_t db2 = (size_t)m->ddim2 * (DWK + 5) + 2 * (size_t)m->ddim2 * m->ddim2 * m->mult + (size_t)m->ddim2 * m->mult;
    size_t n = (size_t)3 * m->edim * NFEAT + m->edim + (size_t)(m->en1 + m->en2) * eb
             + (size_t)3 * m->edim * m->edim + m->edim + 2 * (size_t)m->edim + (size_t)2 * NV * m->edim + 2 * NV
             + (size_t)3 * m->ddim * 3 * NV + m->ddim + (size_t)m->dn1 * db + (size_t)m->dn2 * db2
             + (size_t)3 * m->ddim2 * m->ddim + m->ddim2 + 2 * (size_t)m->ddim2 + (size_t)2 * NBIN * m->ddim2 + 2 * NBIN
             + (m->harm ? (size_t)(PBINS + 2 * NBIN + 1) * (m->ddim2 + 1) : 0)
             + (size_t)NBANK * NC * NC * 2;
    m->weights = malloc(n * sizeof(float));
    if (!m->weights || !(hdr[1] >= 4 ? read_tables(f, m->weights, n) : fread(m->weights, sizeof(float), n, f) == n)) {
        fclose(f); free(m->weights); free(m); return NULL;
    }
    fclose(f);
    const float *p = m->weights;
    int e = m->edim, d = m->ddim, dd = m->ddim2;
    m->e_inp = take(&p, (size_t)3 * e * NFEAT); m->e_inpb = take(&p, e);
    m->eb1 = calloc((size_t)m->en1, sizeof(block_t));
    for (int i = 0; i < m->en1; i++) block_init(&m->eb1[i], &p, e, m->mult);
    m->e_down = take(&p, (size_t)3 * e * e); m->e_downb = take(&p, e);
    m->eb2 = calloc((size_t)m->en2, sizeof(block_t));
    for (int i = 0; i < m->en2; i++) block_init(&m->eb2[i], &p, e, m->mult);
    m->e_nw = take(&p, e); m->e_nb = take(&p, e);
    m->e_out = take(&p, (size_t)2 * NV * e); m->e_outb = take(&p, 2 * NV);
    m->d_inp = take(&p, (size_t)3 * d * 3 * NV); m->d_inpb = take(&p, d);
    m->db1 = calloc((size_t)m->dn1, sizeof(block_t));
    for (int i = 0; i < m->dn1; i++) block_init(&m->db1[i], &p, d, m->mult);
    m->d_up = take(&p, (size_t)3 * dd * d); m->d_upb = take(&p, dd);
    m->db2 = calloc((size_t)m->dn2, sizeof(block_t));
    for (int i = 0; i < m->dn2; i++) block_init(&m->db2[i], &p, dd, m->mult);
    m->d_nw = take(&p, dd); m->d_nb = take(&p, dd);
    m->d_out = take(&p, (size_t)2 * NBIN * dd); m->d_outb = take(&p, 2 * NBIN);
    if (m->harm) {
        m->d_pit = take(&p, (size_t)PBINS * dd); m->d_pitb = take(&p, PBINS);
        m->d_hout = take(&p, (size_t)2 * NBIN * dd); m->d_houtb = take(&p, 2 * NBIN);
        m->d_voi = take(&p, dd); m->d_voib = take(&p, 1);
    }
    m->hq = calloc(2 * NBIN + PBINS, sizeof(float));
    m->bank = take(&p, (size_t)NBANK * NC * NC * 2);
    m->scratch = calloc((size_t)3 * m->big * (m->mult + 2) + 3 * (size_t)m->big + 2 * NBIN, sizeof(float));
    m->e3 = calloc((size_t)3 * e, sizeof(float));
    fft_init(&m->f160, NFFT);
    fft_init(&m->f640, AWIN);
    for (int i = 0; i < AWIN; i++) m->win[i] = (float)(0.5 - 0.5 * cos(2.0 * M_PI * i / AWIN));
    tx_tables(m);
    mondrian_tx_reset(m);
    dec_reset(m);
    rx_open(m);
    return m;
}

void mondrian_close(mondrian_t *m) {
    if (!m) return;
    rx_close(m);
    for (int i = 0; i < m->en1; i++) free(m->eb1[i].hist);
    for (int i = 0; i < m->en2; i++) free(m->eb2[i].hist);
    for (int i = 0; i < m->dn1; i++) free(m->db1[i].hist);
    for (int i = 0; i < m->dn2; i++) free(m->db2[i].hist);
    free(m->eb1); free(m->eb2); free(m->db1); free(m->db2);
    fft_free(&m->f160); fft_free(&m->f640);
    free(m->hq); free(m->scratch); free(m->e3); free(m->weights); free(m);
}
