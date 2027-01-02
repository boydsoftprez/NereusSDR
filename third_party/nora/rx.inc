/* NORA V2 receiver: finds the signal, follows it, equalizes, tells voice from callsign frames. Included by nora2.c. */

#define PI2 (2.0 * M_PI)
#define NPIL 9                    /* pilots in a frame */
#define DF ((double)FS / NFFT)
#define DEC 4                     /* the search runs at 2 kHz */
#define TBODY (NFFT / DEC)
#define TSYM (NSYM / DEC)
#define TCP (NCP / DEC)
#define TFRAME (FRAME / DEC)
#define PAIR (2 * TFRAME)
#define NTUNE 31                  /* +-150 Hz in steps of 10 */
#define SFFT 320                  /* correlation block: TFRAME new starts */
#define H1 64                     /* half lengths of the filters */
#define H2 32
#define CAP (44 * FRAME)          /* audio kept */
#define MCAP (12 * PAIR)
#define NMODE 24
#define NCHK 6
#define NWRONG 16
#define LEARN 8                   /* frames of the past heard before the first voice */
#define WAIT_LOST 10
#define PROBE 7                   /* a lock on the pilots alone starts this close to being let go */
#define KEEP 0.85f
#define OVER_AT 11.0f
#define S_SIG 5.0f                /* start frame: sigmas worth a look, evidence needed */
#define S_LLR 18.0f
#define S_OTHER 40.0f            /* a start frame while a signal is followed well: noise in a fade reaches 18 to 25 */
#define LLR_MIN 24.0f
#define S_NET -4.0f               /* evidence left over uneven noise, start frame and pilots: for the real noise tried 1 find in 70 minutes is left */
#define P_NET -8.0f
#define OTHER 10.0f               /* evidence for another mode's rhythm: 40 and more on such signals, 8 at most on ours */
#define STAY 5.0f                 /* another mode there too: pilots that fit this well keep the lock all the same */
#define P_SURE 50.0f              /* the same for a new lock on the pilots: evidence of at least this and 4 a frame */
#define COARSE 7.0f               /* less evidence than this at a coarse look: not worth a close one */

static const float Q_MIN[4] = {6.5f, 6.0f, 5.5f, 5.0f};   /* for 1, 2, 4, 8 frame pairs */
static const double CHK_SNR[3] = {-3, 3, 12}, CHK_SPREAD[2] = {0.2, 1.5};
static const double SNRS[6] = {-3, 1, 5, 10, 16, 24}, SPREADS[4] = {0.1, 0.5, 1.5, 3.0};
enum { VOICE, CALL, OVER };
enum { NDF = 57, NDT = 29 };      /* shifts tried: tuning +-14 Hz in 0.5, start +-7 ms in 0.5 */

#include "notch.inc"

/* Likelihood of n pilots under a channel model of low rank: (|v|^2 - |W v|^2) / z + logdet. */
typedef struct { int n, r; float z, ld; cpx *W; } gauss_t;
typedef struct { int n; float *ld, *n0; cpx *A, *Ri; float *ev; } est_t;   /* A: NCELL x n, Ri: n x n, ev: NCELL, a mode */
typedef struct { double now, t0, fo; float l; int n; } hit_t;

typedef struct path_s path_t;
typedef struct {
    path_t *pa;           /* the path over two seconds */
    float fy[ND][2 * NV], fc[ND][NV]; int since;      /* the last voice frame; voice frames since a callsign frame */
    int ps[NPIL], pc[NPIL];       /* where the pilots are: symbol, carrier */
    cpx f1[2 * H1 + 1], f2[2 * H2 + 1], f3[2 * H2 + 1];
    float raw[2 * H1 + 1];
    cpx *ya, *yb;                 /* analytic audio; the same in our band only (used up to nb) */
    cpx *b; long nb2;             /* 2 kHz, mixed to zero; b[i] is audio sample (b0 + i) * DEC */
    long base, n, b0, corr;       /* first and next audio sample kept; next start to correlate */
    fft_t fs, f288;
    cpx *HT;                      /* spectra of NTUNE x (6 pilot + 3 start) symbols */
    float *M, *B; long m0;        /* power at every start: frame pairs, start frame */
    gauss_t chk[4][NCHK], st[3];
    est_t est[2][4];
    cpx wrong[NWRONG][16 * NPIL];
    /* follower */
    int on, frame, learn_until_set; double t, fo, ph, ref, learn; int from_start;
    cpx L[5][NPIL], Y[5][NCELL]; int have[5], kind[5]; double pt[5], pf[5]; float ends[3];
    float sm[NMODE], so[7], sd[13], q, lev; int mode;
    float acc[108], e2, soft; int bad; double dead;      /* audio before this is not searched again */
    float bestq; long silent;
    float blk, was; long fresh;   /* power of this block of input and the one before; where the audio last came back from silence */
    char call[12], grid[8];
    nora2_status_t stat;
    float g[NDF * NDT], sorted[NDF * NDT], tots[NDF * NDT], S[NTUNE * PAIR], T[NTUNE * PAIR];   /* working space */
    cpx part[8][16 * NPIL];
    uint8_t from[3 * ID_K][64];
    notch_t notch;
} rx_t;

static cpx cmul(cpx a, cpx b) { cpx r = {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; return r; }
static cpx cmulc(cpx a, cpx b) { cpx r = {a.re * b.re + a.im * b.im, a.im * b.re - a.re * b.im}; return r; }   /* a conj(b) */
static cpx cis(double p) { cpx r = {(float)cos(p), (float)sin(p)}; return r; }
static float pw(cpx a) { return a.re * a.re + a.im * a.im; }

/* ---------------------------------------------------------- channel models */
typedef struct { double re, im; } dcpx;

/* Channel covariance: delays even on -1 to 5.25 ms, Gaussian Doppler. */
static dcpx cov(int s1, int c1, int s2, int c2, double spread) {
    double d = (c1 - c2) * DF, t = (double)(s1 - s2) * NSYM / FS, x = M_PI * d * 6.25e-3, a = M_PI * t * spread / 2;
    double g = (x == 0 ? 1 : sin(x) / x) * exp(-2 * a * a), p = -M_PI * d * 4.25e-3;
    dcpx r = {g * cos(p), g * sin(p)};
    return r;
}

/* Lower Cholesky factor in place, n x n. Returns log det. */
static double chol(dcpx *a, int n) {
    double ld = 0;
    for (int j = 0; j < n; j++) {
        double s = a[j * n + j].re;
        for (int k = 0; k < j; k++) s -= a[j * n + k].re * a[j * n + k].re + a[j * n + k].im * a[j * n + k].im;
        s = sqrt(s > 1e-12 ? s : 1e-12); ld += 2 * log(s);
        a[j * n + j].re = s; a[j * n + j].im = 0;
        for (int i = j + 1; i < n; i++) {
            dcpx t = a[i * n + j];
            for (int k = 0; k < j; k++) {
                dcpx u = a[i * n + k], v = a[j * n + k];
                t.re -= u.re * v.re + u.im * v.im; t.im -= u.im * v.re - u.re * v.im;
            }
            a[i * n + j].re = t.re / s; a[i * n + j].im = t.im / s;
        }
    }
    return ld;
}

/* x := L^-1 x */
static void solve(const dcpx *l, int n, dcpx *x) {
    for (int i = 0; i < n; i++) {
        dcpx t = x[i];
        for (int k = 0; k < i; k++) { dcpx a = l[i * n + k]; t.re -= a.re * x[k].re - a.im * x[k].im; t.im -= a.re * x[k].im + a.im * x[k].re; }
        x[i].re = t.re / l[i * n + i].re; x[i].im = t.im / l[i * n + i].re;
    }
}

/* Unit-power signal of channel covariance K(spread) at snr, plus noise, both scaled to total power 1. */
static void gauss_make(gauss_t *g, const int *s, const int *c, int n, double snr, double spread) {
    double z = pow(10, -snr / 10), sc = 1 / (1 + z), nz = z * sc, tr = 1;
    int r = 0, cap = n < 80 ? n : 80;
    dcpx *B = calloc((size_t)n * cap, sizeof(dcpx)); double *d = malloc(sizeof(double) * n);
    for (int i = 0; i < n; i++) d[i] = sc;
    while (r < cap) {                                     /* pivoted Cholesky: stops when what is left is far below the noise */
        int p = 0;
        for (int i = 1; i < n; i++) if (d[i] > d[p]) p = i;
        tr = d[p];
        if (tr < 3e-3 * nz) break;
        double q = sqrt(tr);
        for (int i = 0; i < n; i++) {
            dcpx t = cov(s[i], c[i], s[p], c[p], spread); t.re *= sc; t.im *= sc;
            for (int k = 0; k < r; k++) { dcpx u = B[i * cap + k], v = B[p * cap + k]; t.re -= u.re * v.re + u.im * v.im; t.im -= u.im * v.re - u.re * v.im; }
            B[i * cap + r].re = t.re / q; B[i * cap + r].im = t.im / q;
            d[i] -= (t.re * t.re + t.im * t.im) / tr;
        }
        r++;
    }
    dcpx *C = calloc((size_t)r * r, sizeof(dcpx)), *x = malloc(sizeof(dcpx) * (size_t)r);
    for (int a = 0; a < r; a++) for (int b = 0; b < r; b++) {          /* nz I + B^H B */
        dcpx t = {a == b ? nz : 0, 0};
        for (int i = 0; i < n; i++) { dcpx u = B[i * cap + a], v = B[i * cap + b]; t.re += u.re * v.re + u.im * v.im; t.im += u.re * v.im - u.im * v.re; }
        C[a * r + b] = t;
    }
    g->n = n; g->r = r; g->z = (float)nz; g->ld = (float)(chol(C, r) + (n - r) * log(nz));
    g->W = malloc(sizeof(cpx) * (size_t)r * n);
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < r; k++) { x[k].re = B[i * cap + k].re; x[k].im = -B[i * cap + k].im; }
        solve(C, r, x);
        for (int k = 0; k < r; k++) { g->W[k * n + i].re = (float)x[k].re; g->W[k * n + i].im = (float)x[k].im; }
    }
    free(B); free(d); free(C); free(x);
}

