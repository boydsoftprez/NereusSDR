/* From the radio's audio to 2000 complex samples a second: filter, carriers out, crashes down. Part of pace.c. */
#define CAP 40960                   /* samples kept in a row, and how many stay when it is full: 10 s */
#define KEEP 20480
#define MAXLINE 4
typedef struct { double g; cd m; } line;
typedef struct {
    float ar[512 + PACE_AIR], ai[512 + PACE_AIR]; int i16;
    long base, r, n, pn, nmid;      /* number of the first sample kept; how far each stage is */
    double mid; int lines;
    line on[MAXLINE]; double old[MAXLINE], hist[12][MAXLINE]; int nold, nhist[12], hists;
    float rr[CAP], ri[CAP], zr[CAP], zi[CAP], yr[CAP], yi[CAP], p[CAP];      /* filtered; without carriers; the end product; strength over 9 samples */
    double hann[2000], hsum; fft f; cd in[8192], out[8192]; double S[8192], P[8192], P0[8192], pick[4096];
} front;

static int front_open(front *f) {
    f->hsum = 0; for (int i = 0; i < 2000; i++) f->hsum += f->hann[i] = .5 - .5 * cos(2 * M_PI * (i + 1) / 2001);
    return fft_open(&f->f, 8192);
}
static void front_reset(front *f) {
    memset(f->ar, 0, sizeof f->ar); memset(f->ai, 0, sizeof f->ai); f->i16 = 0; f->base = f->r = f->n = f->pn = 0; f->nmid = 1; f->mid = 0; f->lines = f->nold = f->hists = 0;
    memset(f->rr, 0, sizeof f->rr); memset(f->ri, 0, sizeof f->ri); memset(f->zr, 0, sizeof f->zr); memset(f->zi, 0, sizeof f->zi);
    memset(f->yr, 0, sizeof f->yr); memset(f->yi, 0, sizeof f->yi); memset(f->p, 0, sizeof f->p);
}
static void front_room(front *f, int k) {
    if (f->r + k + 8 <= f->base + CAP) return;
    long d = f->r - KEEP - f->base; float *a[7] = {f->rr, f->ri, f->zr, f->zi, f->yr, f->yi, f->p};
    for (int i = 0; i < 7; i++) { memmove(a[i], a[i] + d, sizeof(float) * (size_t)(CAP - d)); memset(a[i] + CAP - d, 0, sizeof(float) * (size_t)d); }
    f->base += d;
}

/* a new look for steady carriers every 500 samples, at the last second */
static void front_look(front *f, long a) {
    const int N = 8192; const double df = 2000. / N; long o = a - 2000 - f->base; double *S = f->S, *P = f->P, *P0 = f->P0, left = 0;
    for (int i = 0; i < N; i++) f->in[i] = i < 2000 ? c_(f->rr[o + i] * f->hann[i], f->ri[o + i] * f->hann[i]) : c_(0, 0);
    fft_go(&f->f, f->in, f->out); int nb = 0;
    for (int i = 0; i < N; i++) { S[i] = pw(f->out[i]); if (fabs((i < N / 2 ? i : i - N) * df) < 400) f->pick[nb++] = S[i]; }
    double mid = median(f->pick, nb) + 1e-20;
    for (int i = 0; i < N; i++) { P[i] = P0[i] = fabs((i < N / 2 ? i : i - N) * df) < 400 ? S[i] / mid : 0; left += P0[i]; }
    double seen[MAXLINE], g_[MAXLINE], was_[MAXLINE]; cd wasm[MAXLINE]; int had[MAXLINE], nseen = 0, nn = 0;
    for (int t = 0; t < MAXLINE; t++) {
        int i = 0; for (int q = 1; q < N; q++) if (P[q] > P[i]) i = q;
        double d = 10 * log10(P[i] + 1e-9); if (d < 12) break;
        double l = log(S[(i + N - 1) % N] + 1e-20), c = log(S[i] + 1e-20), r = log(S[(i + 1) % N] + 1e-20), g = (i < N / 2 ? i : i - N) * df + (l - r) / (2 * (l - 2 * c + r) - 1e-12) * df, near = 0;
        for (int q = 0; q < N; q++) { double x = fabs((q < N / 2 ? q : q - N) * df - g); if (x < 4) P[q] = 0; if (x < 2) near += P0[q]; }
        int was = -1; for (int q = 0; q < f->lines && was < 0; q++) if (fabs(f->on[q].g - g) < 2) was = q;
        double part = near / left; int times_ = 0, again = 0; if (d > 18) seen[nseen++] = g;
        for (int h = 0; h < f->hists; h++) for (int q = 0; q < f->nhist[h]; q++) if (fabs(f->hist[h][q] - g) < 1.5) { times_++; break; }
        if (part < .18 / (was >= 0 ? 2 : 1) && times_ < 10) continue;
        left -= near; for (int q = 0; q < f->nold; q++) again |= fabs(f->old[q] - g) < 2;
        if (was >= 0 || d > 23 || (d > 18 && again)) { g_[nn] = g; had[nn] = was >= 0; if (was >= 0) { was_[nn] = f->on[was].g; wasm[nn] = f->on[was].m; } nn++; }
    }
    if (f->hists == 12) { memmove(f->hist[0], f->hist[1], sizeof f->hist[0] * 11); memmove(f->nhist, f->nhist + 1, sizeof(int) * 11); f->hists = 11; }
    memcpy(f->hist[f->hists], seen, sizeof(double) * (size_t)nseen); f->nhist[f->hists++] = nseen; memcpy(f->old, seen, sizeof(double) * (size_t)nseen); f->nold = nseen;
    for (int q = 0; q < nn; q++) {
        cd m = c_(0, 0); double g = g_[q];
        if (had[q]) m = mul(wasm[q], cis(2 * M_PI * (was_[q] - g) * (a / 2000.)));
        else { for (int i = 0; i < 2000; i++) m = add(m, mul(f->in[i], cis(-2 * M_PI * g * ((a - 2000 + i) / 2000.)))); m = times(m, 1 / f->hsum); }
        f->on[q].g = g; f->on[q].m = m;
    }
    f->lines = nn;
}

