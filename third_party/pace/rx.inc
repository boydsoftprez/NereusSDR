/* One over, frame by frame: tuning, timing, strength, fading speed, path, equalizer. Part of pace.c. */
#define FR 60
#define NP 60
#define K4 4
#define OS 4
#define TS_ .002
#define FT .12
#define C0 2
#define BACK 15
#define WIN 17
#define GQ 8                        /* symbols around the frame that the equalizer sees */
#define LM 7
#define NTAP 11
#define NDEL 7                      /* delay patterns */
#define GRP 255                     /* groups of 4 symbols in the window */
#define NROW 76
#define FIRST 10
#define WATCH 50
#define LOST 60
#define RING 64
#define MAXB 200
static const int MT[4] = {3, 6, 15, 28}; static const double SPREAD[4] = {.1, .5, 1.5, 3};
static const double *vt(int c, int m) { return c == 0 ? VT0[m] : c == 1 ? VT1[m] : c == 2 ? VT2[m] : VT3[m]; }
static const double *vk(int c, int k) { return c == 0 ? VK0[k] : c == 1 ? VK1[k] : c == 2 ? VK2[k] : VK3[k]; }

#define OWN .022
#define SEEN 16
typedef struct {
    const front *y; int chirps, seen, p0; double f0, at, off, f, dr; long k;
    double F[RING], PH[RING], TM[RING];                                        /* by frame number + C0 */
    int cl, gone, jumps, fresh, timed, arrived, proved, over; long since, until, JK[16]; int njk; double LL[4], sure, pt, n0, S, snr, meter, mn, ms, wn, ws, G[49];
    int nb; cd B[MAXB][3]; double Tb[MAXB], Nb[MAXB];                           /* known blocks at three arrivals, for the tuning */
    int npb; cd PB[40][4]; double tpb[40];
    int nhb; cd HB[80][4]; double thb[80];
    int nsh; double SH[50][5]; int nsl; double SL[100];
    int nr; double Ra[8][56], Rq[8][56];
    int nel; long elk[16]; double ela[16];
    int nstep; double step;                                                    /* a small step of the timing at the last looks, and at how many in a row */
    long moved_k; double moved_f;                                              /* a place where the signal may have gone: when seen, its tuning */
    int nq, quiet; cd qb[SEEN][6]; double qe[SEEN][6], qs[SEEN][4];                /* is it still there? the last SEEN frames */
    int turning, other; double turn, others;                                   /* the wrong turn (tuning) seen at the last look, if any */
    cd m[RING][FR]; double v[RING][FR]; long mk[RING];                          /* the symbols as heard, their doubt; whose they are */
    float bank[33][2][65];                                                     /* matched filter with the over's tuning in it */
} over;

typedef struct {                    /* room to work in */
    double Jr[28][GRP], Ji[28][GRP], br[NDEL][GRP], bi[NDEL][GRP];
    double *Lr[4], *Li[4], *Vr, *Vi; cd y[4][NDEL * 28];                       /* Cholesky factors for the four fading speeds, one inverse */
    cd g[NTAP][NROW], win[WIN * FR], mean[WIN * FR]; double var[WIN * FR];
    cd ga[601][3]; double q[601];
} work;

static int work_open(work *w) {
    w->Vr = malloc(sizeof(double) * 196 * 196); w->Vi = malloc(sizeof(double) * 196 * 196); int ok = w->Vr && w->Vi;
    for (int c = 0; c < 4; c++) { size_t n = (size_t)(NDEL * MT[c]); w->Lr[c] = calloc(n * n, sizeof(double)); w->Li[c] = calloc(n * n, sizeof(double)); ok = ok && w->Lr[c] && w->Li[c]; }
    return ok;
}
static void work_close(work *w) { free(w->Vr); free(w->Vi); for (int c = 0; c < 4; c++) { free(w->Lr[c]); free(w->Li[c]); } }

/* Symbols number i0, i0 + 1, ... with the timing off, the tuning f above the chirp's, the phase ph at symbol 0. */
static void sym(const over *o, double i0, int n, double off, double f, double ph, cd *z) {
    const front *y = o->y; double da = 2 * M_PI * f * TS_; cd r = cis(-(da * (i0 + off) + ph)), s = cis(-da), t0 = c_(1, 0), step = cis(-2 * M_PI * o->f0 * 4 / 2000); double last = -1e18; float tr[65], ti[65];
    for (int i = 0; i < n; i++) {
        double t = (o->at + (i0 + i) + off) * OS, a = floor(t); int p = (int)rint((t - a) * 32); long lo = (long)a - 32 - y->base; const float *yr, *yi; float q[4];
        if (lo >= 0 && lo + 65 <= CAP) { yr = y->yr + lo; yi = y->yi + lo; }
        else { for (int j = 0; j < 65; j++) { int in = lo + j >= 0 && lo + j < CAP; tr[j] = in ? y->yr[lo + j] : 0; ti[j] = in ? y->yi[lo + j] : 0; } yr = tr; yi = ti; }
        four(yr, yi, o->bank[p][0], o->bank[p][1], 65, q);
        t0 = a == last + 4 ? mul(t0, step) : cis(-2 * M_PI * fmod(o->f0 * a / 2000, 1.)); last = a;
        z[i] = mul(mul(c_(q[0] - q[1], q[2] + q[3]), t0), r); r = mul(r, s);
    }
}
static int place(const over *o, long k) { return PLACES[imod(k + o->p0, 6)]; }
static int there(const over *o, double i) { return (o->at + i) * OS >= 8; }     /* nothing was heard before the recording began */
static int over_ready(const over *o) { return (o->at + (double)(o->k + 1 + 2 + C0) * FR + 12) * OS < (double)o->y->n; }
static cd pilots(const cd *z) { cd s = c_(0, 0); for (int j = 0; j < 4; j++) s = add(s, cmul(c_(PIL[j][0], PIL[j][1]), z[j])); return s; }
/* the known block of frame k at arrivals l0, l0 + 1, ... */
static void known(const over *o, long k, double l0, int n, double f, cd *b) { cd z[24]; sym(o, (double)((k + C0) * FR + place(o, k)) + l0, n + 3, o->off, f, 0, z); for (int l = 0; l < n; l++) b[l] = pilots(z + l); }

static void put_b(over *o, const cd *b, double t, double n) { if (o->nb == MAXB) { memmove(o->B[0], o->B[1], sizeof o->B[0] * (MAXB - 1)); memmove(o->Tb, o->Tb + 1, sizeof(double) * (MAXB - 1)); memmove(o->Nb, o->Nb + 1, sizeof(double) * (MAXB - 1)); o->nb--; } memcpy(o->B[o->nb], b, sizeof(cd) * 3); o->Tb[o->nb] = t; o->Nb[o->nb++] = n; }
static void block(over *o, long k) { double i = (double)((k + C0) * FR + place(o, k)); cd b[3]; if (!there(o, i)) return; known(o, k, 0, 3, 0, b); put_b(o, b, (i + 1.5) * TS_, 4); }
static void start_blocks(over *o, double off) {      /* the chirps in twelve pieces */
    cd z[13]; for (int a = 0; a < 2 * NP; a += 10) { cd b[3]; sym(o, a, 12, off, 0, 0, z); for (int l = 0; l < 3; l++) { b[l] = c_(0, 0); for (int j = 0; j < 10; j++) b[l] = add(b[l], cmul(c_(CHIRP[a + j][0], CHIRP[a + j][1]), z[j + l])); } put_b(o, b, (a + 4.5) * TS_, 10); }
}