static cpx cdot(const cpx *a, const cpx *b, int n) {       /* sum a b */
    float re = 0, im = 0;
    for (int i = 0; i < n; i++) { re += a[i].re * b[i].re - a[i].im * b[i].im; im += a[i].re * b[i].im + a[i].im * b[i].re; }
    cpx r = {re, im};
    return r;
}

/* - log likelihood, constants left out */
static float gauss_nll(const gauss_t *g, const cpx *v) {
    float e = 0, p = 0;
    for (int i = 0; i < g->n; i++) e += pw(v[i]);
    for (int k = 0; k < g->r; k++) p += pw(cdot(g->W + (size_t)k * g->n, v, g->n));
    return (e - p) / g->z + g->ld;
}

static void est_make(est_t *e, const rx_t *x, int past, int next) {
    int k = past + 1 + next, n = k * NPIL, s[45], c[45];
    for (int i = 0; i < n; i++) { s[i] = x->ps[i % NPIL] + NF * (i / NPIL - past); c[i] = x->pc[i % NPIL]; }
    e->n = n; e->ld = malloc(sizeof(float) * NMODE); e->n0 = malloc(sizeof(float) * NMODE);
    e->A = malloc(sizeof(cpx) * NMODE * NCELL * (size_t)n); e->Ri = malloc(sizeof(cpx) * NMODE * (size_t)n * n); e->ev = malloc(sizeof(float) * NMODE * NCELL);
    dcpx R[45 * 45], Li[45 * 45], u[45];
    for (int m = 0; m < NMODE; m++) {
        double z = pow(10, -SNRS[m / 4] / 10), sp = SPREADS[m % 4];
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { R[i * n + j] = cov(s[i], c[i], s[j], c[j], sp); if (i == j) R[i * n + j].re += z; }
        e->ld[m] = (float)chol(R, n); e->n0[m] = (float)z;
        for (int j = 0; j < n; j++) {                        /* columns of L^-1 */
            for (int i = 0; i < n; i++) { u[i].re = i == j; u[i].im = 0; }
            solve(R, n, u);
            for (int i = 0; i < n; i++) Li[i * n + j] = u[i];
        }
        cpx *Ri = e->Ri + (size_t)m * n * n, *A = e->A + (size_t)m * NCELL * n;
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
            double re = 0, im = 0;
            for (int q = i > j ? i : j; q < n; q++) { dcpx a = Li[q * n + i], b = Li[q * n + j]; re += a.re * b.re + a.im * b.im; im += a.re * b.im - a.im * b.re; }
            Ri[i * n + j].re = (float)re; Ri[i * n + j].im = (float)im;
        }
        for (int d = 0; d < NCELL; d++) {
            double left = 1;
            for (int j = 0; j < n; j++) {
                double re = 0, im = 0;
                for (int i = 0; i < n; i++) { dcpx a = cov(d / NC, d % NC, s[i], c[i], sp); cpx b = Ri[i * n + j]; re += a.re * b.re - a.im * b.im; im += a.re * b.im + a.im * b.re; }
                A[d * n + j].re = (float)re; A[d * n + j].im = (float)im;
                dcpx a = cov(d / NC, d % NC, s[j], c[j], sp); left -= re * a.re + im * a.im;
            }
            e->ev[m * NCELL + d] = left > 0 ? (float)left : 0;
        }
    }
}

/* Re(v^H R v) */
static float quad(const cpx *R, const cpx *v, int n) {
    float s = 0;
    for (int i = 0; i < n; i++) { cpx t = cdot(R + (size_t)i * n, v, n); s += v[i].re * t.re + v[i].im * t.im; }
    return s;
}

static double wrap(double a, double p) { return a - p * floor(a / p); }

/* ------------------------------------------------------------------ the path over two seconds */
/* The path of a frame comes from the pilots of up to LP frames (2 s; one of them is the next frame, so there is no extra delay). Many models,
 * strength x fading speed x how far the delays are apart; those that fit the pilots best share the answer. A static crash and a disturbed
 * carrier count for little. Only the voice and the callsign use it: lock, tuning and timing do not. */
#define LP 17
#define LPIL (LP * NPIL)
#define LCAP 96                   /* most numbers a model may need */
#define LSN 6
#define LSP 7
#define LW 3
#define LSET (LSN * LSP)
#define LMOD (LW * LSET)
#define LOUD 4.0f                 /* a symbol this much stronger than the middle one is held to that */
#define CRASH 2.0f                /* this much stronger than expected: more noise in this symbol */
#define HIT 3.0f                  /* the same for a carrier, over HITS frames */
#define HITS 3
#define WILD 6                    /* from this speed on the pilots of a few frames are better */
#define K_MIN 6.0f                /* evidence needed to read a frame as callsign after all */
static const double LSNR[LSN] = {-6, -3, 0, 3, 7, 12}, LSPR[LSP] = {0.03, 0.1, 0.25, 0.5, 1, 1.8, 3}, LWID[LW] = {6.25, 1, 2.75};
static const int LLEN[2] = {9, LP};       /* frames: the first look and the full one */

typedef struct { int r; float z, ld; cpx *W, *G; float *ev; } model_t;      /* W: r x pilots, G: NCELL x r */
struct path_s {
    model_t t[2][LMOD];
    cpx L[LP][NPIL]; float pow[LP][NF], cp[LP][NC]; double pt[LP], fo[LP], ph[LP]; int have;
    double df, tau[LW]; int mode;
};

static dcpx path_cov(int s1, int c1, int s2, int c2, double spread, int nar) {
    double lo = nar ? -.5e-3 * LWID[nar] : -1e-3, hi = nar ? .5e-3 * LWID[nar] : 5.25e-3, d = (c1 - c2) * DF, t = (double)(s1 - s2) * NSYM / FS, x = M_PI * d * (hi - lo), a = M_PI * t * spread / 2;
    double g = (x == 0 ? 1 : sin(x) / x) * exp(-2 * a * a), p = -M_PI * d * (hi + lo); dcpx r = {g * cos(p), g * sin(p)};
    return r;
}

/* The path at the pilots and at the cells together, as few numbers as needed (pivoted Cholesky), then those numbers from the pilots. */
static void model_make(model_t *g, const rx_t *x, int lp, double snr, double spread, int nar) {
    int n = lp * NPIL, all = n + NCELL, *s = malloc(sizeof(int) * 2 * all), *c = s + all, r = 0;
    double z = pow(10, -snr / 10), sc = 1 / (1 + z), nz = z * sc;
    for (int i = 0; i < n; i++) { s[i] = x->ps[i % NPIL] + NF * (i / NPIL - (lp - 2)); c[i] = x->pc[i % NPIL]; }
    for (int d = 0; d < NCELL; d++) { s[n + d] = d / NC; c[n + d] = d % NC; }
    dcpx *B = calloc((size_t)all * LCAP, sizeof(dcpx)), *u = malloc(sizeof(dcpx) * LCAP); double *d = malloc(sizeof(double) * all);
    for (int i = 0; i < all; i++) d[i] = sc;
    while (r < LCAP) {
        int p = 0;
        for (int i = 1; i < all; i++) if (d[i] > d[p]) p = i;
        if (d[p] < 3e-3 * nz) break;
        double q = sqrt(d[p]);
        for (int i = 0; i < all; i++) {
            dcpx t = path_cov(s[i], c[i], s[p], c[p], spread, nar); t.re *= sc; t.im *= sc;
            for (int k = 0; k < r; k++) { dcpx a = B[i * LCAP + k], b = B[p * LCAP + k]; t.re -= a.re * b.re + a.im * b.im; t.im -= a.im * b.re - a.re * b.im; }
            B[i * LCAP + r].re = t.re / q; B[i * LCAP + r].im = t.im / q; 
        }
        for (int i = 0; i < all; i++) { dcpx t = B[i * LCAP + r]; d[i] -= t.re * t.re + t.im * t.im; }
        r++;
    }
    dcpx *C = calloc((size_t)r * r, sizeof(dcpx));
    for (int a = 0; a < r; a++) for (int b = 0; b <= a; b++) {
        dcpx t = {a == b ? nz : 0, 0};
        for (int i = 0; i < n; i++) { dcpx p = B[i * LCAP + a], v = B[i * LCAP + b]; t.re += p.re * v.re + p.im * v.im; t.im += p.re * v.im - p.im * v.re; }
        C[a * r + b] = t; C[b * r + a].re = t.re; C[b * r + a].im = -t.im;
    }
    g->r = r; g->z = (float)nz; g->ld = (float)(chol(C, r) + (n - r) * log(nz));
    g->W = malloc(sizeof(cpx) * (size_t)r * n); g->G = malloc(sizeof(cpx) * (size_t)NCELL * r); g->ev = malloc(sizeof(float) * NCELL);
    for (int i = 0; i < all; i++) {
        for (int k = 0; k < r; k++) { u[k].re = B[i * LCAP + k].re; u[k].im = -B[i * LCAP + k].im; }
        solve(C, r, u);
        if (i < n) for (int k = 0; k < r; k++) { g->W[k * n + i].re = (float)u[k].re; g->W[k * n + i].im = (float)u[k].im; }
        else { double e = 0; for (int k = 0; k < r; k++) { g->G[(i - n) * r + k].re = (float)u[k].re; g->G[(i - n) * r + k].im = (float)-u[k].im; e += u[k].re * u[k].re + u[k].im * u[k].im; } g->ev[i - n] = (float)(nz * e + (d[i] > 0 ? d[i] : 0)); }
    }
    free(B); free(u); free(d); free(C); free(s);
}

