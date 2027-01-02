/* Which digital voice mode is on the radio? How to use it is in dvdetect.h, why it works in docs/how_it_works.md of https://github.com/ibelinp/ham-digitalvoice-detector
   Every score is -log10 of how unlikely it is in noise.
   1. Five of the modes repeat the first 32 samples of every symbol at its end. How far apart, and in what rhythm, gives three groups, the timing and the tuning.
   2. The known symbols at that place say which mode it is. RADE V2 has none: there the power on its carriers must look right.
   3. PACE has one carrier and nothing repeated: its start is two chirps, and halfway 4 of every 60 symbols are known. */
#include "dvdetect.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265358979323846
#define L10 2.302585092994046
#define FS 8000
#define HOP 160                                          /* a step, 20 ms */
#define TAPS 129
#define CAP 40000                                        /* filtered audio kept: at least the last KEEP samples */
#define KEEP 18000
#define RING 1024                                        /* running sums kept, by place */
#define NWIN 4
#define NSHIFT 21
#define CALL 8.f                                         /* a call */
#define END 125                                          /* so many steps without half a call end it */
#define MAXK 90
/* fading: frames are 120 ms, all modes */
#define LONG 125                                         /* frames kept, 15 s */
#define CALM 34                                          /* for the steady number, 4 s */
#define QUICK 17                                         /* for the quick one, 2 s */
#define NQ 31                                            /* quick ones kept, 15 s */
#define NTAP 8
#define MAXC 47

typedef struct { float re, im; } cf;
static const double WIN[NWIN] = {.25, .5, 1, 2};
enum { WIDE, NARROW, BAND2, BANDR, NBAND };
static const struct { int L, S, lo, hi, group; } B[NBAND] = {{160, 192, 300, 2700, 0}, {160, 192, 650, 2300, 0}, {288, 320, 1000, 2000, 1}, {128, 160, 950, 1990, 2}};
static const struct { int L, S, off, first, last; } G[2] = {{160, 192, 2, 5, 56}, {288, 320, 4, 36, 73}};      /* tunings tried: +-off carriers; carriers looked at: first to last - 1 */
static const struct { int mode, g, bin, n, kinds, period; } M[4] = {{DVD_RADE_V1, 0, 15, 30, 1, 5}, {DVD_NORA_V1, 0, 16, 29, 2, 10}, {DVD_MONDRIAN, 0, 7, 47, 2, 10}, {DVD_NORA_V2, 1, 40, 29, 6, 6}};
static const signed char BARKER[13] = {1, 1, 1, 1, 1, -1, -1, 1, 1, -1, 1, -1, 1};
static const unsigned char N2C[6][3] = {{0, 10, 19}, {6, 16, 26}, {3, 13, 23}, {0, 10, 19}, {6, 16, 26}, {3, 13, 23}}, N2V[6][3] = {{3, 1, 1}, {0, 1, 0}, {0, 0, 2}, {3, 2, 1}, {3, 1, 3}, {1, 2, 1}};      /* NORA V2's pilots: carrier, quarter turns */
static const double R2[14] = {.05, .12, .35, .81, 1.09, 1.59, 2.17, 1.58, 1.24, 1.83, 1.47, 1.01, .55, .14};      /* RADE V2's power on its carriers */

/* PACE, at 1000 samples a second */
#define NCH 9                                            /* channels, 25 Hz apart */
#define RT 193
#define PCAP 4096
#define PKEEP 2300
#define FR 120
static const int WHERE[6] = {0, 20, 20, 5, 18, 7}, LOOKS[7][2] = {{4, 1}, {4, 2}, {8, 1}, {4, 4}, {8, 2}, {8, 3}, {4, 6}};
#define F4 30
#define F8 60
#define T4 24                                            /* tables kept */
#define T8 17

typedef struct { long long at, from; double f; float score; int fresh; } hit;      /* the best look: place where the pattern begins, first sample looked at, tuning */
typedef struct {
    int mode, n, sure, heard, away, other, count, nc, c, quicks; long long at, k; double f, slide;      /* sure: frames up to the last one heard for certain; heard: up to the last one that seemed so; away: frames since */
    cf h[LONG][MAXC]; double t[LONG], hz[MAXC]; float clear[LONG], quick[NQ];
} track;

struct dvd {
    long long n;                                         /* samples taken in */
    int fill, every, hop; float in[HOP];
    /* filtered audio, one line per band, and what it gives; all begin at sample `base` */
    long long base; float x[TAPS - 1 + HOP]; cf h[NBAND][TAPS]; cf *z[NBAND]; cf *b[NBAND], *c[NBAND]; float *c2[NBAND]; long long bn[NBAND], cn[NBAND];
    cf sm[NBAND][NWIN][RING]; float sr[NBAND][NWIN][RING], sa[NBAND][NWIN][RING]; long long sn[NBAND][NWIN];
    cf *dft[2], dftr[18][128], *tpl[4];                  /* carriers' waves; pilots times shifts */
    float prior[NSHIFT];
    /* PACE */
    float px[RT - 1 + HOP]; cf ph[NCH][RT], turn[320]; long long pbase, pn; cf *X[NCH], *V[NCH]; float *E[NCH], *e4; cf up[6][60]; float chirp[2][60]; float *old;
    cf t4[6][4][F4], t8[6][8][F8]; unsigned short *q4[T4], *q8[T8]; long long looked;
    float look, lookf, start, startf; long long startt;
    float P[DVD_MODES], F[DVD_MODES]; dvd_state s; long long seen; int next, times; float votes[8][2];
    double lag[2], now[2], look2[7], like[5], f2, first; int fresh, count; hit hits[DVD_MODES]; track tr;      /* RADE V2's tuning: neighbouring symbols, and the shape of the band */
};

static cf cis(double a) { cf r = {(float)cos(a), (float)sin(a)}; return r; }
static float flog(float x) {                             /* natural logarithm, good to 1e-5, for x > 0; the compiler can do several at once */
    union { float f; int i; } u; u.f = x; int e = (u.i - 0x3f2aaaab) >> 23; u.i -= e * (1 << 23); float m = u.f - 1, s = m / (2 + m), w = s * s;
    return (float)e * .69314718f + s * (2 + w * (.6666667f + w * (.4f + w * (.2857143f + w * .2222222f))));
}
static double tail(int n, double v) { double a = 1, c = 1; if (v < 0) v = 0; for (int i = 1; i < n; i++) { c *= v / i; a += c; } return v / L10 - log10(a); }
static double both(double a, double b) { double s = a + b; return s - log10(1 + s * L10); }      /* two independent chances multiply to this or less */
static int symbols(int w, int L, int S) { return (int)((WIN[w] * FS - L - 32) / S) + 1; }

void dvd_close(dvd *d) {
    if (!d) return;
    for (int b = 0; b < NBAND; b++) { free(d->z[b]); free(d->b[b]); free(d->c[b]); free(d->c2[b]); }
    for (int g = 0; g < 2; g++) free(d->dft[g]);
    for (int m = 0; m < 4; m++) free(d->tpl[m]);
    for (int c = 0; c < NCH; c++) { free(d->X[c]); free(d->V[c]); free(d->E[c]); }
    for (int i = 0; i < T4; i++) free(d->q4[i]);
    for (int i = 0; i < T8; i++) free(d->q8[i]);
    free(d->e4); free(d->old); free(d);
}