static void over_open(over *o, const front *y, double at, double tune, double share, int chirps, int seen, int p0) {
    memset(o, 0, sizeof *o); o->y = y; o->chirps = o->proved = chirps; o->seen = seen; o->p0 = p0; o->f0 = tune; o->at = at / OS; o->k = -1; o->moved_k = -1000; o->cl = 1; o->sure = 99; o->since = o->until = -99;
    for (int p = 0; p < 33; p++) for (int j = 0; j < 65; j++) { cd z = cis(-2 * M_PI * tune * (j - 32) / 2000); o->bank[p][0][j] = (float)(PULSE[p][64 - j] * z.re); o->bank[p][1][j] = (float)(PULSE[p][64 - j] * z.im); }
    for (int i = 0; i < RING; i++) o->mk[i] = -1000;
    int n = chirps ? 2 * NP : (seen + C0) * FR, m = 0; double s = 0; cd z[60];
    for (int i = 0; i < n; i += 60) { sym(o, i, 60, 0, 0, 0, z); for (int j = 0; j < 60; j++) if (there(o, i + j)) { s += pw(z[j]); m++; } }
    o->pt = m ? s / m : 1e-12; double r = clip(share / (1 - share), .03, 300); o->n0 = o->pt / (1 + r); o->S = o->pt - o->n0;
    if (chirps) { o->since = 0; o->until = WATCH; for (int k = 0; k < C0; k++) { o->mk[k] = k - C0; for (int j = 0; j < FR; j++) { o->m[k][j] = c_(CHIRP[k * FR + j][0], CHIRP[k * FR + j][1]); o->v[k][j] = 0; } } }
}

/* Frame k is worked out: its symbols, as sure as they are, serve as known ones for the tuning, in pieces of 15. */
static void learned(over *o, long k) {
    double j = (double)((k + C0) * FR); int n = 0; for (int q = 0; q < o->nb; q++) if (o->Tb[q] < j * TS_ || o->Tb[q] >= (j + FR) * TS_) { memmove(o->B[n], o->B[q], sizeof o->B[0]); o->Tb[n] = o->Tb[q]; o->Nb[n++] = o->Nb[q]; }
    o->nb = n; cd z[62]; const cd *m = o->m[(k + C0) % RING]; sym(o, j, 62, o->off, 0, 0, z);
    for (int a = 0; a < FR; a += 15) { cd b[3] = {{0, 0}, {0, 0}, {0, 0}}; double p = 0; for (int i = a; i < a + 15; i++) { p += pw(m[i]); for (int l = 0; l < 3; l++) b[l] = add(b[l], cmul(m[i], z[i + l])); } put_b(o, b, (j + a + 7) * TS_, p); }
    if (o->nb > 80) { int d = o->nb - 80; memmove(o->B[0], o->B[d], sizeof o->B[0] * 80); memmove(o->Tb, o->Tb + d, sizeof(double) * 80); memmove(o->Nb, o->Nb + d, sizeof(double) * 80); o->nb = 80; }
}

/* How clearly known blocks stand out of the noise, in sigmas, for ng tunings g0, g0 + dg, ... beside the present one. Returns the pieces in time. */
static int stands(const over *o, const double *t, const cd (*b)[4], int n, double g0, double dg, int ng, double *v) {
    double tm = -1e18; int seg[80], top = 0, parts = 0; for (int i = 0; i < n; i++) tm = dmax(tm, t[i]);
    for (int i = 0; i < n; i++) { seg[i] = (int)((tm - t[i]) / .45); if (seg[i] > top) top = seg[i]; }
    for (int g = 0; g < ng; g++) v[g] = 0;
    for (int a = 0; a <= top; a++) {
        cd s[150][4]; int u = 0; memset(s, 0, sizeof(cd) * 4 * (size_t)ng);
        for (int i = 0; i < n; i++) if (seg[i] == a) { u++; cd c = cis(-2 * M_PI * (o->f + g0) * t[i]), d = cis(-2 * M_PI * dg * t[i]); for (int g = 0; g < ng; g++) { for (int l = 0; l < 4; l++) s[g][l] = add(s[g][l], mul(c, b[i][l])); c = mul(c, d); } }
        if (u) { parts++; for (int g = 0; g < ng; g++) v[g] += (pw(s[g][0]) + pw(s[g][1]) + pw(s[g][2]) + pw(s[g][3])) / (K4 * u) / o->n0; }
    }
    double m = 4. * parts; for (int g = 0; g < ng; g++) v[g] = (v[g] - m) / sqrt(m);
    return parts;
}

static double present(over *o, long k) {
    double i = (double)((k + 1 + C0) * FR + place(o, k + 1)), v; if (!there(o, i)) return 99;
    if (o->npb == 40) { memmove(o->PB[0], o->PB[1], sizeof o->PB[0] * 39); memmove(o->tpb, o->tpb + 1, sizeof(double) * 39); o->npb--; }
    known(o, k + 1, -1, 4, 0, o->PB[o->npb]); o->tpb[o->npb++] = (i + 1.5) * TS_; int n = o->npb < 13 ? o->npb : 13; stands(o, o->tpb + o->npb - n, (const cd (*)[4])(o->PB + o->npb - n), n, 0, 0, 1, &v); return v;
}

/* The signal may be there again after a fade: look 3 Hz and 3 symbols around. */
static int back(over *o, long k) {
    double best = 0, bg = 0, bo = 0, t[8], v[61], keep = o->off; cd b[8][4];
    for (int s = 0; s < 13; s++) {
        double d = -3 + .5 * s; int n = 0; o->off = keep + d;
        for (long q = k - 6 < 0 ? 0 : k - 6; q < k + 2; q++) if (there(o, (double)((q + C0) * FR))) { known(o, q, -1, 4, 0, b[n]); t[n++] = ((double)((q + C0) * FR + place(o, q)) + 1.5) * TS_; }
        o->off = keep; if (!n) return 0;
        stands(o, t, (const cd (*)[4])b, n, -3, .1, 61, v); for (int g = 0; g < 61; g++) { double x = -3 + .1 * g, w = v[g] - x * x / 4 - d * d / 4; if (w > best) { best = w; bg = x; bo = d; } }
    }
    if (best > 7) { o->f += bg; if (fabs(bo) >= 1) o->off += bo; return 1; }
    return 0;
}

static void jumped(over *o, long k, double df) { o->other = 0; o->f += df; o->arrived = 0; o->npb = 0; o->nsh = 0; o->nb = 0; for (long q = k - 5; q < k + 2; q++) block(o, q); o->since = k; o->until = k + WATCH; o->jumps++; o->JK[o->njk++ % 16] = k; }