static void path_open(path_t *l, const rx_t *x) {
    for (int k = 0; k < 2; k++) for (int m = 0; m < LMOD; m++) model_make(&l->t[k][m], x, LLEN[k], LSNR[m / LSP % LSN], LSPR[m % LSP], m / LSET);
}
static void path_close(path_t *l) { for (int k = 0; k < 2; k++) for (int m = 0; m < LMOD; m++) { free(l->t[k][m].W); free(l->t[k][m].G); free(l->t[k][m].ev); } }
static void path_reset(path_t *l) { l->have = 0; l->mode = LSET + 2 * LSP + 1; l->df = 0; memset(l->tau, 0, sizeof l->tau); }
static void path_push(path_t *l, const cpx *L, const cpx *Y, double t, double fo, double ph) {
    memmove(l->L[0], l->L[1], sizeof l->L[0] * (LP - 1)); memcpy(l->L[LP - 1], L, sizeof l->L[0]);
    memmove(l->pow[0], l->pow[1], sizeof l->pow[0] * (LP - 1)); for (int s = 0; s < NF; s++) { float p = 0; for (int c = 0; c < NC; c++) p += pw(Y[s * NC + c]) / NC; l->pow[LP - 1][s] = p; }
    memmove(l->cp[0], l->cp[1], sizeof l->cp[0] * (LP - 1)); for (int c = 0; c < NC; c++) { float p = 0; for (int s = 0; s < NF; s++) p += pw(Y[s * NC + c]) / NF; l->cp[LP - 1][c] = p; }
    memmove(l->pt, l->pt + 1, sizeof(double) * (LP - 1)); memmove(l->fo, l->fo + 1, sizeof(double) * (LP - 1)); memmove(l->ph, l->ph + 1, sizeof(double) * (LP - 1));
    l->pt[LP - 1] = t; l->fo[LP - 1] = fo; l->ph[LP - 1] = ph; l->have++;
}

static void path_turn(const rx_t *x, const cpx *v, int lp, double df, double tau, cpx *w) {
    cpx a[LP * NF], b[NC];
    for (int i = 0; i < lp * NF; i++) a[i] = cis(-PI2 * df * (i - NF * (lp - 2)) * NSYM / FS);
    for (int c = 0; c < NC; c++) b[c] = cis(PI2 * tau * c * DF);
    for (int i = 0; i < lp * NPIL; i++) w[i] = cmul(v[i], cmul(a[i / NPIL * NF + x->ps[i % NPIL]], b[x->pc[i % NPIL]]));
}
static float path_score(const model_t *g, const cpx *w, int n, float e, float lev) {
    float p = 0; for (int k = 0; k < g->r; k++) p += pw(cdot(g->W + (size_t)k * n, w, n));
    return (p - e) / (g->z * lev) - g->ld;
}

static int by_size(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
/* The pilots kept, all with the tuning of the frame in question. Returns their power. */
static float path_gather(const path_t *l, const rx_t *x, int lp, cpx *v) {
    int low = 0; float e = 0, sorted[LP * NF], mid;                           /* a static crash counts for no more than a strong signal would */
    memcpy(sorted, l->pow[LP - lp], sizeof(float) * lp * NF); qsort(sorted, lp * NF, sizeof(float), by_size);
    while (low < lp * NF - 9 && sorted[low] < 1e-2f * sorted[lp * NF - 9]) low++;                /* silence does not count, nor do the loudest */
    mid = sorted[(low + lp * NF) / 2] * LOUD; if (mid < 1e-12f) mid = 1e-12f;
    for (int f = 0; f < lp; f++) {
        int q = LP - lp + f, o = LP - 2;
        for (int s = 0; s < NF; s++) {
            double i = lround(l->pt[q]) + NCP - 4 + s * NSYM - x->ref; cpx a = cis(wrap(l->ph[q] - l->ph[o] + PI2 * (l->fo[q] - l->fo[o]) * i / FS, PI2)); if (l->pow[q][s] > mid) { float g = sqrtf(mid / l->pow[q][s]); a.re *= g; a.im *= g; }
            for (int j = 0; j < NPIL; j++) if (x->ps[j] == s) { v[f * NPIL + j] = cmul(l->L[q][j], a); e += pw(v[f * NPIL + j]); }
        }
    }
    return e;
}

/* Was the frame before the last read right, voice or callsign? Pilots and markers again, now over two seconds. For the older frames, the
 * first time: the pilots only. A callsign frame has the pilots of its first and last symbol the other way round. Returns 1 when that frame has changed. */
static int path_kind(path_t *l, const rx_t *x, int kind) {
    int k = l->have >= LP ? 1 : 0, lp = LLEN[k], n = lp * NPIL, first = l->have == LLEN[0]; if (l->have < lp) return 0;
    const model_t *g = l->t[k] + l->mode; cpx v[LPIL], w[LPIL], u[LCAP], du[LCAP]; float e = path_gather(l, x, lp, v), lev = e / n; if (lev < 1e-12f) lev = 1e-12f;
    double tau = l->tau[l->mode / LSET]; int r = g->r; float zl = g->z * lev;
    path_turn(x, v, lp, l->df, tau, w); for (int i = 0; i < r; i++) u[i] = cdot(g->W + (size_t)i * n, w, n);
    for (int f = first ? 0 : lp - 2; f < lp - 1; f++) {
        int o = LP - lp + f; float h[2] = {0, 0};
        for (int i = 0; i < r; i++) { cpx t = {0, 0}; const cpx *W = g->W + (size_t)i * n; for (int j = f * NPIL; j < (f + 1) * NPIL; j++) if (x->ps[j % NPIL] != 1) { cpx a = cmul(W[j], w[j]); t.re -= 2 * a.re; t.im -= 2 * a.im; } du[i] = t; }
        for (int y = 0; y < 2; y++) {
            cpx c[LCAP]; for (int i = 0; i < r; i++) { c[i].re = u[i].re + y * du[i].re; c[i].im = u[i].im + y * du[i].im; h[y] += pw(c[i]) / zl; }
            if (f == lp - 2) for (int i = 0; i < 24; i++) {
                int d = ID_MARK[i]; cpx H = cmul(cdot(g->G + (size_t)d * r, c, r), cis(PI2 * (l->df * (d / NC) * NSYM / FS - tau * (d % NC) * DF))), Y = x->Y[3][d]; float nz = lev * (g->z + g->ev[d]);
                if (y == (kind == 0)) { cpx t = cmul(H, ID_MARKS[0][i]); t.re = Y.re - t.re; t.im = Y.im - t.im; h[y] -= pw(t) / nz + logf(nz); } else { nz += pw(H); h[y] -= pw(Y) / nz + logf(nz); }
            }
        }
        if (f == lp - 2 && kind == 2) continue;
        if (h[1] > h[0] + K_MIN) {
            for (int i = 0; i < NPIL; i++) if (x->ps[i] != 1) { l->L[o][i].re *= -1; l->L[o][i].im *= -1; }
            for (int i = 0; i < r; i++) { u[i].re += du[i].re; u[i].im += du[i].im; }
            for (int j = f * NPIL; j < (f + 1) * NPIL; j++) if (x->ps[j % NPIL] != 1) { w[j].re *= -1; w[j].im *= -1; }
            if (f == lp - 2) return 1;
        }
    }
    return 0;
}

/* The path of the frame before the last and the noise on it. Returns how much it is to be believed, 0 to 1:
 * not while there is too little, and less when the path changes too fast for this to be of use. */
static float path_read(path_t *l, const rx_t *x, cpx *H, float *nz) {
    int k = l->have >= LP, lp = LLEN[k], n = lp * NPIL, bm = 0; if (l->have < lp) return 0;
    const model_t *T = l->t[k]; cpx v[LPIL], w[LW][LPIL], *z = w[0]; float e = path_gather(l, x, lp, v), lev = e / n, best, sc[LMOD]; if (lev < 1e-12f) lev = 1e-12f;
    for (int q = 1; q < LW; q++) {                               /* where the delays lie, if they are close together */
        const model_t *g = T + l->mode % LSET + q * LSET; double lo = -1 + .5 * LWID[q], hi = 5.25 - .5 * LWID[q], b = 0; int c = (int)((hi - lo) / .5) + 1;
        best = -1e30f; for (int j = 0; j <= c; j++) { double t = (lo + (hi - lo) * j / c) * 1e-3; path_turn(x, v, lp, l->df, t, z); float a = path_score(g, z, n, e, lev); if (a > best) { best = a; b = t; } }
        l->tau[q] = b;
    }
    double b = l->df;                                            /* what is left of the tuning error */
    best = -1e30f; for (int j = -12; j <= 12; j++) { double f = .04 * j; path_turn(x, v, lp, f, l->tau[l->mode / LSET], z); float a = path_score(T + l->mode, z, n, e, lev); if (a > best) { best = a; b = f; } }
    l->df = b;
    best = -1e30f;
    for (int q = 0; q < LW; q++) { path_turn(x, v, lp, l->df, l->tau[q], w[q]); for (int m = q * LSET; m < (q + 1) * LSET; m++) { sc[m] = path_score(T + m, w[q], n, e, lev) - 3 * (q > 0); if (sc[m] > best) { best = sc[m]; bm = m; } } }
    l->mode = bm;
    double tot = 0, wild = 0; float vr[NCELL] = {0}; memset(H, 0, sizeof(cpx) * NCELL); memset(nz, 0, sizeof(float) * NCELL);
    for (int q = 0; q < LW; q++) {                               /* every model that fits about as well as the best, each in proportion */
        cpx back[NCELL], u[LCAP]; for (int d = 0; d < NCELL; d++) back[d] = cis(PI2 * (l->df * (d / NC) * NSYM / FS - l->tau[q] * (d % NC) * DF));
        for (int m = q * LSET; m < (q + 1) * LSET; m++) {
            const model_t *g = T + m; float p = expf(sc[m] - best); if (p < .05f) continue;
            for (int i = 0; i < g->r; i++) u[i] = cdot(g->W + (size_t)i * n, w[q], n);
            for (int d = 0; d < NCELL; d++) { cpx h = cmul(cdot(g->G + (size_t)d * g->r, u, g->r), back[d]); H[d].re += p * h.re; H[d].im += p * h.im; vr[d] += p * pw(h); nz[d] += p * lev * (g->z + g->ev[d]); }
            tot += p; if (m % LSP >= WILD) wild += p;
        }
    }
    for (int d = 0; d < NCELL; d++) { H[d].re /= (float)tot; H[d].im /= (float)tot; float s = vr[d] / (float)tot - pw(H[d]); nz[d] = nz[d] / (float)tot + (s > 0 ? s : 0); }

    float q[NC], is[NC], want[NC];                               /* a disturbed carrier: louder than expected for a while, and more so than the others */
    for (int c = 0; c < NC; c++) {
        is[c] = want[c] = 0; for (int f = 1; f <= HITS; f++) is[c] += l->cp[LP - f][c] / HITS;
        for (int s = 0; s < NF; s++) want[c] += (pw(H[s * NC + c]) + nz[s * NC + c]) / NF;
        q[c] = is[c] / want[c];
    }
    qsort(q, NC, sizeof(float), by_size); float lim = HIT * (q[NC / 2] > 1 ? q[NC / 2] : 1);
    for (int c = 0; c < NC; c++) if (is[c] > lim * want[c]) for (int s = 0; s < NF; s++) nz[s * NC + c] += is[c] - want[c];
    for (int s = 0; s < NF; s++) {                               /* a crash in this very symbol */
        float p = 0; for (int c = s * NC; c < (s + 1) * NC; c++) p += (pw(H[c]) + nz[c]) / NC;
        if (l->pow[LP - 2][s] > CRASH * p) for (int c = s * NC; c < (s + 1) * NC; c++) nz[c] += l->pow[LP - 2][s] - p;
    }
    return (float)(1 - wild / tot);
}

/* ------------------------------------------------------------------ search */
static void rx_open(nora2_t *m) {
    rx_t *x = calloc(1, sizeof *x);
    float h[2 * H1 + 1];
    m->rx = x;
    int n = 0;
    for (int i = 0; i < NCELL; i++) if (MASK[i]) { x->ps[n] = i / NC; x->pc[n++] = i % NC; }
    fft_init(&x->fs, SFFT); fft_init(&x->f288, NFFT);
    bandpass(h, 2 * H1 + 1, -1150, 1150, 5.0);
    for (int i = 0; i <= 2 * H1; i++) { x->f1[i] = cis(PI2 * 1500 * (i - H1) / FS); x->f1[i].re *= 2 * h[i]; x->f1[i].im *= 2 * h[i]; }
    bandpass(h, 2 * H2 + 1, -520, 520, 2.4);
    for (int i = 0; i <= 2 * H2; i++) { x->f2[i] = cis(PI2 * 1500 * (i - H2) / FS); x->f2[i].re *= h[i]; x->f2[i].im *= h[i]; }
    bandpass(h, 2 * H2 + 1, -600, 600, 2.4);
    for (int i = 0; i <= 2 * H2; i++) { x->f3[i] = cis(PI2 * 1500 * (i - H2) / FS); x->f3[i].re *= h[i]; x->f3[i].im *= h[i]; }
    x->ya = calloc(CAP, sizeof(cpx)); x->yb = calloc(CAP, sizeof(cpx)); x->b = calloc(CAP / DEC, sizeof(cpx));
    x->M = calloc((size_t)NTUNE * MCAP, sizeof(float)); x->B = calloc((size_t)NTUNE * MCAP, sizeof(float));
    x->HT = malloc(sizeof(cpx) * NTUNE * 9 * SFFT);
    for (int f = 0; f < NTUNE; f++) for (int k = 0; k < 9; k++) {
        cpx t[SFFT], *H = x->HT + (size_t)(f * 9 + k) * SFFT;
        memset(t, 0, sizeof t);
        for (int i = 0; i < TBODY; i++) for (int c = 0; c < NC; c++) {
            const cpx *v = k < 6 ? &PILOT[k / 3][(k % 3) * NC + c] : &START[(k - 6) * NC + c];
            if (v->re == 0 && v->im == 0) continue;
            cpx w = cmul(*v, cis(PI2 * ((double)(K0 + c - 54) * i / TBODY + (f * 10.0 - 150.0) * i * DEC / FS))); t[i].re += w.re; t[i].im += w.im;
        }
        fft_fwd(&x->fs, t, H);
        for (int i = 0; i < SFFT; i++) { H[i].re /= SFFT; H[i].im /= -SFFT; }
    }
    int s[16 * NPIL], c[16 * NPIL];
    for (int i = 0; i < 16 * NPIL; i++) { s[i] = x->ps[i % NPIL] + NF * (i / NPIL); c[i] = x->pc[i % NPIL]; }
    for (int w = 0; w < 4; w++) for (int k = 0; k < NCHK; k++) gauss_make(&x->chk[w][k], s, c, (2 << w) * NPIL, CHK_SNR[k / 2], CHK_SPREAD[k % 2]);
    int s2[NCELL], c2[NCELL];
    for (int i = 0; i < NCELL; i++) { s2[i] = i / NC; c2[i] = i % NC; }
    for (int k = 0; k < 3; k++) gauss_make(&x->st[k], s2, c2, NCELL, CHK_SNR[k], 1.0);
    for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) est_make(&x->est[i][k], x, k, i);
    x->pa = calloc(1, sizeof *x->pa); path_open(x->pa, x);
    uint32_t r = 5;
    for (int i = 0; i < NWRONG; i++) for (int k = 0; k < 16 * NPIL; k++) { r = r * 1664525u + 1013904223u; x->wrong[i][k] = cis(PI2 * (r >> 8) / 16777216.0); }
    nora2_rx_reset(m);
}

