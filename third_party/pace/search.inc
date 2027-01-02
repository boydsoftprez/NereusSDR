/* The two searches, on y at 1000 samples a second. Part of pace.c.
   Starts: the two chirps, listened for all the time, 32 tunings.
   Halfway: one look at the last 3 s for the known symbols, 720 places x 7 x up to 145 tunings x 13 lengths and fading speeds.
   The sums over six frames are shared by groups of tunings, and what cannot change the answer is left out: the same finds for a small part of the work. */
#define NCH 32                      /* chirp tunings, -52 Hz and up, 10/3 Hz apart */
#define NLT 7                       /* look tunings, -60 to 60 Hz, each +-10 around it */
#define HIST 256
#define SCAP 8192
#define SKEEP 4096
#define FR2 120                     /* a frame at 1000 a second */
#define NMAX 24
#define LONGL (25 * FR2 + 40)
#define MAXG 145
#define MAXK 20
#ifndef NEAR_
#define NEAR_ 2.f                   /* a tuning is worked out when one beside it reaches half of what counts */
#endif

/* After digital silence a look may hold one or two blocks of anything at all, and that passed for an over. So much of its blocks must hold signal. Noise and fading are far above it */
#ifndef FULL
#define FULL .5f
#endif

typedef struct { double a, tune, share, num; } start_t;
typedef struct { double end, at, tune, share; int p0; } find_t;                /* when it is sure, first frame of the look, tuning, share, that frame's number in the pattern */
typedef struct { int has; double at, tune, until; } mem_t;                     /* where a proven over was lost */

typedef struct {
    long zn;                                                                   /* filtered up to here, 1000 a second */
    float w[NCH + NLT][2][240 + 96]; cd turn[NCH + NLT];                       /* the tuning of every channel, as a rotation */
    float zr[NCH][2][(HIST + 128) / 2], zi[NCH][2][(HIST + 128) / 2], up[NCH][HIST + 128], dn[NCH][HIST + 128], en[NCH][HIST + 128]; double sum[25][NCH]; int ns, is;
    float hr[2][60], hi[2][60];
    long base; float best[SCAP], tune[SCAP], lr[NLT][SCAP], li[NLT][SCAP], cr[NLT][SCAP], ci[NLT][SCAP], ce[NLT][SCAP];      /* the chirps' best share by place; look channels, their known blocks and energies */
    /* the look's tables: for every length of look the tunings, split in groups */
    struct { int n, groups, k, g, turns; float in[4][MAXK][2], out[6][6][MAXG][2]; double grid[MAXG]; } len[6];
    float R[13][4];                                                            /* a look's answer: number, place, tuning, share */
    float full[13];                                                            /* how many of its known blocks hold any signal, 0 to 1 */
    float C[13][3]; int where[13][3];                                          /* the check's; place, phase, channel */
} search;

static const int LENS[6] = {4, 6, 8, 12, 16, 24}, PERIOD[6] = {2, 2, 10, 10, 20, 10};      /* the part of a tuning that goes from one pattern of six frames to the next comes back after so many steps (even numbers) */
static double block_time(int p, int q) { return (q * FR2 + 2 * PLACES[(p + q) % 6]) * .001; }