/* 8.33 Hz beside the truth (one turn a frame) nearly everything looks right; only the changing places of the known symbols tell. */
static void mistuned(over *o, long k) {
    if (o->npb < 12 || k % 6 || o->jumps > 4) return;
    double v[145], here = -1e9; int j = 0; double top = -1e9; int parts = stands(o, o->tpb, (const cd (*)[4])o->PB, o->npb, -18, .25, 145, v);
    for (int g = 0; g < 145; g++) { double x = -18 + .25 * g, w; v[g] *= sqrt(parts * 4.); if (fabs(x) < 1.5) here = dmax(here, v[g]); w = fabs(x) > 3 ? v[g] : -99; if (w > top) { top = w; j = g; } }
    double g = -18 + .25 * j; int was = o->other; double w = o->others; o->other = v[j] > here + 6 && v[j] > 1.25 * here; o->others = o->f + g;
    if (was && o->other && fabs(o->others - w) < 1.6) jumped(o, k, g);
}

/* The same question asked rightly: how likely are the known symbols, in halves, with the tuning as it is, and one or two turns beside it? Says whether the tuning may be wrong at all. */
static int turned(over *o, long k) {
    double p = (double)((k + C0) * FR + place(o, k));
    if (there(o, p)) {
        cd z[60], y[7]; double e = 0, q = 0; sym(o, (double)((k + C0) * FR), 60, o->off, 0, 0, z); for (int i = 0; i < 60; i++) e += pw(z[i]) / 60;
        sym(o, p - 1, 7, o->off, 0, 0, y); for (int i = 0; i < 4; i++) q += pw(y[1 + i]) / 4;
        e = dmin(1, sqrt(2.5 * o->pt / dmax(e, q)));
        for (int h = 0; h < 2; h++) {
            if (o->nhb == 80) { memmove(o->HB[0], o->HB[1], sizeof o->HB[0] * 79); memmove(o->thb, o->thb + 1, sizeof(double) * 79); o->nhb--; }
            for (int l = 0; l < 4; l++) { cd s = c_(0, 0); for (int j = 2 * h; j < 2 * h + 2; j++) s = add(s, cmul(c_(PIL[j][0], PIL[j][1]), y[j + l])); o->HB[o->nhb][l] = times(s, e); }
            o->thb[o->nhb++] = (p + .5 + 2 * h) * TS_;
        }
    }
    int n = o->nhb; if (k % 6 || n < 16 || o->jumps > 6) return 1;
    cd b[80][4]; double a[80], s[80], v[39] = {0}, tn[39], C[80][80]; const double *t = o->thb;
    for (int i = 0; i < 39; i++) tn[i] = i < 15 ? -10 + .25 * i : i < 24 ? -1 + .25 * (i - 15) : 6.5 + .25 * (i - 24);
    for (int i = 0; i < n; i++) { cd c = cis(-2 * M_PI * o->f * t[i]); a[i] = 0; for (int l = 0; l < 4; l++) { b[i][l] = mul(o->HB[i][l], c); a[i] += pw(b[i][l]); } s[i] = a[i]; }
    double med = median(s, n); for (int i = 0; i < n; i++) { double q = sqrt(1 / dmax(1, a[i] / (4 * med))); for (int l = 0; l < 4; l++) b[i][l] = times(b[i][l], q); }
    for (int l = 0; l < 4; l++) {
        double P = 0; for (int i = 0; i < n; i++) P += pw(b[i][l]) / n;
        P = (P - 2 * o->pt) / 2; if (P < .03 * o->pt) continue;      /* this arrival's strength; everything else is noise to it */
        for (int i = 0; i < n; i++) for (int j = 0; j <= i; j++) {
            double x = M_PI * dmax(SPREAD[o->cl], .3) / 2 * (t[i] - t[j]), q = 4 * P * exp(-2 * x * x) + (i == j ? 2 * dmax(o->pt - P, .03 * o->pt) : 0);
            for (int m = 0; m < j; m++) q -= C[i][m] * C[j][m];
            C[i][j] = i == j ? sqrt(dmax(q, 1e-300)) : q / C[j][j];
        }
        for (int g = 0; g < 39; g++) { cd x[80]; for (int i = 0; i < n; i++) { cd q = mul(cis(-2 * M_PI * tn[g] * t[i]), b[i][l]); for (int m = 0; m < i; m++) { q.re -= C[i][m] * x[m].re; q.im -= C[i][m] * x[m].im; } x[i] = times(q, 1 / C[i][i]); v[g] -= pw(x[i]); } }
    }
    int j = 0; double near = -1e300; for (int g = 1; g < 39; g++) if ((g < 15 || g >= 24) && v[g] > v[j]) j = g;
    for (int g = 15; g < 24; g++) near = dmax(near, v[g]);
    double d = v[j] - near, w = o->turn; int was = o->turning; o->turning = d > 4.5 / 2; o->turn = o->f + tn[j];
    if (d > 4.5 || (was && o->turning && fabs(o->turn - w) < 1.6)) { o->turning = 0; jumped(o, k, tn[j]); return 0; }
    return d > -2;
}

/* After a return the place may be some symbols off: do the known symbols since then stand clearly higher at another place, 4 symbols around? */
static void settle(over *o, long k) {
    long k0 = o->since > k - 10 ? o->since : k - 10; int n = (int)(k - k0 + 1); if (n < 5 || imod(k - o->since, 2)) return;
    cd b[11][17]; double t[11], tm = 0, v[17] = {0}, w[17] = {0}; int seg[11], top = 0;
    for (int q = 0; q < n; q++) { cd x[9]; known(o, k0 + q, -4, 9, o->f, x); for (int l = 0; l < 9; l++) b[q][2 * l] = x[l]; known(o, k0 + q, -3.5, 8, o->f, x); for (int l = 0; l < 8; l++) b[q][2 * l + 1] = x[l]; t[q] = ((double)((k0 + q + C0) * FR + place(o, k0 + q)) + 1.5) * TS_; tm = q ? dmax(tm, t[q]) : t[q]; }
    for (int q = 0; q < n; q++) { seg[q] = (int)((tm - t[q]) / .45); if (seg[q] > top) top = seg[q]; for (int l = 0; l < 17; l++) w[l] += pw(b[q][l]); }
    for (int a = 0; a <= top; a++) { cd s[17]; int u = 0; memset(s, 0, sizeof s); for (int q = 0; q < n; q++) if (seg[q] == a) { u++; for (int l = 0; l < 17; l++) s[l] = add(s[l], b[q][l]); } if (u) for (int l = 0; l < 17; l++) v[l] += pw(s[l]) / (K4 * u) / o->n0; }
    double here = 0, hw = 0; int j = 0; for (int l = 0; l < 17; l++) { if (v[l] > v[j]) j = l; if (l >= 7 && l <= 10) { here = dmax(here, v[l]); hw = dmax(hw, w[l]); } }
    if (!(v[j] > here + 16 && v[j] > 1.4 * here)) return;
    double at = o->off + (j - 8) / 2.; int m = 0, twice = 0; for (int i = 0; i < o->nel; i++) if (k - o->elk[i] <= 12) { o->elk[m] = o->elk[i]; o->ela[m++] = o->ela[i]; }
    o->elk[m] = k; o->ela[m++] = at; o->nel = m; for (int i = 0; i < m; i++) twice |= k - o->elk[i] >= 4 && fabs(o->ela[i] - at) < 1.1;
    if (w[j] < hw || !twice) return;
    o->nel = 0; o->off += (j - 8) / 2.; o->arrived = 0; o->since = k + 1; o->nb = 0; for (long q = k - 1; q < k + 2; q++) block(o, q);
}