static void rx_close(nora2_t *m) {
    rx_t *x = m->rx;
    fft_free(&x->fs); fft_free(&x->f288); path_close(x->pa); free(x->pa);
    for (int w = 0; w < 4; w++) for (int k = 0; k < NCHK; k++) free(x->chk[w][k].W);
    for (int k = 0; k < 3; k++) free(x->st[k].W);
    for (int i = 0; i < 8; i++) { est_t *e = &x->est[i / 4][i % 4]; free(e->ld); free(e->n0); free(e->A); free(e->Ri); free(e->ev); }
    free(x->ya); free(x->yb); free(x->b); free(x->M); free(x->B); free(x->HT); free(x);
}

void nora2_rx_reset(nora2_t *m) {
    rx_t *x = m->rx;
    memset(x->raw, 0, sizeof x->raw); memset(&x->notch, 0, sizeof x->notch);
    memset(x->M, 0, sizeof(float) * NTUNE * MCAP); memset(x->B, 0, sizeof(float) * NTUNE * MCAP);
    x->base = x->n = x->b0 = x->nb2 = x->corr = 0; x->m0 = -MCAP / 2;
    x->on = 0; x->dead = 0; x->silent = 1 << 20; x->blk = x->was = 0; x->fresh = 0;
    memset(&x->stat, 0, sizeof x->stat);
    dec_reset(m);
}


/* Every OFDM voice mode repeats the end of each symbol just before it, at a distance and in a rhythm of its own: how surely has a[0..n) that of
 * lag and per, for the best start? A carrier repeats at any distance, so the mean over all starts is taken off. */
static float rhythm(const cpx *a, int n, int lag, int per) {
    float re[NSYM] = {0}, im[NSYM] = {0}, e[NSYM] = {0}, best = 0, mr = 0, mi = 0;
    int ns = (n - lag) / per;
    for (int s = 0; s < ns; s++, a += per) for (int k = 0; k < per; k++) { cpx q = cmulc(a[k + lag], a[k]); re[k] += q.re; im[k] += q.im; e[k] += pw(a[k]) + pw(a[k + lag]); }
    for (int k = 0; k < per; k++) { mr += re[k] / per; mi += im[k] / per; }
    for (int s = 0; s < per; s += 2) {
        float x = 0, y = 0, p = 1e-12f;
        for (int i = 0; i < NCP - 6; i++) { int k = (s + i) % per; x += re[k] - mr; y += im[k] - mi; p += e[k]; }
        float q = 2 * sqrtf(x * x + y * y) / p, l = -ns * 3.2f * logf(1 - (q > .98f ? .96f : q * q));
        if (l > best) best = l;
    }
    return best;
}

/* Another mode on our frequencies? RADE V2 has symbols of 128 + 32 samples; RADE V1, NORA V1 and Mondrian 160 + 32. Only our own band is
 * looked at, so a narrow filter in the radio does no harm. n samples from t0. */
static int foreign(const rx_t *x, double t0, int n) {
    long a = (long)t0 - x->base;
    if (a + n > x->n - x->base) a = x->n - x->base - n;
    if (a < 0) a = 0;
    if (a + n > x->n - x->base) return 0;
    const cpx *v = x->yb + a; float l = rhythm(v, n, 128, 160), k = rhythm(v, n, 160, 192);
    if (k > l) l = k;
    return l > OTHER && l > rhythm(v, n, NFFT, NSYM) + 4;
}