static void search_open(search *s) {
    for (int c = 0; c < NCH + NLT; c++) {
        double f = c < NCH ? -52 + c * 10 / 3. : -60 + 20 * (c - NCH); s->turn[c] = cis(-2 * M_PI * f / 2000);
        for (int i = 0; i < 336; i++) { cd z = cis(-2 * M_PI * f * i / 2000); s->w[c][0][i] = (float)z.re; s->w[c][1][i] = (float)z.im; }
    }
    for (int i = 0; i < 60; i++) { s->hr[0][i] = (float)CHIRP[i][0]; s->hi[0][i] = (float)CHIRP[i][1]; }
    for (int l = 0; l < 6; l++) {
        int n = LENS[l], G = 6 * n + 1; s->len[l].n = n; s->len[l].groups = n < 6 ? n : 6; s->len[l].turns = (n + 5) / 6; s->len[l].k = PERIOD[l]; s->len[l].g = G;
        for (int g = 0; g < G; g++) s->len[l].grid[g] = -10 + g / (.3 * n);
        for (int j = 0; j < 4; j++) for (int k = 0; k < PERIOD[l]; k++) { cd z = cis(-2 * M_PI * s->len[l].grid[k] * .72 * j); s->len[l].in[j][k][0] = (float)z.re; s->len[l].in[j][k][1] = (float)z.im; }
        for (int p = 0; p < 6; p++) for (int r = 0; r < s->len[l].groups; r++) for (int g = 0; g < G; g++) { cd z = cis(-2 * M_PI * s->len[l].grid[g] * block_time(p, NMAX - n + r)); s->len[l].out[p][r][g][0] = (float)z.re; s->len[l].out[p][r][g][1] = (float)z.im; }
    }
}
static void search_reset(search *s) {
    s->zn = 24; s->ns = s->is = 0; s->base = 0; memset(s->sum, 0, sizeof s->sum); memset(s->zr, 0, sizeof s->zr); memset(s->zi, 0, sizeof s->zi); memset(s->up, 0, sizeof s->up); memset(s->dn, 0, sizeof s->dn); memset(s->en, 0, sizeof s->en);
    memset(s->best, 0, sizeof s->best); memset(s->tune, 0, sizeof s->tune); memset(s->lr, 0, sizeof s->lr); memset(s->li, 0, sizeof s->li); memset(s->cr, 0, sizeof s->cr); memset(s->ci, 0, sizeof s->ci); memset(s->ce, 0, sizeof s->ce);
}