/* Some audio lost or added (a sound card, a slow computer) moves everything by a few ms at once: too little to be found as a new place, too much for the slow timing loop, and the equalizer does badly from then on.
   So every second frame: do the known symbols of the last 8 frames stand clearly higher up to REACH symbols away than where the equalizer expects them? The same step at LOOKS looks in a row, and the timing goes there. Larger ones are found as a new place by the search. */
enum { REACH = 5, LOOKS = 3 };
static void stepped(over *o, long k) {
    if (k < 12 || k % 2) return;
    enum { M = 4 * REACH + 1, N = 8, C = 2 * REACH }; int len = o->cl >= 2 ? 2 : 4, j = 0; cd s[4][M], x[2 * REACH + 1], b[N][M]; double v[M] = {0}, here = 0, e[N] = {0}, t[N]; memset(s, 0, sizeof s);      /* in fast fading only 2 frames at a time belong together */
    for (int q = 0; q < N; q++) for (int h = 0; h < 2; h++) { known(o, k - N + 1 + q, -REACH + .5 * h, 2 * REACH + 1 - h, o->f, x); for (int l = 0; l < 2 * REACH + 1 - h; l++) { b[q][2 * l + h] = x[l]; e[q] += pw(x[l]); } }
    memcpy(t, e, sizeof t); double med = median(t, N) + 1e-20;                 /* a crash of static must not speak for all: no frame counts for more than twice the middle one */
    for (int q = 0; q < N; q++) { double g = sqrt(1 / dmax(1, e[q] / (2 * med))); for (int l = 0; l < M; l++) s[q / len][l] = add(s[q / len][l], times(b[q][l], g)); }
    for (int l = 0; l < M; l++) { for (int g = 0; g < N / len; g++) v[l] += pw(s[g][l]) / (K4 * len) / o->pt; if (v[l] > v[j]) j = l; }
    for (int l = C; l <= C + 6; l++) here = dmax(here, v[l]);                  /* 0 to 3 symbols: what the equalizer can use */
    double d = (j - C) / 2.; int on = (j < C - 1 || j > C + 6) && v[j] > (len == 2 ? 11 : 8) && v[j] > 2 * here;
    o->nstep = !on ? 0 : o->nstep && fabs(o->step - d) < 1.1 ? o->nstep + 1 : 1;
    if (o->nstep >= LOOKS) {
        o->nstep = 0; o->nel = 0; o->off += d; o->arrived = 0; o->since = k + 1; o->until = k + WATCH; o->nb = 0; for (long q = k - 1; q < k + 2; q++) block(o, q);
        for (long q = k - N; q < k; q++) { o->TM[(q + C0) % RING] += d; o->mk[(q + C0) % RING] = -99; }      /* what was decided at the wrong place is forgotten */
    }
    o->step = d;
}

static void tuning(over *o, work *w, long k, double sig) {
    double now = (double)((k + C0) * FR) * TS_, n0 = o->n0 / sig, wide = o->cl ? dmax(SPREAD[o->cl], .1) : .05, tm = -1e18, per = dmin(.45 / wide, 9), g0 = k < FIRST ? -6 : -1; int ng = k < FIRST ? 601 : 101, seg[MAXB], top = 0;
    for (int i = 0; i < o->nb; i++) if (o->Tb[i] > now - 10 * FT) tm = dmax(tm, o->Tb[i]);
    if (tm < -1e17) return;
    for (int i = 0; i < o->nb; i++) { seg[i] = o->Tb[i] > now - 10 * FT ? (int)((tm - o->Tb[i]) / per) : -1; if (seg[i] > top) top = seg[i]; }
    for (int g = 0; g < ng; g++) w->q[g] = 0;
    for (int a = 0; a <= top; a++) {
        double N = 0; memset(w->ga, 0, sizeof(cd) * 3 * (size_t)ng);
        for (int i = 0; i < o->nb; i++) if (seg[i] == a) { N += o->Nb[i]; cd c = cis(-2 * M_PI * (o->f + g0) * o->Tb[i]), d = cis(-2 * M_PI * .02 * o->Tb[i]); const cd *b = o->B[i]; for (int g = 0; g < ng; g++) { cd *x = w->ga[g]; x[0] = add(x[0], mul(c, b[0])); x[1] = add(x[1], mul(c, b[1])); x[2] = add(x[2], mul(c, b[2])); c = mul(c, d); } }
        if (N <= 0) continue;
        double e = N / 3 / n0; for (int g = 0; g < ng; g++) w->q[g] += (pw(w->ga[g][0]) + pw(w->ga[g][1]) + pw(w->ga[g][2])) / N / o->n0 * e / (1 + e);
    }
    int j = 0; for (int g = 0; g < ng; g++) { double x = g0 + .02 * g; w->q[g] -= k < FIRST ? (o->f + x) * (o->f + x) / 8 : x * x / (2 * .15 * .15); if (w->q[g] > w->q[j]) j = g; }
    o->f += g0 + .02 * j;
}

static int quick(const over *o) { return o->k > FIRST && o->cl >= 2 && o->snr > -3; }      /* fast fading and strong enough to follow it: the timing goes along quicker */