/* The guard gaps, each a copy of the end of its symbol 36 ms later: correlation and power for start t. */
static void gaps(const rx_t *x, long t, int nsym, cpx *c, float *p) {
    double re = 0, im = 0, e = 0;
    for (int s = 0; s < nsym; s++) {
        long a = t + (long)s * NSYM + 4 - x->base;
        if (a < 0 || a + NCP - 6 + NFFT > x->n - x->base) continue;
        const cpx *u = x->yb + a, *v = u + NFFT;
        for (int i = 0; i < NCP - 6; i++) { cpx q = cmulc(v[i], u[i]); re += q.re; im += q.im; e += pw(u[i]) + pw(v[i]); }
    }
    c->re = (float)re; c->im = (float)im; *p = (float)(e / 2 + 1e-12);
}

static float gap_llr(cpx c, float p, double f, int nsym) {
    cpx r = cmul(c, cis(-PI2 * f * NFFT / FS)); float q = r.re / p;
    q = q < 0 ? 0 : q > 0.98f ? 0.98f : q;
    return -nsym * 3.2f * logf(1 - q * q);                  /* 3.2 independent samples a gap */
}

static void demod(const rx_t *x, long i0, double f, double phase, cpx *Y) {   /* 29 carriers of the symbol whose window starts at i0 */
    cpx t[NFFT], F[NFFT];
    double c = cos(phase), s = sin(phase), dc = cos(PI2 * f / FS), ds = -sin(PI2 * f / FS);
    const cpx *a = x->ya + (i0 - x->base);
    const float g = sqrtf((float)NC) / NFFT;
    for (int i = 0; i < NFFT; i++) {
        cpx w = {(float)c * g, (float)s * g}; t[i] = cmul(a[i], w);
        double q = c * dc - s * ds; s = c * ds + s * dc; c = q;
    }
    fft_fwd(&x->f288, t, F);
    memcpy(Y, F + K0, sizeof(cpx) * NC);
}

static int down(const void *a, const void *b) { float d = *(const float *)b - *(const float *)a; return (d > 0) - (d < 0); }

typedef struct { float tot, l; double t0, fo; float un; } found_t;

/* Real noise is uneven: carriers, crackles and other stations put its power into a few carriers or symbols. How much better does such noise
 * explain the n cells v (symbol s, carrier c) than even noise? pc, ps: power by carrier and by symbol, summed over ns symbols; changed here.
 * ps is left out (NULL) for the pilots: over many frames a station that has just come on is uneven in time as well. */
static float uneven(const cpx *v, const int *s, const int *c, int n, float *pc, float *ps, int ns) {
    float a = 1e-20f, d = 0;
    for (int k = 0; k < NC; k++) a += pc[k];
    a = NC * ns / a;                                         /* to mean 1, drawn towards even where there is little to go by */
    for (int k = 0; k < NC; k++) pc[k] = (pc[k] * a + 2) / (ns + 2);
    for (int k = 0; ps && k < ns; k++) ps[k] = (ps[k] * a + 2) / (NC + 2);
    for (int k = 0; k < n; k++) { float p = pc[c[k]] * (ps ? ps[s[k]] : 1); d += pw(v[k]) * (1 - 1 / p) - logf(p); }
    return d;
}

/* 2 << w frames from sample t0, both frame orders, small shifts of start and tuning: how much likelier are pilots than noise? */
static found_t check(rx_t *x, long t0, double near, int w) {
    int F = 2 << w, n = F * NPIL, ns = NF * F;
    found_t best = {-1e9f, -1e9f, (double)t0, near, 0};
    float *g = x->g, *sorted = x->sorted, *tots = x->tots;
    cpx (*part)[16 * NPIL] = x->part, v[16 * NPIL], bv[16 * NPIL];
    for (int order = 0; order < 2; order++) {
        long t = t0 + order * FRAME;
        if (t + (long)ns * NSYM + 100 > x->n) t -= 2 * FRAME;
        if (t - 100 < x->base || t + 240 < x->fresh) continue;   /* half silence, half noise looks like a station that has just come on */
        float gm = 0;
        for (int j = 0; j < NDT; j++) {
            cpx c; float p;
            gaps(x, t - 56 + 4 * j, ns, &c, &p);
            for (int i = 0; i < NDF; i++) { float q = gap_llr(c, p, near - 14 + 0.5 * i, ns); g[i * NDT + j] = q; if (q > gm) gm = q; }
        }
        memcpy(sorted, g, sizeof x->g); qsort(sorted, NDF * NDT, sizeof(float), down);
        float cut = gm - 14 > sorted[199] ? gm - 14 : sorted[199], lev = 0, bt = -1e9f, bh = 0, be = 0; int bi = 0, bj = 0, done[8] = {0}, count = 0;
        cpx Y[NC]; float pc[NC] = {0}, ps[NF * 16] = {0};
        for (int s = 0; s < ns; s++) { demod(x, t + NCP - 4 + (long)s * NSYM, near, 0, Y); for (int k = 0; k < NC; k++) { float p = pw(Y[k]); lev += p; pc[k] += p; ps[s] += p; } }
        float sc = 1 / sqrtf(lev / (ns * NC) + 1e-20f);
        for (int pass = 0; pass < 2; pass++) {               /* a coarse look first: most places have nothing */
        int si = pass || w > 1 ? 1 : 2, sj = pass ? 1 : 2;
        if (pass) { if (!count || bh < COARSE) break; count = 0; bt = -1e9f; }
        for (int i = 0; i < NDF; i += si) for (int j = 0; j < NDT; j += sj) {
            tots[i * NDT + j] = -1e9f;
            if (!(g[i * NDT + j] > cut)) continue;
            int m = i / 8; double fm = near - 14 + 0.5 * (m * 8 + 4 < NDF ? m * 8 + 4 : NDF - 1);
            if (!done[m]) {                                   /* pilots at tunings 4 Hz apart; between them only the phase turns */
                done[m] = 1;
                for (int k = 0; k < n; k++) {
                    int s = x->ps[k % NPIL] + NF * (k / NPIL), c = x->pc[k % NPIL];
                    double f = fm + (K0 + c) * DF, p0 = -PI2 * wrap(f * (t + NCP - 4 + (long)s * NSYM) / FS, 1.0) + PI2 * (K0 + c) * DF * wrap((double)(t + NCP - 4 + (long)s * NSYM), NFFT) / FS;
                    double cr = cos(p0), ci = sin(p0), dr = cos(PI2 * f / FS), di = -sin(PI2 * f / FS), re = 0, im = 0;
                    const cpx *a = x->ya + (t + NCP - 4 + (long)s * NSYM - x->base);
                    for (int q = 0; q < NFFT; q++) { re += a[q].re * cr - a[q].im * ci; im += a[q].re * ci + a[q].im * cr; double z = cr * dr - ci * di; ci = cr * di + ci * dr; cr = z; }
                    cpx y = {(float)re * sc * sqrtf((float)NC) / NFFT, (float)im * sc * sqrtf((float)NC) / NFFT};
                    part[m][k] = cmulc(y, PILOT[(k / NPIL) & 1][x->ps[k % NPIL] * NC + c]);
                }
            }
            double df = near - 14 + 0.5 * i - fm, dt = -56 + 4 * j;
            cpx es[48], ed[NC];
            for (int s = 0; s < ns; s++) es[s] = cis(-PI2 * df * s * NSYM / FS);
            for (int c = 0; c < NC; c++) ed[c] = cis(PI2 * dt * c * DF / FS);
            float e = 0, q = 1e9f;
            for (int k = 0; k < n; k++) { v[k] = cmul(part[m][k], cmul(es[x->ps[k % NPIL] + NF * (k / NPIL)], ed[x->pc[k % NPIL]])); e += pw(v[k]); }
            for (int k = 0; k < NCHK; k++) { float z = gauss_nll(&x->chk[w][k], v); if (z < q) q = z; }
            float h = e - q, tot = h + g[i * NDT + j];
            tots[i * NDT + j] = tot; count++;
            if (tot > bt) { bt = tot; bh = h; be = e; bi = i; bj = j; memcpy(bv, v, sizeof(cpx) * n); }
        }
        }
        if (!count || bt <= best.tot || bh < COARSE) continue;
        float con = 1e9f;                                    /* other signals fit wrong pilots as well as ours */
        if (bh > .5f * LLR_MIN) for (int r = 0; r < NWRONG; r++) {
            for (int k = 0; k < n; k++) v[k] = cmul(bv[k], x->wrong[r][k]);
            for (int k = 0; k < NCHK; k++) { float z = gauss_nll(&x->chk[w][k], v); if (z < con) con = z; }
        }
        con = bh > .5f * LLR_MIN ? bh - (be - con) : bh;
        int late = bj;                                       /* the latest start that fits as well has the first path at -1 ms */
        for (int j = bj; j < NDT; j++) if (tots[bi * NDT + j] > bt - 2) late = j;
        float l = bh, u = 2 * g[bi * NDT + bj] + 8;
        if (con + 8 < l) l = con + 8;
        if (u < l) l = u;
        int ks[16 * NPIL], kc[16 * NPIL];
        for (int k = 0; k < n; k++) { ks[k] = x->ps[k % NPIL] + NF * (k / NPIL); kc[k] = x->pc[k % NPIL]; }
        best.un = uneven(bv, ks, kc, n, pc, NULL, ns);
        best.tot = bt; best.l = l; best.t0 = (double)(t - 56 + 4 * late - 7); best.fo = near - 14 + 0.5 * bi;
    }
    return best;
}