/* The next n (even, at most 120) samples of every channel. */
static void search_more(search *s, const front *f, int n) {
    if (s->zn + n + 8 > s->base + SCAP) {
        long d = (s->zn - SKEEP - s->base) & ~1L; size_t k = sizeof(float) * (size_t)(SCAP - d);
        memmove(s->best, s->best + d, k); memmove(s->tune, s->tune + d, k);
        for (int c = 0; c < NLT; c++) { memmove(s->lr[c], s->lr[c] + d, k); memmove(s->li[c], s->li[c] + d, k); memmove(s->cr[c], s->cr[c] + d, k); memmove(s->ci[c], s->ci[c] + d, k); memmove(s->ce[c], s->ce[c] + d, k); }
        s->base += d;
    }
    long z0 = s->zn, o = 2 * z0 - 48 - f->base; int m = 2 * n + 96; const float *yr = f->yr + o, *yi = f->yi + o; float ar[336], ai[336], tr[120], ti[120];
    long p0 = z0 - 240; int places = p0 >= s->base; float *best = s->best + (places ? p0 - s->base : 0), *tune = s->tune + (places ? p0 - s->base : 0); if (places) for (int i = 0; i < n; i++) best[i] = tune[i] = 0;
    for (int c = 0; c < NCH + NLT; c++) {
        const float *wr = s->w[c][0], *wi = s->w[c][1]; for (int i = 0; i < m; i++) { ar[i] = yr[i] * wr[i] - yi[i] * wi[i]; ai[i] = yr[i] * wi[i] + yi[i] * wr[i]; }
        double fr = c < NCH ? -52 + c * 10 / 3. : -60 + 20 * (c - NCH); cd t = cis(-2 * M_PI * fmod(fr * (double)(2 * z0 - 48) / 2000, 1.)); float a = (float)t.re, b = (float)t.im;
        for (int i = 0; i < n; i++) { float x, y; fir(ar + 2 * i, ai + 2 * i, SEEK_H, 97, &x, &y); tr[i] = x * a - y * b; ti[i] = x * b + y * a; }
        if (c >= NCH) {                                                        /* for the looks: the known block of four at every place */
            int l = c - NCH; float *zr = s->lr[l] + (z0 - s->base), *zi = s->li[l] + (z0 - s->base), *cr = s->cr[l] + (z0 - 6 - s->base), *ci = s->ci[l] + (z0 - 6 - s->base), *ce = s->ce[l] + (z0 - 6 - s->base); memcpy(zr, tr, sizeof(float) * (size_t)n); memcpy(zi, ti, sizeof(float) * (size_t)n); zr -= 6; zi -= 6;
            for (int i = 0; i < n; i++) {
                float x = 0, y = 0, e = 0; for (int k = 0; k < 4; k++) { float pr = (float)PIL[k][0], pi = (float)PIL[k][1], u = zr[i + 2 * k], v = zi[i + 2 * k]; x += pr * u + pi * v; y += pr * v - pi * u; e += u * u + v * v; }
                cr[i] = x / 2; ci[i] = y / 2; ce[i] = e;
            }
            continue;
        }
        for (int h = 0; h < 2; h++) { size_t k = sizeof(float) * HIST / 2; memmove(s->zr[c][h], s->zr[c][h] + n / 2, k); memmove(s->zi[c][h], s->zi[c][h] + n / 2, k); }
        memmove(s->up[c], s->up[c] + n, sizeof(float) * HIST); memmove(s->dn[c], s->dn[c] + n, sizeof(float) * HIST); memmove(s->en[c], s->en[c] + n, sizeof(float) * HIST);
        double sum = 0; for (int i = 0; i < n; i++) { int j = HIST + i; float e = tr[i] * tr[i] + ti[i] * ti[i]; s->zr[c][j & 1][j >> 1] = tr[i]; s->zi[c][j & 1][j >> 1] = ti[i]; s->en[c][j] = e; sum += e; }
        /* the arrays now begin at z0 + n - HIST - n = z0 - HIST */
        s->sum[s->is][c] = sum; double mean = 0; int ns = s->ns < 25 ? s->ns + 1 : 25; for (int i = 0; i < ns; i++) mean += s->sum[i][c]; mean /= ns * 120.;
        for (int i = 0; i < n; i++) { int j = HIST - 118 + i; float q[4]; four(s->zr[c][j & 1] + (j >> 1), s->zi[c][j & 1] + (j >> 1), s->hr[0], s->hi[0], 60, q); float x = q[0] + q[1], y = q[3] - q[2]; s->up[c][j] = x * x + y * y; x = q[0] - q[1]; y = q[2] + q[3]; s->dn[c][j] = x * x + y * y; }
        if (!places) continue;
        const float *A = s->up[c] + HIST - 240, *B = s->dn[c] + HIST - 120, *en = s->en[c] + HIST - 240; double e = 0; for (int i = 0; i < 240; i++) e += en[i];
        for (int i = 0; i < n; i++) {
            float x = A[i] + A[i + 2], y = B[i] + B[i + 2], g = (x < 3 * y ? x : 3 * y) + (y < 3 * x ? y : 3 * x), M = g / 60 / (float)(e / 2 + 1e-3 * mean * 120 + 1e-12);
            if (M > best[i]) { best[i] = M; tune[i] = (float)fr; }
            e += (double)en[i + 240] - en[i];
        }
    }
    s->is = (s->is + 1) % 25; if (s->ns < 25) s->ns++;
    s->zn += n;
}
static void search_feed(search *s, const front *f) {
    long k; while ((k = ((f->n - 48) / 2 - s->zn) & ~1L) > 0) search_more(s, f, k > 120 ? 120 : (int)k);
}

/* Chirp starts among the last 5884 samples of y (2000 a second). */
static double power(const front *f, long a, long b) { double e = 0; for (long i = a - f->base; i < b - f->base; i++) e += (double)f->yr[i] * f->yr[i] + (double)f->yi[i] * f->yi[i]; return e / (double)(b - a); }
static int find_starts(const search *s, const front *f, long yn, start_t *o) {
    long w0 = yn / 2 - 2942 - s->base; const float *b = s->best; int n = 0; if (w0 < 0) return 0;
    for (long a = w0 + 2000; a < w0 + 2600; a += 100) {
        long i = a; for (long j = a; j < a + 100; j++) if (b[j] > b[i]) i = j;
        float top = 0, was = 0; for (long j = i - 30; j <= i + 30; j++) top = b[j] > top ? b[j] : top;
        for (long j = i - 2012 < w0 ? w0 : i - 2012; j < i - 12; j++) was = b[j] > was ? b[j] : was;
        if (b[i] < top || b[i] <= 0) continue;
        double num = 120 * log((1 - dmin(was, .9999)) / (1 - dmin(b[i], .9999))); if (!(num > 12)) continue;
        /* a signal that comes up out of the quiet must be chirps for the larger part: the first piece of a strong callsign is not (12 % of its energy, a start 97 %) */
        long at = 2 * (i + s->base); double was_ = power(f, at - 1500, at - 100), now = power(f, at, at + 480), M = dmin(b[i], .9999); if (!(M > .3 * (1 - was_ / (now + 1e-30)))) continue;
        start_t q = {(double)at, s->tune[i], M, num}; o[n++] = q;
    }
    return n;
}