static void timing(over *o, long k) {
    if (!o->timed) {
        o->timed = 1;
        if (!o->chirps) { o->off = -.6; o->fresh = 0; o->nb = 0; for (long q = -C0; q < k + 2; q++) block(o, q); return; }      /* the look knows the strongest arrival within half a symbol: a bit before it */
        double z[35] = {0}; cd s[78];                                          /* from the chirps, any place within 2.5 symbols */
        for (int a = 0; a < 2 * NP; a += NP) for (int h = 0; h < 2; h++) {
            int n = h ? 17 : 18; sym(o, a - 6 + .5 * h, NP + n - 1, 0, o->f, 0, s);
            for (int l = 0; l < n; l++) { cd c = c_(0, 0); for (int j = 0; j < NP; j++) c = add(c, cmul(c_(CHIRP[a + j][0], CHIRP[a + j][1]), s[j + l])); z[2 * l + h] += pw(c) / NP; }
        }
        int b = 0; double top = -1e300; for (int q = 0; q < 41; q++) { double x = 0; for (int l = 0; l < 35; l++) x += (z[l] - 2 * o->n0) * WEIGH0[q][l]; if (x > top) { top = x; b = q; } }
        o->off = WEIGH0_AT[b]; o->nb = 0; start_blocks(o, o->off); for (long q = 0; q < k + 2; q++) block(o, q);
        return;
    }
    if (!o->arrived) return;
    int fresh = !o->chirps && o->fresh < 3, b = 0; double G[49], big = o->G[0], top = -1e300; for (int i = 1; i < 49; i++) big = dmax(big, o->G[i]);
    for (int i = 0; i < 49; i++) G[i] = fresh ? dmax(o->G[i] - .2 * big, 0) : o->G[i];      /* just cut in: faint arrivals in front are mostly the known blocks' own side peaks */
    for (int q = 0; q < 101; q++) { double x = 0; for (int i = 0; i < 49; i++) x += G[i] * WEIGH[q][i]; if (x > top) { top = x; b = q; } }
    double err = clip(WEIGH_AT[b], -.4, .4); if (fresh) o->fresh = fabs(err) < .1 ? o->fresh + 1 : 0;
    o->dr = clip(o->dr + (fresh ? 0 : .0005) * err, -.02, .02); double step = (fresh ? .5 : quick(o) ? .1 : .05) * err + o->dr; o->off += step;      /* a slow loop that learns the clock's rate; the arrivals move with it */
    memcpy(G, o->G, sizeof G); for (int i = 0; i < 49; i++) o->G[i] = interp((i - 16) / 8. + step, -2, .125, G, 49);
}

/* ---- the path: 7 delay patterns times 3 to 28 time patterns, all known to be of strength 1 */
#define PAIR(r, q) ((r) * ((r) + 1) / 2 + (q))
/* What the symbols (mean, var) say about the path, group by group. */
static void facts(work *w, const cd *mean, const double *var, const double *on, const cd *y, double n0) {
    memset(w->Jr, 0, sizeof w->Jr); memset(w->Ji, 0, sizeof w->Ji); memset(w->br, 0, sizeof w->br); memset(w->bi, 0, sizeof w->bi);
    for (int t = 0; t < GRP * 4; t++) {
        if (on[t] == 0) continue;
        double xr[NDEL] = {0}, xi[NDEL] = {0}, s = n0; int g = t / 4, any = 0;
        for (int i = 0; i < NTAP; i++) { int j = t - (i - 3); if (j < 0 || j >= GRP * 4) continue; s += var[j] * VL_ROW[i]; if (mean[j].re == 0 && mean[j].im == 0) continue; any = 1; for (int r = 0; r < NDEL; r++) { xr[r] += mean[j].re * VL[i][r]; xi[r] += mean[j].im * VL[i][r]; } }
        if (!any) continue;
        s = 1 / s;
        for (int r = 0; r < NDEL; r++) {
            double a = xr[r] * s, b = xi[r] * s; w->br[r][g] += a * y[t].re + b * y[t].im; w->bi[r][g] += a * y[t].im - b * y[t].re;
            for (int q = 0; q <= r; q++) { int p = PAIR(r, q); w->Jr[p][g] += a * xr[q] + b * xi[q]; w->Ji[p][g] += a * xi[q] - b * xr[q]; }
        }
    }
}

/* Factor for fading speed c; how likely that speed is. */
static double path(work *w, int c) {
    int mt = MT[c], n = NDEL * mt; double *Lr = w->Lr[c], *Li = w->Li[c], like = 0; cd *y = w->y[c];
    for (int r = 0; r < NDEL; r++) {
        for (int q = 0; q <= r; q++) {
            const double *jr = w->Jr[PAIR(r, q)], *ji = w->Ji[PAIR(r, q)];
            for (int m = 0; m < mt; m++) {
                double tr[GRP], ti[GRP]; const double *u = vt(c, m); for (int g = 0; g < GRP; g++) { tr[g] = jr[g] * u[g]; ti[g] = ji[g] * u[g]; }
                for (int s = 0; s <= m; s++) { cd z = dot2(vt(c, s), tr, ti, GRP); int a = (r * mt + m) * n + q * mt + s, b = (r * mt + s) * n + q * mt + m; Lr[a] = z.re; Li[a] = z.im; if (q < r) { Lr[b] = z.re; Li[b] = z.im; } }
            }
        }
        for (int m = 0; m < mt; m++) y[r * mt + m] = dot2(vt(c, m), w->br[r], w->bi[r], GRP);
    }
    for (int i = 0; i < n; i++) {
        double *ar = Lr + i * n, *ai = Li + i * n;
        for (int j = 0; j < i; j++) { cd s = dotc(ar, ai, Lr + j * n, Li + j * n, j); double d = Lr[j * n + j]; ar[j] = (ar[j] - s.re) * d; ai[j] = (ai[j] - s.im) * d; }      /* the diagonal holds one over it */
        double s = ar[i] + 1 - dotc(ar, ai, ar, ai, i).re; ar[i] = 1 / sqrt(dmax(s, 1e-12)); ai[i] = 0; like += 2 * log(ar[i]);
        cd z = y[i]; for (int j = 0; j < i; j++) { z.re -= ar[j] * y[j].re - ai[j] * y[j].im; z.im -= ar[j] * y[j].im + ai[j] * y[j].re; }
        y[i] = times(z, ar[i]); like += pw(y[i]);
    }
    return like;
}

/* The path itself for speed c, after path(): 11 taps at 76 symbols, and how unsure it is there. */
static void taps(work *w, int c, double *ev) {
    int mt = MT[c], n = NDEL * mt; const double *Lr = w->Lr[c], *Li = w->Li[c]; double *Vr = w->Vr, *Vi = w->Vi, Q[28][28]; cd *u = w->y[c];
    memset(Q, 0, sizeof Q);
    for (int i = 0; i < n; i++) {                                              /* the factor's inverse, row by row */
        double *xr = Vr + i * n, *xi = Vi + i * n, d = Lr[i * n + i]; for (int j = 0; j < i + 4 && j < n; j++) xr[j] = xi[j] = 0;
        for (int k = 0; k < i; k += 4) {                                       /* row k ends at column k, and what is behind it is 0 */
            double a[4] = {0}, b[4] = {0}; const double *yr[4], *yi[4]; int m = i - k < 4 ? i - k : 4, e = k + m; for (int q = 0; q < 4; q++) { int g = q < m ? k + q : k; yr[q] = Vr + g * n; yi[q] = Vi + g * n; if (q < m) { a[q] = -Lr[i * n + g] * d; b[q] = -Li[i * n + g] * d; } }
            add4(xr, xi, yr, yi, a, b, e);
        }
        xr[i] = d; xi[i] = 0;
        for (int r = 0; r * mt <= i; r++) { const double *a = xr + r * mt, *b = xi + r * mt; int e = i + 1 - r * mt < mt ? i + 1 - r * mt : mt; for (int m = 0; m < e; m++) { double p = a[m] * VL_COL[r], q = b[m] * VL_COL[r]; for (int s = 0; s <= m; s++) Q[m][s] += p * a[s] + q * b[s]; } }
    }
    for (int i = n - 1; i >= 0; i--) { cd z = times(u[i], Lr[i * n + i]); u[i] = z; for (int j = 0; j < i; j++) u[j] = c_(u[j].re - (Lr[i * n + j] * z.re + Li[i * n + j] * z.im), u[j].im - (Lr[i * n + j] * z.im - Li[i * n + j] * z.re)); }
    for (int k = 0; k < NROW; k++) {
        const double *v = vk(c, k); double e = 0; cd h[NDEL];
        for (int m = 0; m < mt; m++) { double s = 0; for (int j = 0; j < m; j++) s += Q[m][j] * v[j]; e += v[m] * (2 * s + Q[m][m] * v[m]); }
        ev[k] = e;
        for (int r = 0; r < NDEL; r++) { h[r] = c_(0, 0); for (int m = 0; m < mt; m++) h[r] = add(h[r], times(u[r * mt + m], v[m])); }
        for (int i = 0; i < NTAP; i++) { cd z = c_(0, 0); for (int r = 0; r < NDEL; r++) z = add(z, times(h[r], VL[i][r])); w->g[i][k] = z; }
    }
}