static void front_put(front *f, const float *re, const float *im, int k) {
    front_room(f, k); memcpy(f->rr + (f->r - f->base), re, sizeof(float) * (size_t)k); memcpy(f->ri + (f->r - f->base), im, sizeof(float) * (size_t)k); long i = f->r; f->r += k;
    while (i < f->r) {
        long e = (i / 500 + 1) * 500; if (e > f->r) e = f->r;
        if (i % 500 == 0 && i >= 2000) front_look(f, i);
        size_t o = (size_t)(i - f->base), n = (size_t)(e - i); memcpy(f->zr + o, f->rr + o, sizeof(float) * n); memcpy(f->zi + o, f->ri + o, sizeof(float) * n);
        for (int q = 0; q < f->lines; q++) {
            double al = 1 - exp(-1. / 500); cd c = cis(2 * M_PI * f->on[q].g * (i / 2000.)), s = cis(2 * M_PI * f->on[q].g / 2000), m = f->on[q].m;
            for (size_t j = o; j < o + n; j++) { cd x = cmul(c, c_(f->zr[j], f->zi[j])); m = c_(al * x.re + (1 - al) * m.re, al * x.im + (1 - al) * m.im); x = mul(m, c); f->zr[j] -= (float)x.re; f->zi[j] -= (float)x.im; c = mul(c, s); }
            f->on[q].m = m;
        }
        i = e;
    }
    for (; f->pn < f->r - 4; f->pn++) { double s = 0; for (long j = f->pn - 4; j <= f->pn + 4; j++) if (j >= 0) { double a = f->zr[j - f->base], b = f->zi[j - f->base]; s += a * a + b * b; } f->p[f->pn - f->base] = (float)sqrt(s / 9); }
    long nq = f->pn > 0 ? (f->pn + 19) / 20 : 0;
    while (f->nmid + 12 < nq) {      /* crashes: nothing may stand far over the middle strength of the last .6 s, or of the .12 s to come */
        double b[61]; long k0 = f->nmid; int n = 0; for (long q = k0 < 60 ? 0 : k0 - 60; q <= k0; q++) b[n++] = f->p[q * 20 - f->base];
        double m = median(b, n), last = f->mid; for (n = 0; n < 13; n++) b[n] = f->p[(k0 + n) * 20 - f->base];
        m = dmax(m, median(b, 13)); f->mid = m; f->nmid++; if (k0 == 1) last = m;
        for (int j = 0; j < 20; j++) { long o = (k0 - 1) * 20 + j - f->base; double t = dmin(1, 1.8 * (last + (m - last) * j / 20) / (f->p[o] + 1e-20)); t = t * t * t; f->yr[o] = (float)(f->zr[o] * t); f->yi[o] = (float)(f->zi[o] * t); }
        f->n = k0 * 20;
    }
}

static void front_feed(front *f, const float *x) {      /* 960 samples at 8 kHz */
    static const double PH = 2 * M_PI * 1500 / 8000; float c[16], s[16], re[PACE_AIR / 4], im[PACE_AIR / 4]; for (int i = 0; i < 16; i++) { c[i] = (float)cos(PH * i); s[i] = (float)-sin(PH * i); }
    for (int i = 0; i < PACE_AIR; i++) { int j = (f->i16 + i) & 15; f->ar[512 + i] = x[i] * c[j]; f->ai[512 + i] = x[i] * s[j]; }
    f->i16 = (f->i16 + PACE_AIR) & 15;
    for (int i = 0; i < PACE_AIR / 4; i++) fir(f->ar + 4 * i, f->ai + 4 * i, FRONT_H, 513, re + i, im + i);
    memmove(f->ar, f->ar + PACE_AIR, sizeof(float) * 512); memmove(f->ai, f->ai + PACE_AIR, sizeof(float) * 512); front_put(f, re, im, PACE_AIR / 4);
}