/* one length of look at 120 places of one tuning channel and phase: all its fading speeds share the blocks */
static void look_part(search *s, int l, int c, int p, long a, float prof[13][FR2], float low[13]) {
    int N = LENS[l], S = s->len[l].groups, J = s->len[l].turns, K = s->len[l].k, G = s->len[l].g; float v[NMAX][2][FR2], tot[FR2], mean[FR2];
    const float *pr[NMAX], *pi[NMAX], *pe[NMAX]; memset(mean, 0, sizeof mean); memset(tot, 0, sizeof tot);
    for (int r = 0; r < N; r++) { int q = NMAX - N + r; long at = a + q * FR2 + 2 * PLACES[(p + q) % 6] - s->base; pr[r] = s->cr[c] + at; pi[r] = s->ci[c] + at; pe[r] = s->ce[c] + at; for (int i = 0; i < FR2; i++) mean[i] += pe[r][i]; }
    for (int i = 0; i < FR2; i++) mean[i] = mean[i] * .15f / (float)N + 1e-30f;
    for (int r = 0; r < N; r++) for (int i = 0; i < FR2; i++) { float e = pe[r][i], w = 1 / (e > mean[i] ? e : mean[i]), u = sqrtf(w); tot[i] += e * w; v[r][0][i] = pr[r][i] * u; v[r][1][i] = pi[r][i] * u; }
    for (int cfg = 0; cfg < 13; cfg++) if (CFG_N[cfg] == N) {
        int M = CFG_M[cfg]; float in[5][6][2][FR2], thr[FR2], all[MAXG / 2 + 1][FR2];
        for (int i = 0; i < FR2; i++) thr[i] = tot[i] > 0 ? (prof[cfg][i] > low[cfg] ? prof[cfg][i] : low[cfg]) * tot[i] : 1e30f;
        for (int h = 0; h < K; h++) {
            int k = h < K / 2 ? 2 * h : 2 * (h - K / 2) + 1; float most[FR2] = {0};      /* the even tunings first */
            for (int m = 0; m < M; m++) {
                float sum[FR2] = {0};
                for (int g = 0; g < S; g++) {
                    float *restrict x = in[m][g][0], *restrict y = in[m][g][1];
                    for (int j = 0; j < J && g + 6 * j < N; j++) {
                        int r = g + 6 * j; float w = CFG_MODE[cfg][m][r], er = s->len[l].in[j][k][0] * w, ei = s->len[l].in[j][k][1] * w; const float *restrict vr = v[r][0], *restrict vi = v[r][1];
                        if (!j) for (int i = 0; i < FR2; i++) { x[i] = vr[i] * er - vi[i] * ei; y[i] = vr[i] * ei + vi[i] * er; }
                        else for (int i = 0; i < FR2; i++) { x[i] += vr[i] * er - vi[i] * ei; y[i] += vr[i] * ei + vi[i] * er; }
                    }
                    if (M == 1) for (int i = 0; i < FR2; i++) { float d = fabsf(x[i]), e = fabsf(y[i]), hi = d > e ? d : e, lo = d > e ? e : d; sum[i] += hi + .4143f * lo; }      /* at least the length of (d, e) */
                }
                if (M == 1) for (int i = 0; i < FR2; i++) most[i] += sum[i] * sum[i] * 1.00001f;
            }
#define FOUND(e_, i_, t_) { float q_ = (e_) / tot[i_]; prof[cfg][i_] = q_; thr[i_] = e_; if (q_ > s->R[cfg][3]) { s->R[cfg][3] = q_; s->R[cfg][1] = (float)imod(a - LONGL + (i_) - p * FR2, 6 * FR2); s->R[cfg][2] = (float)(-60 + 20 * c + s->len[l].grid[t_]); s->where[cfg][0] = i_; s->where[cfg][1] = p; s->where[cfg][2] = c; s->full[cfg] = tot[i_] / (float)N; } }
            if (M > 1 && !(k & 1)) {                                           /* several patterns in time: the bound says little, all places at once */
                for (int t = k; t < G; t += K) {
                    float *restrict e = all[t / 2]; for (int i = 0; i < FR2; i++) e[i] = 0;
                    const float *u0 = s->len[l].out[p][0][t], *u1 = s->len[l].out[p][1][t], *u2 = s->len[l].out[p][2][t], *u3 = s->len[l].out[p][3][t], *u4 = s->len[l].out[p][4][t], *u5 = s->len[l].out[p][5][t];
                    float a0 = u0[0], b0 = u0[1], a1 = u1[0], b1 = u1[1], a2 = u2[0], b2 = u2[1], a3 = u3[0], b3 = u3[1], a4 = u4[0], b4 = u4[1], a5 = u5[0], b5 = u5[1];
                    for (int m = 0; m < M; m++) {
                        float (*restrict q)[2][FR2] = in[m];
                        for (int i = 0; i < FR2; i++) {
                            float x = q[0][0][i] * a0 - q[0][1][i] * b0 + q[1][0][i] * a1 - q[1][1][i] * b1 + q[2][0][i] * a2 - q[2][1][i] * b2 + q[3][0][i] * a3 - q[3][1][i] * b3 + q[4][0][i] * a4 - q[4][1][i] * b4 + q[5][0][i] * a5 - q[5][1][i] * b5;
                            float y = q[0][0][i] * b0 + q[0][1][i] * a0 + q[1][0][i] * b1 + q[1][1][i] * a1 + q[2][0][i] * b2 + q[2][1][i] * a2 + q[3][0][i] * b3 + q[3][1][i] * a3 + q[4][0][i] * b4 + q[4][1][i] * a4 + q[5][0][i] * b5 + q[5][1][i] * a5;
                            e[i] += x * x + y * y;
                        }
                    }
                    int any = 0; for (int i = 0; i < FR2; i++) any |= e[i] > thr[i];
                    if (any) for (int i = 0; i < FR2; i++) if (e[i] > thr[i]) FOUND(e[i], i, t)
                }
                continue;
            }
            for (int t = k; t < G; t += M == 1 ? G : K) {                      /* one pattern: by the bound, for all tunings of the group. Several: beside an even tuning that came near (the steps are 2.5 times finer than a peak is wide) */
                float near[FR2]; int any = 0;
                if (M == 1) for (int i = 0; i < FR2; i++) near[i] = most[i];
                else { const float *e0 = all[t / 2], *e1 = t + 1 < G ? all[t / 2 + 1] : e0; for (int i = 0; i < FR2; i++) near[i] = NEAR_ * (e0[i] > e1[i] ? e0[i] : e1[i]); }
                for (int i = 0; i < FR2; i++) any |= near[i] > thr[i];
                if (any) for (int i = 0; i < FR2; i++) if (near[i] > thr[i]) {
                    float mr[5][6], mi[5][6]; for (int m = 0; m < M; m++) for (int g = 0; g < S; g++) { mr[m][g] = in[m][g][0][i]; mi[m][g] = in[m][g][1][i]; }
                    for (int z = t; z < G; z += M == 1 ? K : G) {
                        float e = 0; for (int m = 0; m < M; m++) { float x = 0, y = 0; for (int g = 0; g < S; g++) { const float *u = s->len[l].out[p][g][z]; x += mr[m][g] * u[0] - mi[m][g] * u[1]; y += mr[m][g] * u[1] + mi[m][g] * u[0]; } e += x * x + y * y; }
                        if (e > thr[i]) FOUND(e, i, z)
                    }
                }
            }
        }
    }
}
static float beside(const float *prof, int at, int d) { float m = 0; for (int i = 0; i < FR2; i++) { int q = abs((int)imod(i - at + 60, FR2) - 60); if (q > d && prof[i] > m) m = prof[i]; } return m; }