static double sure(double t) { return t < 40 ? SURE[(int)(t * 100)] : 1 - .5 / t; }      /* mean of a phase known with strength t */
static double log_i0e(double x) { double t = x * 200; int i = (int)t; if (i > 5999) i = 5999; return LOG_I0E[i] + (t - i) * (LOG_I0E[i + 1] - LOG_I0E[i]); }

/* The 56 open symbols of frame k -> scaled MMSE z and mu. The past as decided, this frame open; only neighbours up to 10 rows apart meet. */
static void equalize(work *w, const over *o, long k, const double *ev, double n0, const int *free_, cd *z, double *mu) {
    enum { D = NTAP }; cd H[NROW][D], L[NROW][D], yy[NROW], mc[NROW + 10]; double vc[NROW + 10];
    for (int j = 0; j < NROW + 10; j++) { int t = BACK * FR - GQ - LM + j, i = t - BACK * FR; mc[j] = w->mean[t]; vc[j] = w->var[t]; if (i >= 0) { int p = i % FR, a = place(o, k + i / FR); if (p < a || p >= a + 4) { mc[j] = c_(0, 0); vc[j] = 1; } } }
    for (int i = 0; i < NROW; i++) { cd s = c_(0, 0); for (int d = 0; d < D; d++) { H[i][d] = w->g[10 - d][i]; s = add(s, mul(H[i][d], mc[i + d])); } cd y = w->win[BACK * FR - GQ + i]; yy[i] = c_(y.re - s.re, y.im - s.im); }
    for (int i = 0; i < NROW; i++) for (int d = D - 1; d >= 0; d--) {          /* L[i][d]: row i, column i - d */
        int j = i - d; if (j < 0) continue;
        cd s = c_(0, 0); for (int e = d; e < D; e++) s = add(s, times(cmul(H[j][e], H[i][e - d]), vc[j + e]));      /* column j + e = i + (e - d) */
        for (int e = d + 1; e < D && i - e >= 0; e++) { cd q = cmul(L[j][e - d], L[i][e]); s.re -= q.re; s.im -= q.im; }
        if (d) L[i][d] = times(s, L[j][0].re); else L[i][0] = c_(1 / sqrt(dmax(s.re + n0 + dmax(ev[i], 0), 1e-30)), 0);
    }
    for (int i = 0; i < NROW; i++) { cd s = yy[i]; for (int e = 1; e < D && i - e >= 0; e++) { cd q = mul(L[i][e], yy[i - e]); s.re -= q.re; s.im -= q.im; } yy[i] = times(s, L[i][0].re); }
    for (int f = 0; f < 56; f++) {
        int c = GQ + LM + free_[f], i0 = c - 10; cd x[NROW], a = c_(0, 0); double b = 0;
        for (int i = i0; i < NROW; i++) { cd s = i <= c ? H[i][c - i] : c_(0, 0); for (int e = 1; e < D && i - e >= i0; e++) { cd q = mul(L[i][e], x[i - e]); s.re -= q.re; s.im -= q.im; } x[i] = times(s, L[i][0].re); b += pw(x[i]); a = add(a, cmul(x[i], yy[i])); }
        z[f] = a; mu[f] = clip(b, 1e-6, 1 - 1e-5);
    }
}