/* A start frame among the TFRAME starts before `end` (2 kHz)? */
static int find_start(rx_t *x, long end, hit_t *h) {
    long a = end - TFRAME; int bf = 0; long bt = a; float top = -1; double mean = 0;
    for (int f = 0; f < NTUNE; f++) {
        const float *B = x->B + (size_t)f * MCAP - x->m0;
        for (long t = end - 4 * TFRAME; t < end; t++) { mean += B[t]; if (t >= a && B[t] > top) { top = B[t]; bf = f; bt = t; } }
    }
    mean /= NTUNE * 4.0 * TFRAME;
    if (mean < 1e-20 || (top / mean - 1) * 1.7320508 < S_SIG) return 0;
    long t0 = bt * DEC; double near = bf * 10.0 - 150.0;
    if (t0 - 100 < x->base || t0 + FRAME + 100 > x->n) return 0;
    cpx Y[NCELL], v[NCELL]; float lev = 0, tot[33][17], hh[33][17], bst = -1e9f; int bi = 0, bj = 0;
    for (int s = 0; s < NF; s++) { long i0 = t0 + NCP - 4 + s * NSYM; demod(x, i0, near, -PI2 * near * (double)(i0 - t0) / FS, Y + s * NC); }
    for (int i = 0; i < NCELL; i++) { lev += pw(Y[i]); Y[i] = cmulc(Y[i], START[i]); }
    float sc = 1 / sqrtf(lev / NCELL + 1e-20f);
    for (int pass = 0; pass < 2; pass++) {
    if (pass) { if (hh[bi][bj] < COARSE) return 0; bst = -1e9f; }
    for (int j = 0; j < 17; j += pass ? 1 : 2) {
        cpx c; float p, dt = -32.0f + 4 * j;
        gaps(x, t0 + (long)dt, NF, &c, &p);
        for (int i = 0; i < 33; i += pass ? 1 : 4) {
            double df = -8 + 0.5 * i; float e = 0, q = 1e9f;
            for (int k = 0; k < NCELL; k++) { cpx r = cis(-PI2 * df * (k / NC) * NSYM / FS + PI2 * dt * (k % NC) * DF / FS); v[k] = cmul(Y[k], r); v[k].re *= sc; v[k].im *= sc; e += pw(v[k]); }
            for (int k = 0; k < 3; k++) { float z = gauss_nll(&x->st[k], v); if (z < q) q = z; }
            hh[i][j] = e - q; tot[i][j] = e - q + gap_llr(c, p, near + df, NF);
            if (tot[i][j] > bst) { bst = tot[i][j]; bi = i; bj = j; }
        }
    }
    }
    int late = bj;
    for (int j = bj; j < 17; j++) if (tot[bi][j] > bst - 2) late = j;
    double fo = near - 8 + 0.5 * bi;
    if (hh[bi][bj] < S_LLR || foreign(x, (double)t0, FRAME)) return 0;
    float pc[NC] = {0}, ps[NF] = {0}; int s[NCELL], c[NCELL];
    for (int k = 0; k < NCELL; k++) {                        /* the cells as they fit best */
        s[k] = k / NC; c[k] = k % NC;
        v[k] = cmul(Y[k], cis(-PI2 * (-8 + 0.5 * bi) * s[k] * NSYM / FS + PI2 * (-32 + 4 * bj) * c[k] * DF / FS)); v[k].re *= sc; v[k].im *= sc;
        float p = pw(v[k]); pc[c[k]] += p; ps[s[k]] += p;
    }
    if (hh[bi][bj] - uneven(v, s, c, NCELL, pc, ps, NF) < S_NET) return 0;
    h->t0 = (double)(t0 - 32 + 4 * late - 7); h->fo = fo; h->l = hh[bi][bj]; h->n = 1;
    return 1;
}

/* The pilots of 1, 2, 4 and 8 frame pairs that end before `end` (2 kHz). */
static int find_pairs(rx_t *x, long end, hit_t *h) {
    float *S = x->S, *T = x->T;
    memset(S, 0, sizeof x->S);
    for (int w = 0, i = 1; w < 4; w++) {
        for (; i <= 1 << w; i++)
            for (int f = 0; f < NTUNE; f++) { const float *M = x->M + (size_t)f * MCAP + (end - (i + 1) * PAIR - x->m0); float *s = S + f * PAIR; for (int t = 0; t < PAIR; t++) s[t] += M[t]; }
        if (end - ((1L << w) + 1) * PAIR < 0) return 0;
        double mean = 0; found_t got = {-1e9f, -1e9f, 0, 0, 0};
        for (int k = 0; k < NTUNE * PAIR; k++) mean += S[k];
        mean /= NTUNE * PAIR;
        if (mean < 1e-20) return 0;
        memcpy(T, S, sizeof x->T);
        for (int k = 0; k < 3; k++) {
            int b = 0;
            for (int q = 1; q < NTUNE * PAIR; q++) if (T[q] > T[b]) b = q;
            int f = b / PAIR, t = b % PAIR; float q = (float)((T[b] / mean - 1) * sqrt(6.0 * (1 << w)));
            if (q < Q_MIN[w] - (k ? 1.5f : 0)) break;
            for (int a = f - 2; a <= f + 2; a++) if (a >= 0 && a < NTUNE) for (int c = t - 12; c <= t + 12; c++) T[a * PAIR + (c + PAIR) % PAIR] = 0;
            double fr = f * 10.0 - 150.0;
            if (f > 0 && f < NTUNE - 1) { double u = S[b - PAIR], v = S[b], z = S[b + PAIR], d = (u - z) / (2 * (u - 2 * v + z) - 1e-9); fr += 10 * (d < -.5 ? -.5 : d > .5 ? .5 : d); }
            found_t r = check(x, (end - ((1L << w) + 1) * PAIR + t) * DEC, fr, w);
            if (r.tot > got.tot) got = r;
        }
        for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2)     /* three carriers and a symbol away, two of three pilots fit */
            if (got.l > .5f * LLR_MIN && fabs(got.fo + 83.3 * a) < 160) {
                found_t r = check(x, (long)got.t0 + NSYM * b, got.fo + 83.33 * a, w);
                if (r.tot > got.tot + 1) got = r;
            }
        if (got.l > LLR_MIN && (got.l < P_SURE || got.l < 4 * (2 << w)) && foreign(x, got.t0, (2 << w) * FRAME)) got.l = 0;
        if (got.l > LLR_MIN && got.l - got.un > P_NET) { h->t0 = got.t0; h->fo = got.fo; h->l = got.l; h->n = 2 << w; return 1; }
    }
    return 0;
}

/* Correlates TFRAME more starts. */
static void correlate(rx_t *x) {
    cpx t[SFFT], F[SFFT], G[SFFT], c[SFFT]; long p = x->corr;
    if (p + TFRAME - x->m0 > MCAP - 16) {                    /* make room: keep what the longest window needs */
        long keep = p - 10 * PAIR, d = keep - x->m0;
        for (int f = 0; f < NTUNE; f++) {
            float *M = x->M + (size_t)f * MCAP, *B = x->B + (size_t)f * MCAP;
            memmove(M, M + d, sizeof(float) * (size_t)(MCAP - d)); memset(M + MCAP - d, 0, sizeof(float) * (size_t)d);
            memmove(B, B + d, sizeof(float) * (size_t)(MCAP - d)); memset(B + MCAP - d, 0, sizeof(float) * (size_t)d);
        }
        x->m0 = keep;
    }
    memset(t, 0, sizeof t); memcpy(t, x->b + (p - x->b0), sizeof(cpx) * (TFRAME + TBODY));
    fft_fwd(&x->fs, t, F);
    for (int f = 0; f < NTUNE; f++) for (int k = 0; k < 9; k++) {
        const cpx *H = x->HT + (size_t)(f * 9 + k) * SFFT;
        for (int i = 0; i < SFFT; i++) G[i] = cmul(F[i], H[i]);
        fft_inv(&x->fs, G, c);
        float *o = (k < 6 ? x->M : x->B) + (size_t)f * MCAP + (p - TCP - (k < 6 ? k : k - 6) * TSYM - x->m0);
        for (int i = 0; i < TFRAME; i++) o[i] += pw(c[i]);
    }
    x->corr += TFRAME;
}

/* ------------------------------------------------------------------ follow */
static void follow_from(nora2_t *m, const hit_t *h, double now) {
    rx_t *x = m->rx;
    double a = h->t0; int k = (int)ceil((now - a) / FRAME);
    if (h->n > 1) {
        if (k > LEARN) a += 2.0 * FRAME * ((k - LEARN) / 2);
        while (a - 2 * FRAME > x->base + 100 && a - 2 * FRAME > x->dead && (now - a) / FRAME < LEARN) a -= 2 * FRAME;
    }
    if (h->n == 1 || x->silent > FS * 3 / 2) { dec_reset(m); x->call[0] = x->grid[0] = 0; memset(x->acc, 0, sizeof x->acc); }
    x->on = 1; x->frame = 0; x->t = x->ref = a; x->fo = h->fo; x->ph = 0; x->learn = now; x->from_start = h->n == 1;
    memset(x->have, 0, sizeof x->have); memset(x->sm, 0, sizeof x->sm); memset(x->so, 0, sizeof x->so); memset(x->sd, 0, sizeof x->sd);
    path_reset(x->pa); x->since = 99;
    x->q = 0; x->lev = -1; x->mode = 0; x->bad = h->n > 1 ? PROBE : 0; x->e2 = 0; x->soft = h->l / h->n;
    for (int i = 0; i < 3; i++) x->ends[i] = -99;
}