void dvd_reset(dvd *d) {
    d->n = d->base = d->pbase = d->pn = 0; d->fill = d->hop = 0; memset(d->x, 0, sizeof d->x); memset(d->px, 0, sizeof d->px);
    for (int b = 0; b < NBAND; b++) { d->bn[b] = d->cn[b] = 0; for (int w = 0; w < NWIN; w++) d->sn[b][w] = 0; }
    memset(d->e4, 0, PCAP * sizeof(float)); memset(d->old, 0, sizeof(float) * 120 * NCH * 6); d->looked = 0; d->look = d->lookf = d->start = d->startf = 0; d->startt = -999;
    memset(d->P, 0, sizeof d->P); memset(d->F, 0, sizeof d->F); d->s.mode = DVD_NONE; d->s.score = d->s.tune = 0; d->s.time = 0; d->seen = 0; d->next = -1; d->times = 0; memset(d->votes, 0, sizeof d->votes); memset(d->lag, 0, sizeof d->lag); memset(d->look2, 0, sizeof d->look2); d->count = d->fresh = 0;
    memset(d->hits, 0, sizeof d->hits); d->tr.mode = DVD_NONE; d->tr.n = d->tr.sure = d->tr.heard = d->tr.away = d->tr.quicks = 0; d->s.fade = d->s.fade_top = 0;
}

dvd *dvd_open(void) {
    dvd *d = calloc(1, sizeof *d); int ok = d != NULL; if (!d) return NULL;
#define NEW(p, n) (ok &= ((p) = calloc((size_t)(n), sizeof *(p))) != NULL)
    for (int b = 0; b < NBAND; b++) { NEW(d->z[b], CAP); NEW(d->b[b], CAP); NEW(d->c[b], CAP); NEW(d->c2[b], CAP); }
    for (int g = 0; g < 2; g++) NEW(d->dft[g], (G[g].last - G[g].first) * G[g].L);
    for (int m = 0; m < 4; m++) NEW(d->tpl[m], M[m].kinds * NSHIFT * M[m].n);
    for (int c = 0; c < NCH; c++) { NEW(d->X[c], PCAP); NEW(d->V[c], PCAP); NEW(d->E[c], PCAP); }
    for (int i = 0; i < T4; i++) NEW(d->q4[i], 6 * FR * NCH * F4);
    for (int i = 0; i < T8; i++) NEW(d->q8[i], 6 * FR * NCH * F8);
    NEW(d->e4, PCAP); NEW(d->old, 120 * NCH * 6);
    if (!ok) { dvd_close(d); return NULL; }
    for (int b = 0; b < NBAND; b++) {                    /* band filters: Hamming window, turned to the middle of the band; stored back to front */
        double w = (B[b].hi - B[b].lo) / 2., f = (B[b].hi + B[b].lo) / 2., t[TAPS], s = 0;
        for (int i = 0; i < TAPS; i++) { double u = i - TAPS / 2, a = 2 * w / FS * u; t[i] = (u == 0 ? 1 : sin(PI * a) / (PI * a)) * (.54 - .46 * cos(2 * PI * i / (TAPS - 1))); s += t[i]; }
        for (int i = 0; i < TAPS; i++) { cf q = cis(2 * PI * f * (i - TAPS / 2) / FS); q.re *= (float)(t[i] / s); q.im *= (float)(t[i] / s); d->h[b][TAPS - 1 - i] = q; }
    }
    for (int g = 0; g < 2; g++) for (int k = G[g].first; k < G[g].last; k++) for (int i = 0; i < G[g].L; i++) d->dft[g][(k - G[g].first) * G[g].L + i] = cis(-2 * PI * k * (i - 8) / G[g].L);
    for (int k = 0; k < 18; k++) for (int i = 0; i < 128; i++) d->dftr[k][i] = cis(-2 * PI * (15 + k) * (i - 8) / 128);
    for (int s = 0; s < NSHIFT; s++) { double u = (2 * s - 20) / 7.; d->prior[s] = (float)(u * u / 2); }
    for (int m = 0; m < 4; m++) for (int k = 0; k < M[m].kinds; k++) for (int s = 0; s < NSHIFT; s++) for (int c = 0; c < M[m].n; c++) {      /* the pilot's conjugate, times the turn a shift gives */
        double a = 2 * PI * c * (2 * s - 20) / G[M[m].g].L, size = 1;
        if (M[m].mode == DVD_RADE_V1) a += BARKER[c % 13] < 0 ? PI : 0;
        else if (M[m].mode == DVD_NORA_V2) { size = 0; for (int i = 0; i < 3; i++) if (N2C[k][i] == c) { size = 1; a -= PI / 2 * N2V[k][i]; } }
        else a += (k ? -1 : 1) * PI * c * (c + 1) / M[m].n;
        cf q = cis(a); q.re *= (float)size; q.im *= (float)size; d->tpl[m][(k * NSHIFT + s) * M[m].n + c] = q;
    }
    {                                                    /* PACE: root raised cosine, 16 samples a symbol, one copy for each channel */
        double r[RT], s = 0; for (int i = 0; i < RT; i++) { double t = (i - 96) / 16. + 1e-9, q = .8 * t; r[i] = (sin(PI * t * .8) + q * cos(PI * t * 1.2)) / (PI * t * (1 - q * q)); s += r[i] * r[i]; }
        for (int c = 0; c < NCH; c++) for (int i = 0; i < RT; i++) { cf q = cis(2 * PI * (1400 + 25 * c) * i / FS); q.re *= (float)(r[i] / sqrt(s)); q.im *= (float)(r[i] / sqrt(s)); d->ph[c][RT - 1 - i] = q; }
        for (int i = 0; i < 320; i++) d->turn[i] = cis(-2 * PI * i / 320);
        for (int j = 0; j < 6; j++) for (int k = 0; k < 60; k++) d->up[j][k] = cis(-2 * PI * (-12.5 + j * 25 / 6.) * k / 500);
        for (int k = 0; k < 60; k++) { cf q = cis(PI * k * k / 60); d->chirp[0][k] = q.re; d->chirp[1][k] = q.im; }
        for (int p = 0; p < 6; p++) {
            for (int r_ = 0; r_ < 4; r_++) for (int f = 0; f < F4; f++) d->t4[p][r_][f] = cis(-2 * PI * (r_ * FR + 2 * WHERE[(p + r_) % 6]) * (-12.5 + f * 25. / F4) / 1000);
            for (int r_ = 0; r_ < 8; r_++) for (int f = 0; f < F8; f++) d->t8[p][r_][f] = cis(-2 * PI * (r_ * FR + 2 * WHERE[(p + r_) % 6]) * (-12.5 + f * 25. / F8) / 1000);
        }
    }
    dvd_reset(d); return d;
}

/* ---- 1. the prefix ---- */