/* The next frame -> 56 voice symbols and their log10 SINR, four latents taking turns. */
static void over_frame(over *o, work *w, cd *z, double *c) {
    o->k++; long k = o->k; double sig = dmax(o->pt - o->n0, .02 * o->pt);
    if (k == 0 && !o->chirps) for (long q = -C0; q < 2; q++) block(o, q);
    else if (k == 0) { start_blocks(o, 0); block(o, 0); block(o, 1); }
    else { block(o, k + 1); learned(o, k - 1); }
    o->sure = present(o, k); int held = k >= FIRST && o->sure < 3;
    if (held) {
        o->gone++; o->off += o->dr;                                            /* nothing to follow: keep the tuning and the clock's rate */
        if (o->gone >= 4 && back(o, k)) { o->npb = 0; o->gone = 0; held = 0; o->since = k; o->until = k + WATCH; }
    } else {
        if (o->gone) { o->since = o->since > k ? o->since : k; o->until = k + WATCH; }
        o->gone = 0; if (k <= o->until) settle(o, k); else stepped(o, k);
        if (turned(o, k)) mistuned(o, k);
    }
    if (!held) { tuning(o, w, k, sig); timing(o, k); }
    if (k == 0) tuning(o, w, k, sig);
    long j = k + 1 + C0;                                                       /* phase goes on without a jump */
    if (k < FIRST) for (long q = 0; q <= j; q++) { o->F[q] = o->f; o->PH[q] = 0; o->TM[q] = o->off; }
    else for (long q = j - 1; q <= j; q++) { o->F[q % RING] = o->f; o->TM[q % RING] = o->off; o->PH[q % RING] = o->PH[(q - 1) % RING] + 2 * M_PI * (o->F[(q - 1) % RING] - o->f) * ((double)q * FT); }
    /* the window: 15 frames, this one, one ahead */
    long a0 = k - BACK; cd raw[FR], *y = w->win, *m = w->mean, first[56], md[56]; double *va = w->var, on[WIN * FR], n0 = o->n0 / sig, mu[56], ev[NROW], amp = 1 / sqrt(sig); static const cd zero = {0, 0};
    cd km[WIN * FR]; double kv[WIN * FR];                                      /* the known symbols only: decisions must not confirm themselves */
    for (long q = a0; q <= k + 1; q++) {
        int u = (int)(q - a0) * FR; if (q < -C0) { for (int i = 0; i < FR; i++) { y[u + i] = m[u + i] = km[u + i] = zero; va[u + i] = kv[u + i] = on[u + i] = 0; } continue; }
        long g = q + C0; int s = (int)(g % RING), p = place(o, q); sym(o, (double)(g * FR), FR, o->TM[s], o->F[s], o->PH[s], y + u); if (q == k) memcpy(raw, y + u, sizeof raw);
        if (o->mk[s] != q) { o->mk[s] = q; for (int i = 0; i < FR; i++) { int in = i >= p && i < p + 4; o->m[s][i] = in ? c_(PIL[i - p][0], PIL[i - p][1]) : zero; o->v[s][i] = !in; } }
        for (int i = 0; i < FR; i++) {
            int in = (q < 0 && o->chirps) || (i >= p && i < p + 4); on[u + i] = there(o, (double)(g * FR + i)); y[u + i] = times(y[u + i], amp); m[u + i] = o->m[s][i]; va[u + i] = o->v[s][i]; km[u + i] = in ? m[u + i] : zero; kv[u + i] = in ? 0 : on[u + i];
        }
    }
    int free_[56], n = 0, p = place(o, k); for (int i = 0; i < FR; i++) if (i < p || i >= p + 4) free_[n++] = i;
    for (int it = 0; it < 2; it++) {
        if (it) { facts(w, m, va, on, y, n0); for (int q = 0; q < 4; q++) o->LL[q] = path(w, q) + (q == o->cl ? 2 : 0); for (int q = 0; q < 4; q++) if (o->LL[q] > o->LL[o->cl] || (o->LL[q] == o->LL[o->cl] && q < o->cl)) o->cl = q; }
        else { facts(w, km, kv, on, y, n0); path(w, o->cl); }
        taps(w, o->cl, ev); equalize(w, o, k, ev, n0, free_, z, mu);
        for (int f = 0; f < 56; f++) { double a = sqrt(pw(z[f])), s = sure(2 * a / (1 - mu[f])); md[f] = a > 0 ? times(z[f], s / a) : c_(s, 0); if (!it) first[f] = md[f]; m[BACK * FR + free_[f]] = md[f]; va[BACK * FR + free_[f]] = 1 - pw(md[f]); }
    }
    /* the arrivals as the path shows them, for the timing: about 10 frames */
    double mix = dmax(1. / (double)(k + 1), 1 - (quick(o) ? .8 : .95));
    for (int i = 0; i < 49; i++) { double e = 0; for (int s = GQ; s < GQ + FR; s += 6) { cd q = zero; for (int l = 0; l < NTAP; l++) q = add(q, times(w->g[l][s], FINE[i][l])); e += pw(q) / 10; } e *= sig; o->G[i] = o->arrived ? (1 - mix) * o->G[i] + mix * e : e; }
    o->arrived = 1;
    /* the strength: known blocks of this frame and the next multiplied, their noise is not the same and falls out; about 3 s */
    cd b0[6], b1[6]; double e = 0; known(o, k, -1, 6, o->f, b0); known(o, k + 1, -1, 6, o->f, b1); for (int l = 0; l < 6; l++) e += cmul(b0[l], b1[l]).re; o->S = dmax(o->S + .04 * (e / 16 - o->S), .02 * o->pt);
    /* the noise: all symbols left equally strong, so how unequal they are after the equalizer shows it (Rice, last 8 frames), no decisions in it */
    if (o->nr == 8) { memmove(o->Ra[0], o->Ra[1], sizeof o->Ra[0] * 7); memmove(o->Rq[0], o->Rq[1], sizeof o->Rq[0] * 7); o->nr--; }
    for (int f = 0; f < 56; f++) { o->Ra[o->nr][f] = sqrt(pw(z[f])) / mu[f]; o->Rq[o->nr][f] = (1 - mu[f]) / mu[f] / o->n0; }
    o->nr++; double best = -1e300, bd = 0, N = 0, LA = 0; for (int r = 0; r < o->nr; r++) for (int f = 0; f < 56; f++) { double q = o->Ra[r][f] / o->Rq[r][f]; LA += log(2 * q / o->n0); N++; }
    for (int d = 0; d < 25; d++) {
        double x = -6 + .5 * d, s = pow(10, x / 10), l = LA - N * log(s), t = o->n0 * s - o->pt + o->S;
        for (int r = 0; r < o->nr; r++) for (int f = 0; f < 56; f++) { double a = o->Ra[r][f], v2 = o->Rq[r][f] * o->n0 * s, u = 2 * a / v2; l += -(a - 1) * (a - 1) / v2 + (u < 30 ? log_i0e(u) : -.5 * log(2 * M_PI * u)); }
        l -= t * t / (2 * .15 * .15 * o->S * o->S + .05 * .05 * o->pt * o->pt); if (l > best) { best = l; bd = x; }
    }
    o->n0 = dmin(o->n0 * pow(10, .4 * bd / 10), .97 * o->pt);
    double all = 0; for (int i = 0; i < FR; i++) all += pw(raw[i]) / FR; o->pt += dmax(1. / (double)(k + 3), .03) * (all - o->pt);
    int s = (int)((k + C0) % RING); for (int f = 0; f < 56; f++) { o->m[s][free_[f]] = first[f]; o->v[s][free_[f]] = 1 - pw(first[f]); c[f] = log10(clip(mu[f] / (1 - mu[f]), 1e-2, 1e4)); }
    double e_ = dmax(o->pt - o->n0, .02 * o->pt), b_ = dmax(1. / (double)(k + 1), .06); o->snr = 10 * log10(e_ / o->n0 / 6);
    /* the number to show: over 2 s, and without what the transmitter's own limiter leaves (OWN of the signal, .020 to .026 by voice), which is not noise of the way; it ends at 20 dB */
    o->mn += b_ * (o->n0 - o->mn); o->ms += b_ * (e_ - o->ms); o->meter = -10 * log10(6 * dmax(o->mn / o->ms - OWN, 1 / 600.));
    /* on weak signals the known symbols tell it better (typical error 1 to 2 dB for 3 to 4), over 3 s; from -6 to -2 dB one goes over into the other */
    b_ = dmax(1. / (double)(k + 1), .04); o->wn += b_ * (o->pt - o->S - o->wn); o->ws += b_ * (o->S - o->ws); double u_ = -10 * log10(6 * dmax(o->wn / o->ws - OWN, 1 / 600.)), v_ = clip(((o->meter + u_) / 2 + 6) / 4, 0, 1); o->meter = v_ * o->meter + (1 - v_) * u_;
}

static double sl_mean(const over *o, int n) { double s = 0; for (int i = o->nsl - n; i < o->nsl; i++) s += o->SL[i]; return s / n; }
static double sh_best(const over *o, int n) { double b = 0; for (int l = 0; l < 5; l++) { double s = 0; for (int i = o->nsh - n; i < o->nsh; i++) s += o->SH[i][l]; b = dmax(b, s / n); } return b; }