/* The look that ends at e (1000 a second): R, and C for what is worth a check. Places in R count in the recording, within a pattern of 720. */
static void look(search *s, long e) {
    long a = e - LONGL; float prof[13][FR2], low[13]; memset(prof, 0, sizeof prof); memset(low, 0, sizeof low); memset(s->R, 0, sizeof s->R); memset(s->C, 0, sizeof s->C);
    static const int ORDER[NLT] = {3, 2, 4, 1, 5, 0, 6};
    for (int n = 0; n < NLT; n++) for (int p = 0; p < 6; p++) {
        for (int l = 0; l < 6; l++) look_part(s, l, ORDER[n], p, a, prof, low);
        /* what the best other place reaches already: nothing under it can change the answer (12 in place of 6, since the best place may still move) */
        for (int c = 0; c < 13; c++) { float x = beside(prof[c], s->where[c][0], 12); low[c] = x; }
    }
    for (int c = 0; c < 13; c++) {
        double m2 = beside(prof[c], s->where[c][0], 6), m1 = s->R[c][3]; int N = CFG_N[c]; s->R[c][0] = (float)(4 * N * log((1 - dmin(m2, .9999)) / (1 - dmin(m1, .9999)))); s->R[c][1] = (float)imod((long)s->R[c][1] + LONGL, 6 * FR2);
        if (!(s->R[c][0] > 6)) continue;
        /* second check: is it made of equally strong symbols? */
        int i = s->where[c][0], p = s->where[c][1], b = 0; for (int q = 1; q < NLT; q++) if (fabsf(-60 + 20 * q - s->R[c][2]) < fabsf(-60 + 20 * b - s->R[c][2])) b = q;
        const float *zr = s->lr[b] + (a + i - s->base), *zi = s->li[b] + (a + i - s->base); double four_ = 0; cd al[3] = {{0, 0}, {0, 0}, {0, 0}};
        for (int q = NMAX - N; q < NMAX; q++) {
            const float *x = zr + q * FR2, *y = zi + q * FR2; int o = PLACES[(p + q) % 6]; double m = 0, mm = 0, all = 0; cd t[3] = {{0, 0}, {0, 0}, {0, 0}};
            for (int g = 0; g < 60; g++) { double v = (double)x[2 * g] * x[2 * g] + (double)y[2 * g] * y[2 * g]; all += v; if (g < o || g >= o + 4) { m += v; mm += v * v; } for (int d = 0; d < 3 && g + d + 1 < 60; d++) t[d] = add(t[d], cmul(c_(x[2 * g], y[2 * g]), c_(x[2 * (g + d + 1)], y[2 * (g + d + 1)]))); }
            m = dmax(m / 56, 1e-20); four_ += mm / 56 / (m * m) / N; for (int d = 0; d < 3; d++) al[d] = add(al[d], times(t[d], 1 / (all / 60 + 1e-20) / N / (59 - d)));
        }
        s->C[c][0] = (float)((2 * 56 / 57. - four_) * sqrt(N * 14.)); s->C[c][1] = (float)sqrt(pw(al[0])); s->C[c][2] = (float)sqrt(dmax(pw(al[1]), pw(al[2])));
    }
}