/* The SNR between the steps of SNRS: top of the parabola through the best score and its neighbours. Shown to the user, nothing else hangs on it. */
static float level(const float *sm) {
    double p[6]; int b = 0;
    for (int i = 0; i < 6; i++) { p[i] = sm[4 * i]; for (int k = 1; k < 4; k++) if (sm[4 * i + k] > p[i]) p[i] = sm[4 * i + k]; if (p[i] > p[b]) b = i; }
    int c = b < 1 ? 1 : b > 4 ? 4 : b;
    double x0 = SNRS[c - 1], x1 = SNRS[c], x2 = SNRS[c + 1], u = (p[c] - p[c - 1]) / (x1 - x0), v = (p[c + 1] - p[c]) / (x2 - x1), q = (v - u) / (x2 - x0);
    if (q > -1e-6) return (float)SNRS[b];
    double t = (x0 + x1) / 2 - u / (2 * q), lo = b ? SNRS[b - 1] : SNRS[0] - 4, hi = b < 5 ? SNRS[b + 1] : SNRS[5];
    return (float)(t < lo ? lo : t > hi ? hi : t);
}

static void equalize(const rx_t *x, const est_t *e, const cpx *v, cpx *Z, float *csi) {
    int m = x->mode; float a2 = x->lev / (1 + e->n0[m]);
    if (a2 < 1e-12f) a2 = 1e-12f;
    cpx Hl[NCELL]; float nl[NCELL], b = (14 - level(x->sm)) / 4;     /* a strong signal needs the last pilots only */
    b = b <= 0 ? 0 : (b > 1 ? 1 : b) * path_read(x->pa, x, Hl, nl);
    for (int d = 0; d < NCELL; d++) {
        cpx H = cdot(e->A + ((size_t)m * NCELL + d) * e->n, v, e->n); float nz = a2 * (e->n0[m] + e->ev[m * NCELL + d]);
        if (b > 0) { cpx t = {Hl[d].re - H.re, Hl[d].im - H.im}; H.re += b * t.re; H.im += b * t.im; nz = (1 - b) * nz + b * nl[d] + b * (1 - b) * pw(t); }
        float p = pw(H), r = p / nz;
        Z[d] = cmulc(x->Y[3][d], H); Z[d].re /= p + nz; Z[d].im /= p + nz;
        csi[d] = log10f(r < 1e-2f ? 1e-2f : r > 1e4f ? 1e4f : r);
    }
}

static void unpack_word(rx_t *x) {                             /* Viterbi, tail-biting: twice around, the middle is kept */
    enum { K = ID_K, R = 3 * ID_K };
    uint8_t (*from)[64] = x->from; float s[64] = {0}, n[64]; int8_t bits[K]; float fit = 0, all = 0;
    for (int i = 0; i < R; i++) {
        float a = x->acc[2 * (i % K)], b = x->acc[2 * (i % K) + 1];
        for (int t = 0; t < 64; t++) {
            float best = -1e30f; int bp = 0;
            for (int h = 0; h < 2; h++) {
                int p = (t >> 1) | (h << 5), reg = (p << 1) | (t & 1);
                float q = s[p] + (parity(reg & 0133) ? -a : a) + (parity(reg & 0171) ? -b : b);
                if (q > best) { best = q; bp = p; }
            }
            n[t] = best; from[i][t] = (uint8_t)bp;
        }
        memcpy(s, n, sizeof s);
    }
    int st = 0;
    for (int t = 1; t < 64; t++) if (s[t] > s[st]) st = t;
    for (int i = R - 1; i >= K; i--) { if (i < 2 * K) bits[i - K] = (int8_t)(st & 1); st = from[i][st]; }
    int state = 0, r;
    for (int i = K - 6; i < K; i++) state = ((state << 1) | bits[i]) & 63;
    for (int i = 0; i < K; i++) {
        int reg = (state << 1) | bits[i]; float a = x->acc[2 * i], b = x->acc[2 * i + 1];
        fit += (parity(reg & 0133) ? -a : a) + (parity(reg & 0171) ? -b : b); all += fabsf(a) + fabsf(b); state = reg & 63;
    }
    if (fit < 0.6f * all) return;
    r = id_crc(bits, ID_INFO);
    for (int i = 0; i < ID_CRC; i++) if (bits[ID_INFO + i] != ((r >> (ID_CRC - 1 - i)) & 1)) return;
    long c = 0; int g = 0;
    for (int i = 0; i < 28; i++) c = (c << 1) | bits[i];
    for (int i = 0; i < 15; i++) g = (g << 1) | bits[28 + i];
    if (c >= 37L * 36 * 10 * 27 * 27 * 27) return;
    unpack_call(c, x->call); unpack_grid(g, x->grid);
}

/* One frame. Returns the speech samples written, -1 when it needs more audio. The voice is that of the frame before. */
static int follow(nora2_t *m, float *out) {
    rx_t *x = m->rx; int nout = 0, par = x->frame & 1; long i0 = lround(x->t) + NCP - 4;
    if (i0 + 2 * NSYM + NFFT > x->n) return -1;
    if (i0 < x->base) { x->on = 0; return 0; }
    memmove(x->L[0], x->L[1], sizeof x->L[0] * 4); memmove(x->Y[0], x->Y[1], sizeof x->Y[0] * 4);
    for (int i = 0; i < 4; i++) { x->have[i] = x->have[i + 1]; x->kind[i] = x->kind[i + 1]; x->pt[i] = x->pt[i + 1]; x->pf[i] = x->pf[i + 1]; }
    cpx *Y = x->Y[4]; float p = 0;
    for (int s = 0; s < NF; s++) { long i = i0 + s * NSYM; demod(x, i, x->fo, -wrap(x->ph + PI2 * x->fo * (double)(i - (long)x->ref) / FS, PI2), Y + s * NC); }
    for (int i = 0; i < NCELL; i++) p += pw(Y[i]) / NCELL;
    x->lev = x->lev < 0 ? p : .8f * x->lev + .2f * p;
    for (int i = 0; i < NPIL; i++) { int c = x->ps[i] * NC + x->pc[i]; x->L[4][i] = cmulc(Y[c], PILOT[par][c]); }
    x->have[4] = 1; x->pt[4] = x->t; x->pf[4] = x->fo;

    /* voice, callsign or end of the over? the pilots both ways round after the frames before, and the two markers */
    int np = x->have[1] + x->have[2] + x->have[3], n = (np + 1) * NPIL, mo = x->mode; float hk[3];
    const est_t *e = &x->est[0][np];
    float a2 = x->lev / (1 + e->n0[mo]); if (a2 < 1e-12f) a2 = 1e-12f;
    for (int k = 0; k < 3; k++) {
        cpx v[45]; memcpy(v, x->L[4 - np], sizeof(cpx) * n);
        if (k) for (int i = 0; i < NPIL; i++) if (x->ps[i] != 1) { v[n - NPIL + i].re *= -1; v[n - NPIL + i].im *= -1; }
        float h = -quad(e->Ri + (size_t)mo * n * n, v, n) / a2;
        for (int i = 0; i < 24; i++) {
            int d = ID_MARK[i]; cpx H = cdot(e->A + ((size_t)mo * NCELL + d) * n, v, n); float nz = a2 * (e->n0[mo] + e->ev[mo * NCELL + d]);
            if (k == VOICE) { nz += pw(H); h -= pw(Y[d]) / nz + logf(nz); }
            else { cpx t = cmul(H, ID_MARKS[k - 1][i]); t.re = Y[d].re - t.re; t.im = Y[d].im - t.im; h -= pw(t) / nz + logf(nz); }
        }
        hk[k] = h - (k ? 9.0f : 0);                              /* callsign frames are the exception */
    }
    int kd = hk[1] > hk[0] ? 1 : 0; if (hk[2] > hk[kd]) kd = 2;
    x->kind[4] = kd;
    memmove(x->ends, x->ends + 1, sizeof(float) * 2); x->ends[2] = hk[2] + 9 - (hk[0] > hk[1] + 9 ? hk[0] : hk[1] + 9);
    if (kd) for (int i = 0; i < NPIL; i++) if (x->ps[i] != 1) { x->L[4][i].re *= -1; x->L[4][i].im *= -1; }

    path_push(x->pa, x->L[4], x->Y[4], x->t, x->fo, x->ph);

    if (x->have[3]) {
        const cpx *v = NULL; int past = x->have[0] + x->have[1] + x->have[2]; double t_out = x->pt[3];
        e = &x->est[1][past]; v = x->L[3 - past];
        if (past == 3) {                                         /* running scores of strength, fading speed, tuning and timing */
            float s[NMODE], top = -1e30f; cpx w[45];
            for (int k = 0; k < NMODE; k++) { float a = x->lev / (1 + e->n0[k]); if (a < 1e-12f) a = 1e-12f; s[k] = -quad(e->Ri + (size_t)k * 2025, v, 45) / a - e->ld[k] - 45 * logf(a); if (s[k] > top) top = s[k]; }
            mo = 0;
            for (int k = 0; k < NMODE; k++) { x->sm[k] = KEEP * x->sm[k] + s[k] - top; if (x->sm[k] > x->sm[mo]) mo = k; }
            x->mode = mo; float a = x->lev / (1 + e->n0[mo]), en = 0; if (a < 1e-12f) a = 1e-12f;
            const cpx *Ri = e->Ri + (size_t)mo * 2025;
            for (int r = 0; r < 20; r++) {
                int f = r < 7; float *score = f ? x->so : x->sd; int k = f ? r : r - 7;
                for (int i = 0; i < 45; i++) w[i] = cmul(v[i], f ? cis(-PI2 * (-1.5 + .5 * k) * (x->ps[i % NPIL] + NF * (i / NPIL)) * NSYM / FS) : cis(PI2 * (-24 + 4 * k) * x->pc[i % NPIL] * DF / FS));
                s[k] = -quad(Ri, w, 45) / a;
                if (r == 6 || r == 19) { int c = f ? 7 : 13; top = -1e30f; for (int i = 0; i < c; i++) if (s[i] > top) top = s[i]; for (int i = 0; i < c; i++) score[i] = KEEP * score[i] + s[i] - top; }
            }
            for (int i = 0; i < 45; i++) en += pw(v[i]);
            x->q = .8f * x->q + .2f * (en / x->lev + 45 * logf(x->lev) - quad(Ri, v, 45) / a - e->ld[mo] - 45 * logf(a));
        }
        /* its samples and the next frame's are in: speak, unless this is still the past */
        if (x->t + FRAME > x->learn + 60 && !(x->from_start && x->frame == 1)) {
            cpx Z[NCELL]; float csi[NCELL], sy[2 * NV], cs[NV];
            if (level(x->sm) < 14 && path_kind(x->pa, x, x->kind[3])) {
                x->kind[3] = !x->kind[3];
                for (int i = 0; i < NPIL; i++) if (x->ps[i] != 1) { x->L[3][i].re *= -1; x->L[3][i].im *= -1; }
            }
            equalize(x, e, v, Z, csi);
            if (x->kind[3]) {
                const uint8_t *pm = ID_PERM[(x->frame - 1) & 1];
                for (int i = 0; i < 54; i++) {
                    float g = powf(10, csi[ID_DATA[i]]); g = 1 + (g > 10 ? 10 : g);
                    x->acc[pm[2 * i]] += Z[ID_DATA[i]].re * g; x->acc[pm[2 * i + 1]] += Z[ID_DATA[i]].im * g;
                }
                if (!x->call[0]) unpack_word(x);
            }
            /* Callsign frames in a row, three voice frames between them: a pause that goes on. The end of the voice frame before is
             * said again then. Left open, the decoder comes back too loud, a soft click twice a second. The first one is left open:
             * what came before it may be the end of a word. */
            int rest = x->kind[3] == 1 && x->since > 0 && x->since <= 3;
            for (int j = 0; j < ND; j++) {
                for (int i = 0; i < NV; i++) { int c = CELL[j * NV + i], k = x->kind[3]; sy[2 * i] = k ? 0 : Z[c].re; sy[2 * i + 1] = k ? 0 : Z[c].im; cs[i] = k ? -2 : csi[c]; }
                if (!x->kind[3]) { memcpy(x->fy[j], sy, sizeof sy); memcpy(x->fc[j], cs, sizeof cs); }
                else if (rest) { memcpy(sy, x->fy[3 - (j & 1)], sizeof sy); memcpy(cs, x->fc[3 - (j & 1)], sizeof cs); }
                nout += nora2_decode_frame(m, sy, cs, out + nout);
            }
            x->stat.sync = 1; x->stat.freq_offset = (float)x->fo; x->stat.snr_db = level(x->sm) - 5.71f;       /* per carrier -> in 3 kHz */
            x->since = x->kind[3] ? 0 : x->since + 1;
            x->silent = 0;
            x->e2 = (x->e2 > 0 ? x->e2 : 0) + x->ends[1];
            x->bad = x->q < 1.5f || (x->q < STAY && foreign(x, t_out - 3 * FRAME, 4 * FRAME)) ? x->bad + 1 : x->bad > 2 ? x->bad - 2 : 0;
            if (x->e2 > OVER_AT || x->bad >= WAIT_LOST) { x->on = 0; x->dead = x->t + 2 * FRAME + 90; return nout; }
        }
        if (past == 3 && x->q > 4) {
            float top = -1e30f; double sw = 0, sx = 0;
            for (int i = 0; i < 7; i++) if (x->so[i] > top) top = x->so[i];
            for (int i = 0; i < 7; i++) { double w = exp(x->so[i] - top); sw += w; sx += w * (-1.5 + .5 * i); }
            double d = .15 * sx / sw; d = d < -.1 ? -.1 : d > .1 ? .1 : d;
            if (fabs(d) > .01) { x->ph -= PI2 * d * (double)(lround(x->t) + FRAME - (long)x->ref) / FS; x->fo += d; }
            top = -1e30f; int late = 0;
            for (int i = 0; i < 13; i++) if (x->sd[i] > top) top = x->sd[i];
            for (int i = 0; i < 13; i++) if (x->sd[i] > top - 2) late = i;
            double z = .1 * (-24 + 4 * late - 7); z = z < -1 ? -1 : z > 1 ? 1 : z;
            long old = lround(x->t); x->t += z; int k = (int)(lround(x->t) - old);
            if (k) {                                             /* what is kept moves along, carrier by carrier */
                cpx w[NC];
                for (int c = 0; c < NC; c++) w[c] = cis(PI2 * k * (K0 + c) / NFFT);
                for (int f = 0; f < LP; f++) for (int i = 0; i < NPIL; i++) x->pa->L[f][i] = cmul(x->pa->L[f][i], w[x->pc[i]]);
                for (int f = 0; f < 5; f++) { for (int i = 0; i < NPIL; i++) x->L[f][i] = cmul(x->L[f][i], w[x->pc[i]]); for (int i = 0; i < NCELL; i++) x->Y[f][i] = cmul(x->Y[f][i], w[i % NC]); }
            }
        }
    }
    x->t += FRAME; x->frame++;
    return nout;
}

