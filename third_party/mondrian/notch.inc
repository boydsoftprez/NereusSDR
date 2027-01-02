/* Automatic notch in front of the receiver: a steady carrier on top of the signal is found and subtracted.
 * The rest of the receiver takes the noise to be alike on all carriers, and one strong line upsets that.
 * Without such a line the audio passes through unchanged, and there is never any delay. */

#define NT_LOG 12
#define NT_N (1 << NT_LOG)        /* spectrum over 0.5 s, bins of 2 Hz */
#define NT_HOP (NT_N / 2)
#define NT_MAX 4                  /* lines at a time */
#define NT_SIDE 50                /* bins either side that a line is compared with */
#define NT_ON 150.0f              /* power over theirs: seen twice running. Mondrian's own pilots and pauses reach 120 */
#define NT_SURE 300.0f            /* or once */
#define NT_OFF 16.0f
#define NT_MU 8e-4f               /* 1 Hz to either side */

typedef struct { int on; double f, rate; cpx a, w, d; } line_t;
typedef struct { float x[NT_N]; int fill; double seen[NT_MAX]; line_t l[NT_MAX]; } notch_t;

static int nt_cmp(const void *a, const void *b) { float d = *(const float *)a - *(const float *)b; return (d > 0) - (d < 0); }

static void nt_fft(cpx *v) {
    for (int i = 1, j = 0; i < NT_N; i++) {
        int b = NT_N >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) { cpx t = v[i]; v[i] = v[j]; v[j] = t; }
    }
    for (int n = 2; n <= NT_N; n <<= 1) {
        double p = -2 * M_PI / n;
        for (int k = 0; k < n / 2; k++) {
            float c = (float)cos(p * k), s = (float)sin(p * k);
            for (int i = k; i < NT_N; i += n) {
                cpx *a = v + i, *b = a + n / 2, t = {b->re * c - b->im * s, b->re * s + b->im * c};
                b->re = a->re - t.re; b->im = a->im - t.im; a->re += t.re; a->im += t.im;
            }
        }
    }
}

/* Median power of NT_SIDE bins from `from` on. */
static float nt_median(const float *p, int from) {
    float s[NT_SIDE];
    memcpy(s, p + from, sizeof s); qsort(s, NT_SIDE, sizeof *s, nt_cmp);
    return s[NT_SIDE / 2];
}

static void nt_look(notch_t *q) {
    static const int lo = 300 * NT_N / FS, hi = 2700 * NT_N / FS;
    cpx v[NT_N]; float p[NT_N / 2]; double seen[NT_MAX]; int ns = 0, keep[NT_MAX] = {0};
    for (int i = 0; i < NT_N; i++) { v[i].re = q->x[i] * (float)(0.5 - 0.5 * cos(2 * M_PI * i / NT_N)); v[i].im = 0; }
    nt_fft(v);
    for (int i = 0; i < NT_N / 2; i++) p[i] = v[i].re * v[i].re + v[i].im * v[i].im;
    for (int i = lo; i < hi; i++) {
        if (p[i] <= p[i - 1] || p[i] < p[i + 1]) continue;
        float top = 0;                                   /* most peaks are far too low: no need to sort for them */
        for (int k = 4; k < 12; k++) top += p[i - k] + p[i + k];
        if (p[i] < top / 16 * 4) continue;
        float a = nt_median(p, i - 3 - NT_SIDE), b = nt_median(p, i + 4), r = p[i] / ((a > b ? a : b) + 1e-20f);   /* at the edge of the signal only one side counts */
        if (r < NT_OFF) continue;
        int up = p[i + 1] > p[i - 1]; double m = sqrt((up ? p[i + 1] : p[i - 1]) / p[i]), f = (i + (up ? 1 : -1) * (2 * m - 1) / (m + 1)) * FS / NT_N;
        int k = 0, was = 0;
        while (k < NT_MAX && !(q->l[k].on && fabs(q->l[k].f - f) < 5)) k++;
        if (k < NT_MAX) {                                /* one we have: follow it */
            line_t *l = q->l + k;
            if (!keep[k]) { keep[k] = 1; l->rate += 0.4 * (f - l->f - l->rate); l->f = f; f += 1.5 * l->rate; l->d.re = (float)cos(2 * M_PI * f / FS); l->d.im = (float)sin(2 * M_PI * f / FS); }   /* measured half a window ago, used for the next */
            continue;
        }
        if (r < NT_ON) continue;
        for (int j = 0; j < NT_MAX; j++) if (fabs(q->seen[j] - f) < 2) was = 1;
        if (ns < NT_MAX) seen[ns++] = f;
        if (!was && r < NT_SURE) continue;
        for (k = 0; k < NT_MAX && (q->l[k].on || keep[k]); k++) {}
        if (k == NT_MAX) continue;
        line_t *l = q->l + k; double sr = 0, si = 0, sw = 0; const int n = NT_N / 4;    /* strength and phase now, from the last 0.13 s */
        for (int j = 0; j < n; j++) { double w = 0.5 - 0.5 * cos(2 * M_PI * (j + .5) / n), t = 2 * M_PI * f * (j - n) / FS; sr += w * q->x[NT_N - n + j] * cos(t); si -= w * q->x[NT_N - n + j] * sin(t); sw += w; }
        keep[k] = l->on = 1; l->f = f; l->rate = 0; l->a.re = (float)(sr / sw); l->a.im = (float)(si / sw); l->w.re = 1; l->w.im = 0;
        l->d.re = (float)cos(2 * M_PI * f / FS); l->d.im = (float)sin(2 * M_PI * f / FS);
    }
    for (int k = 0; k < NT_MAX; k++) { if (!keep[k]) q->l[k].on = 0; q->seen[k] = k < ns ? seen[k] : -99; }
}

static float notch(notch_t *q, float x) {
    q->x[NT_HOP + q->fill++] = x;
    float e = x;
    for (int k = 0; k < NT_MAX; k++) if (q->l[k].on) e -= 2 * (q->l[k].a.re * q->l[k].w.re - q->l[k].a.im * q->l[k].w.im);
    for (int k = 0; k < NT_MAX; k++) if (q->l[k].on) {
        line_t *l = q->l + k; float c = l->w.re, s = l->w.im;
        l->a.re += NT_MU * e * c; l->a.im -= NT_MU * e * s;
        l->w.re = c * l->d.re - s * l->d.im; l->w.im = c * l->d.im + s * l->d.re;
        float g = 1.5f - 0.5f * (l->w.re * l->w.re + l->w.im * l->w.im); l->w.re *= g; l->w.im *= g;
    }
    if (q->fill == NT_HOP) { nt_look(q); memcpy(q->x, q->x + NT_HOP, sizeof(float) * NT_HOP); q->fill = 0; }
    return e;
}