static void band(dvd *d, int b) {                        /* the next 20 ms of one band, to the running sums */
    const int L = B[b].L, S = B[b].S; cf *restrict z = d->z[b] - d->base, *restrict q = d->b[b] - d->base, *restrict c = d->c[b] - d->base; float *restrict c2 = d->c2[b] - d->base;
    const cf *h = d->h[b];
    for (int i = 0; i < HOP; i++) { const float *x = d->x + i; float re = 0, im = 0; for (int k = 0; k < TAPS; k++) { re += x[k] * h[k].re; im += x[k] * h[k].im; } z[d->n + i].re = re; z[d->n + i].im = im; }
    long long end = d->n + HOP, a = d->bn[b], e = end - S + 1;                       /* q[n] needs audio to n + S - 1 */
    if (e > a) {
        double re = 0, im = 0, p = 0; for (int k = 0; k < 32; k++) { cf u = z[a + k], v = z[a + k + L]; re += (double)u.re * v.re + (double)u.im * v.im; im += (double)u.im * v.re - (double)u.re * v.im; }
        for (int k = 0; k < S; k++) p += (double)z[a + k].re * z[a + k].re + (double)z[a + k].im * z[a + k].im;
        for (long long n = a; n < e; n++) {
            double g = p < S * 1e-9 ? 0 : 1 / p; q[n].re = (float)(re * g); q[n].im = (float)(im * g); if (n + 1 == e) break;      /* under -90 dB of full scale is silence */
            cf u = z[n], v = z[n + L]; re -= (double)u.re * v.re + (double)u.im * v.im; im -= (double)u.im * v.re - (double)u.re * v.im; u = z[n + 32]; v = z[n + 32 + L]; re += (double)u.re * v.re + (double)u.im * v.im; im += (double)u.im * v.re - (double)u.re * v.im;
            u = z[n]; v = z[n + S]; p += (double)v.re * v.re + (double)v.im * v.im - (double)u.re * u.re - (double)u.im * u.im;
        }
        d->bn[b] = e;
    }
    a = d->cn[b]; e = d->bn[b] - S + 1;                                              /* without its mean over a symbol: a steady tone goes away, only a rhythm stays */
    if (e > a) {
        double re = 0, im = 0; for (int k = 0; k < S; k++) { re += q[a + k].re; im += q[a + k].im; }
        for (long long n = a; n < e; n++) {
            if (q[n].re == 0 && q[n].im == 0) c[n].re = c[n].im = 0; else { c[n].re = q[n].re - (float)(re / S); c[n].im = q[n].im - (float)(im / S); }
            c2[n] = c[n].re * c[n].re + c[n].im * c[n].im; if (n + 1 < e) { re += (double)q[n + S].re - q[n].re; im += (double)q[n + S].im - q[n].im; }
        }
        d->cn[b] = e;
    }
    for (int w = 0; w < NWIN; w++) {                                                 /* the same place in K symbols, added up */
        int K = symbols(w, L, S); e = d->cn[b] - (long long)(K - 1) * S;
        for (long long n = d->sn[b][w]; n < e; n++) {
            float re = 0, im = 0, v = 0; int quiet = 0; for (int k = 0; k < K; k++) { cf u = c[n + k * S]; float p = c2[n + k * S]; re += u.re; im += u.im; v += p; quiet += p == 0; }
            int i = (int)(n & (RING - 1)); float a2 = re * re + im * im, r = v > K * 1e-6f && 10 * quiet <= 3 * K ? a2 / (K * v) : 0; d->sm[b][w][i].re = re; d->sm[b][w][i].im = im; d->sa[b][w][i] = a2; d->sr[b][w][i] = r;
        }
        if (e > d->sn[b][w]) d->sn[b][w] = e;
    }
}

typedef struct { double p, f, peak; long long at; } find;      /* score, tuning (modulo the carrier distance), how far it stands out, place of the first symbol */

static void best(const dvd *d, int b, int w, find *o) {
    const int L = B[b].L, S = B[b].S, K = symbols(w, L, S); long long end = d->n + HOP - (long long)(K - 1) * S - 2 * S; if (end < S) return;
    const float *r = d->sr[b][w]; long long at = end - S + 1; for (long long n = at; n <= end; n++) if (r[n & (RING - 1)] > r[at & (RING - 1)]) at = n;
    double q = r[at & (RING - 1)]; if (q > 1 - 1e-12) q = 1 - 1e-12;
    double p = -(K - 1) * log10(1 - q) - log10(S / 8.); if (p <= o->p) return;
    double rest = 0; long long from = at + 48 - S < 0 ? 0 : at + 48 - S; for (int k = 0; k < S - 95; k++) rest += d->sa[b][w][(from + k) & (RING - 1)];
    cf m = d->sm[b][w][at & (RING - 1)]; o->p = p; o->at = at; o->f = -atan2(m.im, m.re) * FS / 2 / PI / L; o->peak = d->sa[b][w][at & (RING - 1)] / (rest / (S - 95) + 1e-30);
}

/* ---- 2. the pilots ---- */

static void carriers(const cf *z, long long at, int S, int L, int K, double f0, const cf *dft, int nb, cf *Y) {      /* Y[symbol][carrier], with the tuning taken off */
    float tr[288], ti[288], wr[288], wi[288]; for (int i = 0; i < L; i++) { cf q = cis(-2 * PI * f0 * (i - 8) / FS); wr[i] = q.re; wi[i] = q.im; }
    for (int k = 0; k < K; k++) {
        const cf *x = z + at + k * S + 24; for (int i = 0; i < L; i++) { tr[i] = x[i].re * wr[i] - x[i].im * wi[i]; ti[i] = x[i].re * wi[i] + x[i].im * wr[i]; }
        for (int c = 0; c < nb; c++) { const cf *w = dft + c * L; float re = 0, im = 0; for (int i = 0; i < L; i++) { re += tr[i] * w[i].re - ti[i] * w[i].im; im += tr[i] * w[i].im + ti[i] * w[i].re; } Y[k * nb + c].re = re; Y[k * nb + c].im = im; }
    }
}