/* A find while following: another start or tuning, and better evidence for it? */
static int elsewhere(const rx_t *x, const hit_t *h) {
    if (!x->have[4]) return 0;
    if (h->n == 1 && x->bad < 3 && h->l < (x->from_start && x->frame <= 8 ? x->soft : S_OTHER)) return 0;
    double d = h->t0 - x->pt[4] + ((x->frame - 1) & 1 ? FRAME : 0); d = wrap(d + FRAME, 2 * FRAME) - FRAME;
    return (fabs(d) > 40 || fabs(h->fo - x->fo) > 3) && h->l / h->n > (x->q > 0 ? x->q : 0) + 1 && h->t0 > x->pt[4] - 24 * FRAME;
}

/* Everything that can be done with the audio so far. */
static int rx_work(nora2_t *m, float *out) {
    rx_t *x = m->rx; int nout = 0;
    while (x->nb2 >= x->corr - x->b0 + TFRAME + TBODY && x->n >= (x->corr + TFRAME + TBODY) * DEC) {
        hit_t h; int got;
        correlate(x);
        got = x->corr > 4 * TFRAME && find_start(x, x->corr - TCP - 2 * TSYM - 33, &h);
        if (!got && (!x->on || x->bad || (x->corr / TFRAME) % 4 == 0)) got = x->corr > 3 * PAIR / 2 + TFRAME && find_pairs(x, x->corr - TCP - 5 * TSYM, &h);
        if (got && h.t0 >= x->dead - FRAME && (!x->on || elsewhere(x, &h))) follow_from(m, &h, (double)x->n);
    }
    while (x->on) { int k = follow(m, out + nout); if (k < 0) break; nout += k; }
    if (!x->on && x->stat.sync) x->stat.sync = 0;
    return nout;
}

int nora2_rx(nora2_t *m, const float *in, int n, float *out) {
    rx_t *x = m->rx; int nout = 0;
    for (int i = 0; i < n; i++) {
        if (x->n - x->base == CAP) {                             /* keep the last 30 frames */
            long d = (CAP - 30 * FRAME) / DEC * DEC, k = d / DEC;
            memmove(x->ya, x->ya + d, sizeof(cpx) * (size_t)(CAP - d)); memmove(x->yb, x->yb + d, sizeof(cpx) * (size_t)(CAP - d)); x->base += d;
            memmove(x->b, x->b + k, sizeof(cpx) * (size_t)(x->nb2 - k)); x->b0 += k; x->nb2 -= k;
        }
        memmove(x->raw, x->raw + 1, sizeof(float) * 2 * H1); x->raw[2 * H1] = notch(&x->notch, in[i]);
        float re = 0, im = 0;
        for (int k = 0; k <= 2 * H1; k++) { re += x->raw[k] * x->f1[2 * H1 - k].re; im += x->raw[k] * x->f1[2 * H1 - k].im; }
        long p = x->n - x->base;
        x->ya[p].re = re; x->ya[p].im = im; x->yb[p].re = x->yb[p].im = 0;
        x->n++;
        if (p >= 2 * H2) {                                       /* both filters, centred H2 samples back */
            long c = p - H2, ab = x->base + c; cpx s = {0, 0};
            for (int k = 0; k <= 2 * H2; k++) { cpx q = cmul(x->ya[p - k], x->f2[k]); s.re += q.re; s.im += q.im; }
            x->yb[c] = s;
            if (ab % DEC == 0) {
                s.re = s.im = 0;
                for (int k = 0; k <= 2 * H2; k++) { cpx q = cmul(x->ya[p - k], x->f3[k]); s.re += q.re; s.im += q.im; }
                while (x->b0 + x->nb2 < ab / DEC) { x->b[x->nb2].re = x->b[x->nb2].im = 0; x->nb2++; }
                x->b[x->nb2++] = cmul(s, cis(-PI2 * wrap(1500.0 * (double)ab / FS, 1.0)));
            }
        }
        if (x->silent < 1 << 20) x->silent++;
        x->blk += in[i] * in[i];
        if (x->n % 240 == 0) {                                   /* 50 dB up within 30 ms: a radio back from transmitting */
            if (x->was < 1e-5f * x->blk) x->fresh = x->n - 240;
            x->was = x->blk; x->blk = 0;
        }
        if (x->n % 240 == 0) nout += rx_work(m, out + nout);
    }
    return nout;
}

void nora2_rx_status(const nora2_t *m, nora2_status_t *s) {
    const rx_t *x = m->rx;
    *s = x->stat; memcpy(s->callsign, x->call, sizeof s->callsign); memcpy(s->grid, x->grid, sizeof s->grid);
}