/* seek_mid: an over that is already going on, sure at the end yn of y? */
static int find_mid(search *s, long yn, const mem_t *mem, find_t *o) {
    long e = yn / 2, a0 = e - LONGL - 3 * FR2; if (a0 < s->base) return 0;
    look(s, e); int j = -1;
    for (int c = 0; c < 13; c++) {
        const float *r = s->R[c], *k = s->C[c]; double d = r[0]; int good = d > 16.8 && s->full[c] >= FULL && (d > 25 || (k[0] > 0 && k[2] < .12 && k[1] < .45));
        /* places here count from the recording's start */
        if (mem && mem->has && !good) { double far_ = fabs(pymod(r[1] - mem->at / 2 + 360, 720) - 360); good = d > 6 && far_ <= 10 && fabs(r[2] - mem->tune) < 3 && (double)e < mem->until / 2; }
        if (good && (j < 0 || d > s->R[j][0])) j = c;
    }
    if (j < 0) return 0;
    int N = CFG_N[j]; long first = LONGL + 3 * FR2 - (N + 1) * FR2; if (first < 5) first = 5;
    long pl = imod((long)s->R[j][1] - a0, 720), f = (first - pl + FR2 - 1 + 720) / FR2 - 6;      /* rounded up */
    o->end = (double)e * 2; o->at = (double)(a0 + pl + f * FR2) * 2; o->tune = s->R[j][2]; o->share = s->R[j][3]; o->p0 = (int)imod(f, 6); return 1;
}