/* Is this PACE at all? The share of the energy at the known places that has the known pattern: .25 by chance, however strong. */
static int false_(over *o) {
    cd z[8]; double top = 0; sym(o, (double)((o->k + C0) * FR + place(o, o->k)) - 1, 8, o->off, o->f, 0, z);
    if (o->nsh == 50) { memmove(o->SH[0], o->SH[1], sizeof o->SH[0] * 49); o->nsh--; }
    if (o->nsl == 100) { memmove(o->SL, o->SL + 1, sizeof(double) * 99); o->nsl--; }
    for (int l = 0; l < 5; l++) { double e = 1e-20; for (int j = 0; j < 4; j++) e += pw(z[l + j]); top = dmax(top, o->SH[o->nsh][l] = pw(pilots(z + l)) / K4 / e); }
    int n = ++o->nsh; o->SL[o->nsl++] = top;
    if (n >= 25 && !o->proved) { if (sh_best(o, 25) < .28 + .02) return 1; o->proved = 1; }
    if (o->njk >= 3 && o->JK[(o->njk - 1) % 16] - o->JK[(o->njk - 3) % 16] < 170) return 1;      /* three jumps in 20 s: nothing real does that */
    return (n == 50 && sh_best(o, 50) < .28) || (o->nsl == 100 && o->quiet && sl_mean(o, 100) < .515);      /* a radio's filter that cuts into the 600 Hz smears the known symbols and brings a real signal under .515 too: so only when vanished() misses it as well */
}
/* Is the signal still there? When its closing chirps are lost (a crash on them, a fade), what follows is noise or somebody else, and must not be heard. Clues of the last 16 frames, none of which knows how strong anything is:
   the known symbols against the whole frame's energy, at the best of four arrivals, at all of them, and from frame to frame; how unequal the voice symbols are after the equalizer (two ways) and how sure it thinks they are; the share false_() looks at; the strength the known symbols show.
   Weights: logistic regression over 96 simulated overs whose end was lost, 20 to -12 dB, fading .1 to 1 Hz, noise or NORA V2 afterwards. Quiet under GONE_AT, back over BACK_IN. */
static const double GW[9] = {-12.923, 7.196, -2.945, 2.219, -12.342, -4.953, 26.940, 7.330, 3.770};
#ifndef GONE_AT
#define GONE_AT -2.
#endif
#define BACK_IN 0.
static int vanished(over *o, const cd *z, const double *c) {
    cd y[FR + 6]; double e = 1e-20, m2 = 0, m4 = 0, lm = 0, mc = 0; sym(o, (double)((o->k + C0) * FR) - 2, FR + 6, o->off, o->f, 0, y); for (int j = 0; j < FR; j++) e += pw(y[j + 2]) / FR;
    if (o->nq == SEEN) { memmove(o->qb[0], o->qb[1], sizeof o->qb[0] * (SEEN - 1)); memmove(o->qe[0], o->qe[1], sizeof o->qe[0] * (SEEN - 1)); memmove(o->qs[0], o->qs[1], sizeof o->qs[0] * (SEEN - 1)); o->nq--; }
    int n = o->nq++; for (int l = 0; l < 6; l++) { o->qb[n][l] = times(pilots(y + place(o, o->k) + l), 1 / sqrt(K4 * e)); o->qe[n][l] = pw(o->qb[n][l]); }
    for (int q = 0; q < 56; q++) { double p = pw(z[q]) + 1e-12; m2 += p / 56; m4 += p * p / 56; lm += log(p) / 56; mc += c[q] / 56; }
    o->qs[n][0] = m4 / (m2 * m2); o->qs[n][1] = log(m2) - lm; o->qs[n][2] = o->nsl ? o->SL[o->nsl - 1] : .5; o->qs[n][3] = mc; n = o->nq; if (n < SEEN) return o->quiet = 0;
    double x[9] = {1, 0, 0, -1e9, 0, 0, 0, 0, o->S / o->pt}, s[4] = {0}, v = 0;
    for (int l = 0; l < 6; l++) { double t = 0, w = 0; for (int i = 0; i < n; i++) t += o->qe[i][l] / n; for (int i = 1; i < n; i++) w += cmul(o->qb[i - 1][l], o->qb[i][l]).re / (n - 1); if (l && l < 5) { x[1] = dmax(x[1], t); x[2] += t; } x[3] = dmax(x[3], w); }
    for (int i = 0; i < n; i++) for (int j = 0; j < 4; j++) s[j] += o->qs[i][j] / n;
    x[4] = log(s[0]); x[5] = log(dmax(s[1], 1e-3)); x[6] = s[2]; x[7] = s[3]; for (int i = 0; i < 9; i++) v += GW[i] * x[i];
    return o->quiet = v < GONE_AT ? 1 : v > BACK_IN ? 0 : o->quiet;
}
static int doubt(const over *o) { return o->nsl >= 8 && sl_mean(o, 8) < .75; }      /* the known pattern hardly to be seen in the last 8 frames, however strong what is there */
/* Has the signal really gone to h? In fading of 3 Hz the known pattern is hard to see everywhere and other places turn up all the time. So its share over the last 8 frames must be clearly higher there than here: by SURE_AT at once, by THAN_AT if it is there again at a later look. */
#ifndef SURE_AT
#define SURE_AT .2
#define THAN_AT .08
#endif
static int moved_to(over *o, const find_t *h) {
    if (o->nsl < 8) return 1;
    double d = h->at / OS - o->at, g = 0; long m = (long)floor(((double)((o->k + C0) * FR) - d) / FR);
    for (long q = m - 7; q <= m; q++) { cd z[8]; double top = 0; sym(o, d + (double)(q * FR + PLACES[imod(q + h->p0, 6)]) - 1, 8, 0, h->tune - o->f0, 0, z);
        for (int l = 0; l < 5; l++) { double e = 1e-20; for (int j = 0; j < 4; j++) e += pw(z[l + j]); top = dmax(top, pw(pilots(z + l)) / K4 / e); } g += top / 8; }
    g -= sl_mean(o, 8); if (g > SURE_AT) return 1;
    long ago = o->k - o->moved_k; int again_ = ago <= 6 && fabs(h->tune - o->moved_f) < 1.5;
    if (again_ && ago < 3) return 0;
    if (g > THAN_AT && again_) return 1;
    o->moved_k = g > THAN_AT ? o->k : -1000; o->moved_f = h->tune; return 0;
}

/* both chirps as one at five arrivals: the best share of the energy, and which arrival it was */
static double both(const over *o, double i, const double (*x)[2], int *at) {
    cd z[124]; double e = 1e-20, top = -1; sym(o, i - 1, 124, o->off, o->f, 0, z);
    for (int l = 0; l < 5; l++) for (int j = 0; j < 120; j++) e += pw(z[l + j]) / 600;
    for (int l = 0; l < 5; l++) { cd s = c_(0, 0); for (int j = 0; j < 120; j++) s = add(s, cmul(c_(x[j][0], x[j][1]), z[l + j])); double q = pw(s) / 120 / e; if (q > top) { top = q; if (at) *at = l; } }
    return top;
}
static int ended(const over *o) { return both(o, (double)((o->k + 1 + C0) * FR), END, NULL) > 16; }      /* the closing chirps where the frame after next would be? */