static int upward(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

static void pilots(dvd *d, int g, int w, const find *o, double other) {
    if (other > 2 * o->p) return;                        /* RADE V2 often sends the same symbol again and again, and that looks a little like all the others */
    const int L = G[g].L, S = G[g].S, K = symbols(w, L, S), nb = G[g].last - G[g].first; static const double e0 = 1e-18; cf Y[MAXK * 51]; double raw[51], u[51];
    carriers(d->z[WIDE] - d->base, o->at, S, L, K, o->f, d->dft[g], nb, Y);
    for (int c = 0; c < nb; c++) { double p = 0; for (int k = 0; k < K; k++) p += (double)Y[k * nb + c].re * Y[k * nb + c].re + (double)Y[k * nb + c].im * Y[k * nb + c].im; raw[c] = u[c] = p / K; }
    qsort(u, (size_t)nb, sizeof *u, upward); double med = nb & 1 ? u[nb / 2] : (u[nb / 2 - 1] + u[nb / 2]) / 2;
    for (int c = 0; c < nb; c++) { float s = (float)(1 / sqrt((raw[c] > med ? raw[c] : med) + e0 * L)); for (int k = 0; k < K; k++) { Y[k * nb + c].re *= s; Y[k * nb + c].im *= s; } }      /* a carrier in the band counts no more than any other */
    double V[4] = {0}, T[4] = {0}; int A[4] = {0}; double raws[DVD_MODES] = {0};
    for (int m = 0; m < 4; m++) if (M[m].g == g) {
        const int n = M[m].n, R = M[m].period, kinds = M[m].kinds; double top = -9, tune = 0; float X[6][MAXK][NSHIFT];
        for (int off = -G[g].off; off <= G[g].off; off++) {
            int c0 = M[m].bin + off - G[g].first;
            for (int k = 0; k < K; k++) {
                const cf *v = Y + k * nb + c0; float e = 1e-9f; for (int c = 0; c < n; c++) e += v[c].re * v[c].re + v[c].im * v[c].im;
                for (int q = 0; q < kinds; q++) for (int s = 0; s < NSHIFT; s++) {
                    const cf *t = d->tpl[m] + (q * NSHIFT + s) * n; float re = 0, im = 0;
                    if (kinds == 6) for (int i = 0; i < 3; i++) { int c = N2C[q][i]; re += v[c].re * t[c].re - v[c].im * t[c].im; im += v[c].re * t[c].im + v[c].im * t[c].re; }
                    else for (int c = 0; c < n; c++) { re += v[c].re * t[c].re - v[c].im * t[c].im; im += v[c].re * t[c].im + v[c].im * t[c].re; }
                    float r = (re * re + im * im) / ((kinds == 6 ? 3 : n) * e); X[q][k][s] = r;
                }
                for (int q = 0; q < kinds; q++) for (int s = 0; s < NSHIFT; s++) { float r = 1 - X[q][k][s]; X[q][k][s] = -(float)(n - 1) * flog(r > 1e-9f ? r : 1e-9f); }
            }
            for (int a = 0; a < R; a++) {                /* which symbol of the pattern comes first */
                float sum[NSHIFT] = {0}; int N = 0;
                for (int k = 0; k < K; k++) { int pos = (k + a) % R, q = kinds == 6 ? pos : pos == 0 ? 0 : kinds == 2 && pos == 5 ? 1 : -1; if (q < 0) continue; N++; for (int s = 0; s < NSHIFT; s++) sum[s] += X[q][k][s]; }
                if (!N) continue;
                double v = -1e9; for (int s = 0; s < NSHIFT; s++) if (sum[s] - d->prior[s] > v) v = sum[s] - d->prior[s];
                double t = tail(N, v), f = o->f + off * (double)FS / L; if (t > top || (t == top && f > tune)) { top = t; tune = f; A[m] = a; }
            }
        }
        double p = 0, p2 = 0, s = top - log10((2 * G[g].off + 1) * R * 8.); int c0 = M[m].bin - G[g].first + (int)lround((tune - o->f) * L / FS); for (int c = c0; c < c0 + n; c++) { p += raw[c]; p2 += raw[c] * raw[c]; }
        double even = p * p / n / (p2 + 1e-60), v = s > 3 ? both(o->p, s) : g == 1 && o->p > 2 * other && o->peak > 2 && even > .5 ? o->p : 0;      /* NORA V2 may do without its pilots if it is not RADE V2 */
        double least = M[m].mode == DVD_MONDRIAN ? .15 : .25; v = even < least ? 0 : v - (even < 1.4 * least ? 6 : 0) - (M[m].mode == DVD_RADE_V1 ? 4 : M[m].mode == DVD_MONDRIAN ? 3 : 0);                 /* a few strong tones and little else (FT8): ask for more. RADE V1's pilot is the one tones look like most, and Mondrian may be less even */
        if (M[m].mode == DVD_RADE_V1 && fabs(tune) > 110) v = 0;
        V[m] = v; T[m] = tune; raws[M[m].mode] = s;
    }
    for (int m = 0; m < 4; m++) if (M[m].g == g) {       /* Mondrian's pilot looks a little like NORA V1's */
        if (M[m].mode == DVD_NORA_V1 && raws[DVD_NORA_V1] < 2 * raws[DVD_MONDRIAN]) V[m] = 0;
        if (V[m] > d->P[M[m].mode]) { d->P[M[m].mode] = (float)V[m]; d->F[M[m].mode] = (float)T[m]; hit *h = &d->hits[M[m].mode]; h->at = o->at - A[m] * S; h->from = o->at; h->f = T[m]; h->score = (float)V[m]; h->fresh = 1; }
    }
}

/* The prefix gives RADE V2's tuning but for whole carriers (62.5 Hz), and a radio's filter or fading can bend the band enough to pick the wrong one.
   But neighbouring symbols are often nearly the same or opposite, and then their phase tells: one carrier wrong is a quarter turn. */
static float carrier(dvd *d, float t) {                /* lag[0]: the square of the phase, real part, so that same and opposite count alike; lag[1]: its size */
    if (d->fresh) {
        if (!d->count) d->first = d->f2;
        int c = (int)lround((d->f2 - d->first) / 62.5); double a = -4 * PI * d->f2 / 50, re = d->now[0] * d->now[0] - d->now[1] * d->now[1], im = 2 * d->now[0] * d->now[1];
        d->count++; d->lag[0] += (c & 1 ? -1 : 1) * (re * cos(a) - im * sin(a)); d->lag[1] += d->now[0] * d->now[0] + d->now[1] * d->now[1];
        for (int i = 0; i < 5; i++) { int j = c + i + 1; if (j >= 0 && j < 7) d->look2[j] += d->like[i]; }
    }
    if (!d->count) return t;
    int j = (int)lround((t - d->first) / 62.5) + 3; double n = 1 + d->count / 10., x = (j & 1 ? 1 : -1) * d->lag[0] / d->lag[1];      /* +1: this carrier or two further, -1: one off */
    if (x > -.5 || d->lag[1] / d->count * 1400 < 1 + 6 / sqrt(n)) return t;
    double up = j + 1 < 7 && j + 1 >= 0 ? d->look2[j + 1] / d->count : -1, down = j - 1 >= 0 && j - 1 < 7 ? d->look2[j - 1] / d->count : -1;
    return t + (up - fabs(t + 62.5) / 1000 > down - fabs(t - 62.5) / 1000 ? 62.5f : -62.5f);
}

static void rade2(dvd *d, int w, const find *o) {
    if (!(o->p > 4)) return;
    int K = symbols(w, 128, 160); cf Y[MAXK * 2 * 18]; double p[18] = {0}, top = -9; int m = 0;
    carriers(d->z[WIDE] - d->base, o->at, 160, 128, K, o->f, d->dftr[0], 18, Y); for (int k = 0; k < K; k++) for (int c = 0; c < 18; c++) p[c] += (double)Y[k * 18 + c].re * Y[k * 18 + c].re + (double)Y[k * 18 + c].im * Y[k * 18 + c].im;
    double mp = 0, mr = 0, pp = 0, rr = 0; for (int c = 0; c < 18; c++) mp += p[c] / 18; for (int c = 0; c < 14; c++) mr += R2[c] / 18; for (int c = 0; c < 18; c++) pp += (p[c] - mp) * (p[c] - mp);
    for (int i = 0; i < 5; i++) { double s = 0; rr = 0; for (int c = 0; c < 18; c++) { double r = (c >= i && c < i + 14 ? R2[c - i] : 0) - mr; s += (p[c] - mp) * r; rr += r * r; } s /= sqrt(pp * rr) + 1e-60; if (w == NWIN - 1) d->like[i] = s; if (s > top) { top = s; m = i; } }
    if (w == NWIN - 1) {
        double re = 0, im = 0, e = 0; for (int k = 0; k + 1 < K; k++) for (int c = 0; c < 18; c++) { cf x = Y[k * 18 + c], y = Y[(k + 1) * 18 + c]; re += (double)y.re * x.re + (double)y.im * x.im; im += (double)y.im * x.re - (double)y.re * x.im; e += (double)x.re * x.re + (double)x.im * x.im; }
        e += 1e-60; d->f2 = o->f; d->now[0] = re / e; d->now[1] = im / e; d->fresh = 1;
    }
    double a = 0, b = 0; for (int c = m; c < m + 14; c++) { a += p[c]; b += p[c] * p[c]; }
    a = a * a / 14 / (b + 1e-60);
    double v = o->p - (w ? 0 : 2);                       /* tones that happen to lie right do not stay so for long: the shortest look must say more */
    if (((a > .5 && o->peak > 2) || (a > .35 && o->p > 30)) && v > d->P[DVD_RADE_V2]) { d->P[DVD_RADE_V2] = (float)v; d->F[DVD_RADE_V2] = (float)(o->f + (m - 2) * 62.5); }
}

/* ---- 3. PACE ---- */

static void looks(dvd *d, long long k) {                 /* halfway: the known symbols of the frames before frame k */
    for (int t = 0; t < 2; t++) {
        const int g = t ? 8 : 4, nf = t ? F8 : F4; long long b = k - g; if (b < 0) continue;
        unsigned short *Q = t ? d->q8[b % T8] : d->q4[b % T4]; const float unit = 1.f / (g * g), w = -(4 * g - 1) * 128.f;
        for (int p = 0; p < 6; p++) {                    /* p: the pattern's place at frame 0 */
            int psi = (int)((b + p) % 6);
            for (int i = 0; i < FR; i++) for (int c = 0; c < NCH; c++) {
                float re[F8] = {0}, im[F8] = {0}; const cf *V = d->V[c] - d->pbase;
                for (int r = 0; r < g; r++) { cf v = V[FR * (b + r) + i + 2 * WHERE[(psi + r) % 6]]; const cf *restrict e = t ? d->t8[psi][r] : d->t4[psi][r]; for (int f = 0; f < nf; f++) { re[f] += v.re * e[f].re - v.im * e[f].im; im[f] += v.re * e[f].im + v.im * e[f].re; } }
                unsigned short *restrict o = Q + ((p * FR + i) * NCH + c) * nf; for (int f = 0; f < nf; f++) { float q = 1 - (re[f] * re[f] + im[f] * im[f]) * unit; o[f] = (unsigned short)(w * flog(q > 1e-5f ? q : 1e-5f) + .5f); }
            }
        }
    }
    d->look = 0;
    for (int l = 0; l < 7; l++) {
        const int g = LOOKS[l][0], m = LOOKS[l][1], nf = NCH * (g == 8 ? F8 : F4); if (k < g * m) continue;
        int top[FR] = {0}, where[FR] = {0}, pat[FR] = {0};
        for (int p = 0; p < 6; p++) for (int i = 0; i < FR; i++) {
            int sum[NCH * F8] = {0}, v = 0; for (int a = 1; a <= m; a++) { const unsigned short *q = (g == 8 ? d->q8[(k - g * a) % T8] : d->q4[(k - g * a) % T4]) + (p * FR + i) * nf; for (int f = 0; f < nf; f++) sum[f] += q[f]; }
            for (int f = 0; f < nf; f++) v = sum[f] > v ? sum[f] : v;
            if (v > top[i]) { top[i] = v; pat[i] = p; for (int f = 0; f < nf; f++) if (sum[f] == v) { where[i] = f; break; } }
        }
        int p = 0, next = 0; for (int i = 1; i < FR; i++) if (top[i] > top[p]) p = i;
        for (int i = 0; i < FR; i++) if (abs((i - p + 180) % FR - 60) > 6 && top[i] > next) next = top[i];
        float v = (float)((top[p] - next) / 128. / L10 - log10(7)); int n = nf / NCH; if (v > d->look) { d->look = v; d->lookf = (float)(-100 + 25 * (where[p] / n) - 12.5 + where[p] % n * 25. / n); hit *h = &d->hits[DVD_PACE]; h->at = p - (long long)pat[p] * FR; h->from = (k - g * m) * FR; h->f = d->lookf; h->score = v; h->fresh = 1; }
    }
}

static void pace(dvd *d) {
    const long long n0 = d->pn, n1 = n0 + HOP / 8; float s[HOP / 8] = {0}, sf[HOP / 8] = {0};
    for (int c = 0; c < NCH; c++) {
        cf *X = d->X[c] - d->pbase;
        for (int i = 0; i < HOP / 8; i++) { const float *x = d->px + 8 * i; const cf *h = d->ph[c]; float re = 0, im = 0; for (int k = 0; k < RT; k++) { re += x[k] * h[k].re; im += x[k] * h[k].im; } cf w = d->turn[(56 + c) * ((n0 + i) * 8 % 320) % 320]; X[n0 + i].re = re * w.re - im * w.im; X[n0 + i].im = re * w.im + im * w.re; }
    }
    for (int c = 0; c < NCH; c++) {
        const cf *X = d->X[c] - d->pbase;
        /* a start: a chirp, then the same one backwards, 60 symbols each, that ends here */
        const cf *C = d->X[4] - d->pbase; double loud = 0; for (long long j = n0 - 960 < 0 ? 0 : n0 - 960; j < n0; j++) loud += (double)C[j].re * C[j].re + (double)C[j].im * C[j].im;
        for (int i = 0; i < HOP / 8; i++) {
            long long n = n0 + i, a = n - 118; float xr[60], xi[60], e = 0; if (i) { if (n - 961 >= 0) loud -= (double)C[n - 961].re * C[n - 961].re + (double)C[n - 961].im * C[n - 961].im; loud += (double)C[n - 1].re * C[n - 1].re + (double)C[n - 1].im * C[n - 1].im; }
            for (int k = 0; k < 60; k++) { cf v = {0, 0}; if (a + 2 * k >= 0) v = X[a + 2 * k]; xr[k] = v.re; xi[k] = v.im; e += v.re * v.re + v.im * v.im; }
            float least = (float)(60 * (1e-3 * loud / 960 + 1e-14)); if (e < least) e = least;
            for (int j = 0; j < 6; j++) {
                const cf *t = d->up[j]; const float *co = d->chirp[0], *si = d->chirp[1]; float ar = 0, ai = 0, br = 0, bi = 0;      /* sums with the chirp's cosine and sine: both chirps from the same products */
                for (int k = 0; k < 60; k++) { float yr = xr[k] * t[k].re - xi[k] * t[k].im, yi = xr[k] * t[k].im + xi[k] * t[k].re; ar += yr * co[k]; ai += yi * co[k]; br += yr * si[k]; bi += yi * si[k]; }
                float q1 = ((ar - bi) * (ar - bi) + (ai + br) * (ai + br)) / (60 * e), q2 = ((ar + bi) * (ar + bi) + (ai - br) * (ai - br)) / (60 * e);      /* down first: times exp(+j..), then up: times exp(-j..) */
                q1 = -59 * flog(1 - q1 > 1e-6f ? 1 - q1 : 1e-6f); q2 = -59 * flog(1 - q2 > 1e-6f ? 1 - q2 : 1e-6f); float *old = d->old + (n % 120) * NCH * 6 + c * 6 + j, was = *old; *old = q1;
                float lo = was < q2 ? was : q2, v = was + q2; if (4 * lo > v && v > s[i]) { s[i] = v; sf[i] = (float)(-100 + 25 * c - 12.5 + j * 25 / 6.); }
            }
        }
        /* the known block of four at every place */
        cf *V = d->V[c] - d->pbase; float *E = d->E[c] - d->pbase; static const float kr[4] = {1, .70710678f, -1, .70710678f}, ki[4] = {0, -.70710678f, 0, -.70710678f};
        for (long long n = n0 - 6 < 0 ? 0 : n0 - 6; n < n1 - 6; n++) { float re = 0, im = 0, e = 0; for (int m = 0; m < 4; m++) { cf v = X[n + 2 * m]; re += v.re * kr[m] + v.im * ki[m]; im += v.im * kr[m] - v.re * ki[m]; e += v.re * v.re + v.im * v.im; } V[n].re = re; V[n].im = im; E[n] = e; }
    }
    long long a = n0 - 6 < 0 ? 0 : n0 - 6; const float *E4 = d->E[4] - d->pbase; double mean = 0; for (long long j = a - 960 < 0 ? 0 : a - 960; j < a; j++) mean += E4[j];
    for (long long n = a; n < n1 - 6; n++) { for (int c = 0; c < NCH; c++) { cf *v = d->V[c] - d->pbase + n; float e = d->E[c][n - d->pbase], l = (float)(.15 * mean / 960); if (e < l) e = l; e = 1 / sqrtf(4 * e + 1e-13f); v->re *= e; v->im *= e; } mean += E4[n]; if (n >= 960) mean -= E4[n - 960]; }
    d->pn = n1;
    long long t = d->hop + 1, k = (t * 20 - 46) / FR;    /* the audio now ends at t steps */
    if (t * 20 - 46 >= 0 && k > d->looked) { d->looked = k; looks(d, k); }
    int j = 0; for (int i = 1; i < HOP / 8; i++) if (s[i] > s[j]) j = i;
    double v = s[j] / L10 - log10(1 + s[j]) - 6; if (v < 0) v = 0;
    if (v > d->start || t - d->startt > 125) { d->start = (float)v; d->startf = sf[j]; d->startt = t; }      /* a start counts for 2.5 s */
    if (d->start > 4) { v = d->start; d->F[DVD_PACE] = d->startf; } else d->F[DVD_PACE] = sf[j];
    if (d->look > v) { v = d->look; d->F[DVD_PACE] = d->lookf; }
    d->P[DVD_PACE] = (float)v;
}

/* ---- 4. how fast the path fades: for a display only, no score or call depends on it ---- */

static double spread(cf (*h)[NTAP], const double *t, int n, int nt) {      /* Doppler spread, two sigma, Hz. 18 speeds and 6 noise levels: how likely is the path h, seen at the times t? Every delay has its own strength and noise. 0: unsure by more than a factor of two */
    enum { NV = 18, NZ = 6 }; static const double Z[NZ] = {.03, .1, .3, 1, 3, 10}; static double const lo = .05; const double oct = log2(80);
    double K[CALM][CALM], A[CALM][CALM], y[CALM][NTAP][2], lk[NZ][NTAP], like[NV], most = -1e300, all = 0, mean = 0, var = 0;
    for (int v = 0; v < NV; v++) {
        double s = lo * pow(2, oct * v / (NV - 1)); like[v] = 0;
        for (int i = 0; i < n; i++) for (int j = 0; j <= i; j++) { double x = PI / 2 * s * (t[i] - t[j]); K[i][j] = exp(-2 * x * x); }
        for (int z = 0; z < NZ; z++) {
            double det = 0, q[NTAP] = {0};
            for (int i = 0; i < n; i++) {                /* Cholesky, and the path through it */
                for (int j = 0; j < i; j++) { double a = K[i][j]; for (int k = 0; k < j; k++) a -= A[i][k] * A[j][k]; A[i][j] = a * A[j][j]; }
                double e = 1 + Z[z]; for (int k = 0; k < i; k++) e -= A[i][k] * A[i][k];
                A[i][i] = 1 / sqrt(e); det += log(e);
                for (int l = 0; l < nt; l++) { double a = h[i][l].re, b = h[i][l].im; for (int k = 0; k < i; k++) { a -= A[i][k] * y[k][l][0]; b -= A[i][k] * y[k][l][1]; } a *= A[i][i]; b *= A[i][i]; y[i][l][0] = a; y[i][l][1] = b; q[l] += a * a + b * b; }
            }
            for (int l = 0; l < nt; l++) lk[z][l] = -n * log(q[l] + 1e-60) - det;
        }
        for (int l = 0; l < nt; l++) { double b = -1e300, e = 0; for (int z = 0; z < NZ; z++) if (lk[z][l] > b) b = lk[z][l]; for (int z = 0; z < NZ; z++) e += exp(lk[z][l] - b); like[v] += (b + log(e)) / 2; }      /* half: neighbouring delays say partly the same */
        if (like[v] > most) most = like[v];
    }
    for (int v = 0; v < NV; v++) { double p = exp(like[v] - most), u = oct * v / (NV - 1); all += p; mean += p * u; var += p * u * u; }
    mean /= all; var = var / all - mean * mean; return var > 1 ? 0 : lo * pow(2, mean);
}

static void fade_off(dvd *d) { track *q = &d->tr; q->mode = DVD_NONE; q->n = q->sure = q->heard = q->away = q->quicks = 0; d->s.fade = d->s.fade_top = 0; }

static void turn_out(cf (*h)[NTAP], const double *t, int n, int nt, double f) { for (int i = 0; i < n; i++) { cf w = cis(-2 * PI * fmod(f * t[i], 1)); for (int l = 0; l < nt; l++) { cf v = h[i][l]; h[i][l].re = v.re * w.re - v.im * w.im; h[i][l].im = v.re * w.im + v.im * w.re; } } }

static void reading(dvd *d) {                            /* from the frames up to the last one surely heard */
    track *q = &d->tr; const int n = q->sure, pace = q->mode == DVD_PACE, nc = q->nc; int nt = pace ? 6 : q->mode == DVD_NORA_V2 ? 5 : 8; cf h[LONG][NTAP]; double t[LONG];
    if (n < QUICK) return;
    for (int i = 0; i < n; i++) t[i] = q->t[i] - q->t[0];
    if (pace) {                                          /* a tuning 8.33 Hz beside the truth looks nearly right; only the moving places of the known symbols tell */
        for (int i = 0; i < n; i++) memcpy(h[i], q->h[i], 6 * sizeof(cf));
        double top = -1, f = 0;
        for (int j = -24; j <= 24; j++) {
            double g = q->f + j * .5, sum = 0; for (int a = n % 8; a + 8 <= n; a += 8) { double re[6] = {0}, im[6] = {0}; for (int i = a; i < a + 8; i++) { cf w = cis(-2 * PI * fmod(g * t[i], 1)); for (int l = 0; l < 6; l++) { re[l] += h[i][l].re * w.re - h[i][l].im * w.im; im[l] += h[i][l].re * w.im + h[i][l].im * w.re; } } for (int l = 0; l < 6; l++) sum += re[l] * re[l] + im[l] * im[l]; }
            if (sum > top) { top = sum; f = g; }
        }
        turn_out(h, t, n, nt, f);
    } else {                                             /* the carriers turned into delays around the average one: gathers the signal, keeps noise out */
        double re = 0, im = 0, gap = 0; int i0 = n > CALM ? n - CALM : 0;
        for (int c = 0; c + 1 < nc; c++) gap += (q->hz[c + 1] - q->hz[c]) / (nc - 1);
        for (int i = i0; i < n; i++) for (int c = 0; c + 1 < nc; c++) { cf a = q->h[i][c], b = q->h[i][c + 1]; re += (double)b.re * a.re + (double)b.im * a.im; im += (double)b.im * a.re - (double)b.re * a.im; }
        double mid = -atan2(im, re) / 2 / PI / gap;
        for (int l = 0; l < nt; l++) {
            cf w[MAXC]; double at = mid + (nt == 5 ? (l - 2) * 1.4e-3 : (l - 3) * .7e-3); for (int c = 0; c < nc; c++) w[c] = cis(2 * PI * fmod(q->hz[c] * at, 1));
            for (int i = 0; i < n; i++) { float a = 0, b = 0; for (int c = 0; c < nc; c++) { cf v = q->h[i][c]; a += v.re * w[c].re - v.im * w[c].im; b += v.re * w[c].im + v.im * w[c].re; } h[i][l].re = a; h[i][l].im = b; }
        }
    }
    for (int r = 0; r < 3; r++) {                        /* what is left of the tuning: the average turn over all frames kept, 15 s; from 4 s alone it would hide slow fading */
        double re = 0, im = 0; for (int i = 0; i + 1 < n; i++) for (int l = 0; l < nt; l++) { cf a = h[i][l], b = h[i + 1][l]; re += (double)b.re * a.re + (double)b.im * a.im; im += (double)b.im * a.re - (double)b.re * a.im; }
        turn_out(h, t, n, nt, atan2(im, re) / 2 / PI / .12);
    }
    int m = n < CALM ? n : CALM; d->s.fade = (float)spread(h + n - m, t + n - m, m, nt);
    if (q->quicks == NQ) memmove(q->quick, q->quick + 1, (NQ - 1) * sizeof(float)), q->quicks--;
    q->quick[q->quicks++] = m > QUICK ? (float)spread(h + n - QUICK, t + n - QUICK, QUICK, nt) : d->s.fade;
    d->s.fade_top = d->s.fade; for (int i = 0; i < q->quicks; i++) if (q->quick[i] > d->s.fade_top) d->s.fade_top = q->quick[i];
}

static float together(const track *q, double f) {        /* PACE has only four known symbols in a frame: take the last four frames in step */
    float top = 0; for (int j = -3; j <= 3; j++) for (int l = 0; l < 6; l++) {
        float a = 0, b = 0, e = 1e-20f; for (int i = q->n - 4; i < q->n; i++) { cf v = q->h[i][l], w = cis(-2 * PI * fmod((f + j) * q->t[i], 1)); a += v.re * w.re - v.im * w.im; b += v.re * w.im + v.im * w.re; e += q->h[i][6 + l].re; }
        float r = 1 - (a * a + b * b) / (16 * e); r = -15 * flog(r > 1e-4f ? r : 1e-4f); if (r > top) top = r;
    }
    return top;
}

static void frame(dvd *d, double t, float clear) {       /* one frame more; its path is in h[n]. clear: how unlikely the known symbols are in noise */
    track *q = &d->tr; const int pace = q->mode == DVD_PACE; q->t[q->n++] = t; if (pace) clear = q->n < 4 ? 0 : together(q, q->f); q->clear[q->n - 1] = clear;
    float sum = 0; for (int i = q->n > 4 ? q->n - 4 : 0; i < q->n; i++) sum += q->clear[i];
    int first = 0, heard = pace ? clear > 8 : q->mode == DVD_NORA_V2 ? clear > 5 && sum > 15 : clear > 6 && sum > 15, end = pace ? q->n - 2 : q->heard; q->away++;      /* PACE: two of the four frames are enough to be heard, so the last two are not certain */
    if (heard) {                                         /* twice within four frames, or it may be noise after the over */
        if (q->heard && q->n - q->heard < 4) { if (!q->sure) { while (!pace && first + 1 < end && q->clear[first] <= 5) first++; } q->sure = end - first; q->away = q->n - end; }
        q->heard = q->n;
    } else if (!q->sure && q->n == 8) first = 1;         /* frames between two that are heard belong to the fading; those before the first and after the last may be noise */
    if (first) { q->n -= first; q->heard = q->heard > first ? q->heard - first : 0; memmove(q->h[0], q->h[first], (size_t)q->n * sizeof q->h[0]); memmove(q->t, q->t + first, (size_t)q->n * sizeof(double)); memmove(q->clear, q->clear + first, (size_t)q->n * sizeof(float)); }
    if (q->away > QUICK) { fade_off(d); return; }
    if (q->n == LONG) { memmove(q->h[0], q->h[1], (LONG - 1) * sizeof q->h[0]); memmove(q->t, q->t + 1, (LONG - 1) * sizeof(double)); memmove(q->clear, q->clear + 1, (LONG - 1) * sizeof(float)); q->n--; if (q->sure) q->sure--; if (q->heard) q->heard--; }
    if (++q->count >= 4 && q->away < 4) { q->count = 0; reading(d); }
}

static void fading(dvd *d, int look) {                   /* every step, after the call is made */
    track *q = &d->tr; const int mode = d->s.mode; if (q->mode != DVD_NONE && q->mode != mode) fade_off(d);
    if (mode == DVD_NONE || mode == DVD_RADE_V2) return; /* RADE V2 sends nothing that is known */
    const int pace = mode == DVD_PACE; const hit *o = &d->hits[mode]; const long long round = pace ? 720 : mode == DVD_RADE_V1 ? 960 : 1920;
    if (o->fresh && o->score > (pace ? 3 : CALL / 2) && (pace || look)) {      /* one grid of frames from the first look on: a jump in timing would look like fading */
        int same = 0; if (q->mode == mode) { long long u = ((o->at - q->at) % round + round + round / 2) % round - round / 2; same = llabs(u) <= (pace ? 4 : 40) && (pace || fabs(o->f - q->f) < 15); if (same && !pace) { q->slide += .1 * ((double)u - q->slide); } }
        if (same) q->other = 0;
        else if (q->mode != mode ? pace || fabsf((float)o->f - d->s.tune) < 15 : ++q->other >= (q->sure ? 6 : 2)) {
            fade_off(d); q->mode = mode; q->at = o->at; q->other = 0; q->count = 0; q->slide = 0; q->f = o->f;
            if (pace) { q->c = (int)lround((o->f + 100) / 25); if (q->c < 0) q->c = 0; if (q->c > NCH - 1) q->c = NCH - 1; q->f = o->f - (-100 + 25 * q->c); q->k = (o->from - q->at) / FR; }
            else { q->k = (o->from - q->at + 959) / 960; while (q->at + q->k * 960 < d->base) q->k++; }
        }
    }
    d->hits[mode].fresh = 0;
    if (pace) while (q->mode == mode) {
        long long at = q->at + q->k * FR + 2 * WHERE[((q->k % 6) + 6) % 6]; if (at + 6 + 6 >= d->pn) break;
        if (at - 4 < d->pbase) { q->k++; continue; }
        static const float kr[4] = {1, .70710678f, -1, .70710678f}, ki[4] = {0, -.70710678f, 0, -.70710678f}; const cf *X = d->X[q->c] - d->pbase;
        for (int l = 0; l < 6; l++) {
            float re = 0, im = 0, e = 0; for (int m = 0; m < 4; m++) { cf v = X[at + 2 * (l - 2) + 2 * m]; re += v.re * kr[m] + v.im * ki[m]; im += v.im * kr[m] - v.re * ki[m]; e += v.re * v.re + v.im * v.im; }
            q->h[q->n][l].re = re; q->h[q->n][l].im = im; q->h[q->n][6 + l].re = e;      /* the path, and the energy it came from */
        }
        q->k++; frame(d, (double)at / 1000, 0);
    } else {
        int m = 0; while (M[m].mode != mode) m++;
        const int g = M[m].g, L = G[g].L, S = G[g].S, n = M[m].n, ns = g ? 3 : 1; const cf *z = d->z[WIDE] - d->base;
        while (q->mode == mode) {
            const long long at = q->at + q->k * 960; const int w = (int)lround(q->slide); if (at + (ns - 1) * S + 24 + w + L > d->n) break;
            if (at + 24 + w < d->base) { q->k++; continue; }
            cf *H = q->h[q->n]; int nc = 0; double e = 1e-30;
            for (int j = 0; j < ns; j++) {
                const int kind = g ? (int)(q->k & 1) * 3 + j : M[m].kinds == 2 ? (int)(q->k & 1) : 0; float xr[288], xi[288]; const long long a = at + j * S + 24 + w;
                for (int i = 0; i < L; i++) { cf v = z[a + i], u = cis(-2 * PI * fmod(q->f / FS * (double)(a + i), 1)); int p = ((i + w) % L + L) % L; xr[p] = v.re * u.re - v.im * u.im; xi[p] = v.re * u.im + v.im * u.re; }      /* the window follows the signal, the phase stays with the grid */
                for (int c = 0; c < n; c++) {
                    if (g && c != N2C[kind][0] && c != N2C[kind][1] && c != N2C[kind][2]) continue;
                    const cf *t = d->dft[g] + (M[m].bin + c - G[g].first) * L; cf p = d->tpl[m][(kind * NSHIFT + NSHIFT / 2) * n + c]; float re = 0, im = 0; for (int i = 0; i < L; i++) { re += xr[i] * t[i].re - xi[i] * t[i].im; im += xr[i] * t[i].im + xi[i] * t[i].re; }
                    int i = nc++; double hz = (double)c * FS / L; while (i > 0 && q->hz[i - 1] > hz && j) { q->hz[i] = q->hz[i - 1]; H[i] = H[i - 1]; i--; }
                    q->hz[i] = hz; H[i].re = re * p.re - im * p.im; H[i].im = re * p.im + im * p.re; e += (double)re * re + (double)im * im;
                }
            }
            q->nc = nc; double top = 0; for (int s = -32; s <= 32; s += 4) { double re = 0, im = 0; for (int c = 0; c < nc; c++) { cf u = cis(2 * PI * q->hz[c] * (s + w) / FS); re += H[c].re * u.re - H[c].im * u.im; im += H[c].re * u.im + H[c].im * u.re; } double r = (re * re + im * im) / (nc * e); if (r > top) top = r; }
            q->k++; frame(d, (double)(at + ns * S / 2) / FS, (float)(-(nc - 1) * log(top < 1 - 1e-9 ? 1 - top : 1e-9)));
        }
    }
}

/* ---- all together, every 20 ms ---- */

static int step(dvd *d) {
    if (d->n + HOP - d->base > CAP) {
        long long to = d->n - KEEP; size_t k = (size_t)(to - d->base), m = (size_t)(d->n - to);
        for (int b = 0; b < NBAND; b++) { memmove(d->z[b], d->z[b] + k, m * sizeof(cf)); memmove(d->b[b], d->b[b] + k, m * sizeof(cf)); memmove(d->c[b], d->c[b] + k, m * sizeof(cf)); memmove(d->c2[b], d->c2[b] + k, m * sizeof(float)); } d->base = to;
    }
    if (d->pn + HOP / 8 - d->pbase > PCAP) {
        long long to = d->pn - PKEEP; size_t k = (size_t)(to - d->pbase), m = PKEEP; for (int c = 0; c < NCH; c++) { memmove(d->X[c], d->X[c] + k, m * sizeof(cf)); memmove(d->V[c], d->V[c] + k, m * sizeof(cf)); memmove(d->E[c], d->E[c] + k, m * sizeof(float)); } d->pbase = to;
    }
    memmove(d->x, d->x + HOP, (TAPS - 1) * sizeof(float)); memcpy(d->x + TAPS - 1, d->in, sizeof d->in); memmove(d->px, d->px + HOP, (RT - 1) * sizeof(float)); memcpy(d->px + RT - 1, d->in, sizeof d->in);
    for (int b = 0; b < NBAND; b++) band(d, b);
    const int look = d->every || d->s.mode == DVD_NONE || d->hop % 10 == 0;
    d->fresh = 0;
    if (look) {                                          /* once there is a call, the pilots are looked at five times a second */
        for (int m = 0; m < DVD_PACE; m++) d->P[m] = d->F[m] = 0;
        double other = 0; for (int w = 0; w < NWIN; w++) { find o = {0, 0, 0, 0}; best(d, BANDR, w, &o); if (o.p > other) other = o.p; rade2(d, w, &o); }
        for (int g = 0; g < 2; g++) for (int w = 0; w < NWIN; w++) { find o = {0, 0, 0, 0}; if (g) best(d, BAND2, w, &o); else { best(d, WIDE, w, &o); best(d, NARROW, w, &o); } if (o.p > 2) pilots(d, g, w, &o, other); }
    }
    pace(d);
    d->n += HOP; d->hop++; int top = 0, was = d->s.mode; float second = 0; for (int m = 1; m < DVD_MODES; m++) if (d->P[m] > d->P[top]) top = m;
    for (int m = 0; m < DVD_MODES; m++) if (m != top && d->P[m] > second) second = d->P[m];
    if (look) {                                          /* a call must be clearly ahead of all others; and to take over from a mode that is on, be so three looks (.6 s) long */
        if (d->P[top] > CALL && d->P[top] > 1.5f * second) { if (top == d->next) d->times++; else { d->next = top; d->times = 1; } } else d->times = 0;
        if (d->times && (was < 0 || d->times >= 3)) d->s.mode = top;
    }
    if (d->s.mode != was) { memset(d->votes, 0, sizeof d->votes); memset(d->lag, 0, sizeof d->lag); memset(d->look2, 0, sizeof d->look2); d->count = 0; }
    if (d->s.mode >= 0) {
        float p = d->P[d->s.mode], f = d->F[d->s.mode]; if (p > CALL / 2) d->seen = d->hop;
        if (look && p > CALL / 2) {                      /* the tuning: what most looks say, since one alone can be a carrier wrong */
            int i = 0, least = 0; for (; i < 8; i++) { if (d->votes[i][1] > 0 && fabsf(d->votes[i][0] - f) < 15) break; if (d->votes[i][1] < d->votes[least][1]) least = i; }
            for (int j = 0; j < 8; j++) d->votes[j][1] *= .98f;
            if (i == 8) { i = least; d->votes[i][0] = f; d->votes[i][1] = p; } else { d->votes[i][1] += p; d->votes[i][0] += (f - d->votes[i][0]) * (p / d->votes[i][1] > .1f ? p / d->votes[i][1] : .1f); }
            for (int j = 0; j < 8; j++) if (d->votes[j][1] > d->votes[i][1]) i = j;
            d->s.tune = d->votes[i][0]; if (d->s.mode == DVD_RADE_V2) d->s.tune = carrier(d, d->s.tune);
        }
        if (d->hop - d->seen > END) d->s.mode = DVD_NONE;
    }
    d->s.score = d->s.mode < 0 ? 0 : d->P[d->s.mode]; if (d->s.mode < 0) d->s.tune = 0;
    if (d->s.mode != was) d->s.time = (double)d->n / FS;
    fading(d, look);
    return d->s.mode != was;
}

int dvd_push(dvd *d, const float *x, int n) { int new = 0; for (int i = 0; i < n; i++) { d->in[d->fill++] = x[i]; if (d->fill == HOP) { d->fill = 0; new |= step(d); } } return new; }
dvd_state dvd_get(const dvd *d) { return d->s; }
const char *dvd_name(int m) { static const char *n[] = {"none", "RADE V1", "RADE V2", "NORA V1", "NORA V2", "Mondrian", "PACE"}; return m >= DVD_NONE && m < DVD_MODES ? n[m + 1] : "?"; }
void dvd_scores(const dvd *d, float s[DVD_MODES], float t[DVD_MODES]) { memcpy(s, d->P, sizeof d->P); memcpy(t, d->F, sizeof d->F); }
void dvd_every_step(dvd *d, int on) { d->every = on; }
