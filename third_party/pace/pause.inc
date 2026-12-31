/* The callsign inside a pause: one ordinary frame whose 56 voice symbols carry it, the known symbols in their places. Part of pace.c.
   16 marker symbols tell the kind (0 callsign or first half of a long one, 1 second half, 2 grid square, 3 free), 40 symbols the 28 bits and their 12 check bits, coded 1:2 (K 7, 133 171), running round. Copies of one over add up. */
#define SURE 9.                     /* how much likelier than voice, natural log: the marker, or a frame that is known */
#define ALONE 30.                   /* a frame whose marker did not show it */
#define ENDS 10.                    /* the frames at the ends of an over together */
#define FIRST2 3.                   /* the marker in the first two frames of an over, where a callsign is likely */
#define KNOWN 8
typedef struct { cd y[56]; double d[80], all; } pframe;      /* a frame, weighted; its 80 soft bits; what voice would give */
typedef struct { double sum[4][80]; char part[2][8]; int has; unsigned id[KNOWN]; int kind[KNOWN], n; cd was[56]; double wc[56]; int before, k; pframe head[2], tail[2]; int nh, nt; double mark; } pause_t;

static int par7(int x) { x ^= x >> 4; x ^= x >> 2; x ^= x >> 1; return x & 1; }
static int mark_at(int i) { return i * 7 / 2 + 1; }
static cd mark(int kind, int i) { return cis(-M_PI * i * i / 16 + 2 * M_PI * kind * i / 4); }
static void data_at(int *o) { int n = 0, m = 0; for (int i = 0; i < 56; i++) if (m < 16 && i == mark_at(m)) m++; else o[n++] = i; }

static void pause_frame(int kind, unsigned n, cd *x) {
    uint64_t w = (uint64_t)n << 12 | check12(n); int s = 0, c[80], at[40]; for (int i = 5; i >= 0; i--) s = ((int)(w >> i & 1) << 6 | s) >> 1;
    for (int i = 0; i < 40; i++) { int r = (int)(w >> (39 - i) & 1) << 6 | s; c[2 * i * 27 % 80] = par7(r & 0133); c[(2 * i + 1) * 27 % 80] = par7(r & 0171); s = r >> 1; }
    data_at(at); for (int i = 0; i < 16; i++) x[mark_at(i)] = mark(kind, i);
    for (int i = 0; i < 40; i++) x[at[i]] = c_((1 - 2 * c[2 * i]) * sqrt(.5), (1 - 2 * c[2 * i + 1]) * sqrt(.5));
}
/* What goes out as number turn: the callsign's parts and the grid square in turn, a short callsign twice as often. 0: nothing to send. */
static int pause_pick(const char *call, const char *grid, long turn, int *kind, unsigned *n) {
    unsigned a[2], g[2]; int k = numbers(call, a), d = is_grid(grid) ? numbers(grid, g) : 0, m = k == 1 && d ? 2 : k; if (!(m + d)) return 0;
    int t = (int)(turn % (m + d)); *kind = t >= m ? 2 : k == 1 ? 0 : t; *n = t >= m ? g[0] : a[*kind]; return 1;
}
static double ln_i0(double x) {      /* natural log of the Bessel function I0, x >= 0 */
    if (x < 3.75) { double t = x / 3.75; t *= t; return log(1 + t * (3.5156229 + t * (3.0899424 + t * (1.2067492 + t * (.2659732 + t * (.0360768 + t * .0045813)))))); }
    double t = 3.75 / x; return x - .5 * log(x) + log(.39894228 + t * (.01328592 + t * (.00225319 + t * (-.00157565 + t * (.00916281 + t * (-.02057706 + t * (.02635537 + t * (-.01647633 + t * .00392377))))))));
}
static int pause_solve(const double *d, unsigned *num) {      /* three times round, the middle one counts */
    double m[64] = {0}, q[64]; unsigned char from[120][64];
    for (int i = 0; i < 120; i++) {
        const double *l = d + 2 * (i % 40); double top = -1e300;
        for (int t = 0; t < 64; t++) {                                         /* a state is the newest bit first: two ways in */
            double v[2]; for (int j = 0; j < 2; j++) { int r = t << 1 | j; v[j] = m[r & 63] + ((1 - 2 * par7(r & 0133)) * l[0] + (1 - 2 * par7(r & 0171)) * l[1]) / 2; }
            from[i][t] = v[1] > v[0]; q[t] = dmax(v[0], v[1]); top = dmax(top, q[t]);
        }
        for (int t = 0; t < 64; t++) m[t] = q[t] - top;
    }
    int s = 0; uint64_t w = 0; for (int t = 1; t < 64; t++) if (m[t] > m[s]) s = t;
    for (int i = 119; i >= 40; i--) { if (i < 80) w |= (uint64_t)(s >> 5) << (79 - i); s = (s << 1 | from[i][s]) & 63; }
    *num = (unsigned)(w >> 12); return check12(*num) == (w & 4095);
}
static void pause_new(pause_t *p) { memset(p, 0, sizeof *p); }

static double pause_like(const pframe *f, int kind, unsigned n) { cd x[56]; double v = -f->all; pause_frame(kind, n, x); for (int i = 0; i < 56; i++) v += cmul(x[i], f->y[i]).re; return v; }
static int pause_known(const pause_t *p, const pframe *f) { for (int i = 0; i < p->n; i++) if (pause_like(f, p->kind[i], p->id[i]) > SURE) return 1; return 0; }

/* A number was read. text: a callsign or grid square that is whole with it. */
static void pause_found(pause_t *p, int k, unsigned n, char *text) {
    char t[12]; int what = words(n, t); for (int i = 0; i < p->n; i++) if (p->kind[i] == k && p->id[i] == n) return;
    if (!(k == 0 && (what == CALL || what == FIRST4)) && !(k == 1 && what == LAST4) && !(k == 2 && what == GRID)) return;      /* no such thing is sent: read wrong */
    if (p->n < KNOWN) { p->kind[p->n] = k; p->id[p->n++] = n; }
    if (k == 2 || what == CALL) { strcpy(text, t); return; }
    snprintf(p->part[k], sizeof p->part[k], "%.4s", t); p->has |= 1 << k; if (p->has == 3) { char s[24]; snprintf(s, sizeof s, "%-4s%s", p->part[0], p->part[1]); tidy(s, text, 12); }
}
static int pause_have(const pause_t *p, int k, unsigned n) { for (int i = 0; i < p->n; i++) if (p->kind[i] == k && p->id[i] == n) return 1; return 0; }

/* Frames where copies are expected, first, second (, first, second): all the same number, or two halves by turns. */
static void pause_places(pause_t *p, const pframe *const *f, int m, char *text) {
    for (int way = 0; way < 3; way++) {
        int k = way == 2, step = way ? 2 : 1; double d[80], v = 0; unsigned n; memcpy(d, p->sum[k], sizeof d);
        for (int j = k; j < m; j += step) for (int i = 0; i < 80; i++) d[i] += f[j]->d[i];
        if (!pause_solve(d, &n) || pause_have(p, k, n)) continue;
        for (int j = k; j < m; j += step) v += pause_like(f[j], k, n);
        if (v > ENDS) pause_found(p, k, n, text);
    }
}
/* The over is done: its last two frames, then with the first two. */
static void pause_end(pause_t *p, char *text) {
    const pframe *f[4]; text[0] = 0; if (p->k >= 4 && p->nt == 2) { int h = p->nh == 2 ? 2 : 0; f[0] = &p->tail[0]; f[1] = &p->tail[1]; pause_places(p, f, 2, text); if (h) { f[2] = f[0]; f[3] = f[1]; f[0] = &p->head[0]; f[1] = &p->head[1]; pause_places(p, f, 4, text); } }
    p->k = p->nh = p->nt = 0;
}

static int pause_is(pause_t *p, const pframe *f, int head, char *text) {
    double mk[4]; int k = 0; unsigned n;
    for (int q = 0; q < 4; q++) { mk[q] = 0; for (int i = 0; i < 16; i++) { int j = mark_at(i); mk[q] += cmul(mark(q, i), f->y[j]).re - ln_i0(sqrt(pw(f->y[j]))); } if (mk[q] > mk[k]) k = q; }
    p->mark = mk[k];
    if (mk[k] >= (head ? FIRST2 : SURE)) {
        for (int i = 0; i < 80; i++) p->sum[k][i] += f->d[i];
        if ((pause_solve(p->sum[k], &n) && pause_like(f, k, n) >= SURE) || (pause_solve(f->d, &n) && pause_like(f, k, n) >= SURE)) pause_found(p, k, n, text);
        return 1;
    }
    if (pause_known(p, f)) return 1;                                           /* read once, the whole frame is known: found on weaker signals too */
    k = 0; for (int q = 1; q < 3; q++) if (mk[q] > mk[k]) k = q;
    for (int q = 0; q < 3; q++) {                                              /* the marker did not show it, perhaps the whole frame does */
        int any = 0; for (int i = 0; i < 80; i++) any |= p->sum[q][i] != 0; if (!any && q != k) continue;
        for (int two = 0; two <= any; two++) {
            double d[80]; for (int i = 0; i < 80; i++) d[i] = f->d[i] + (two ? p->sum[q][i] : 0);
            if (pause_solve(d, &n) && pause_like(f, q, n) > ALONE) { for (int i = 0; i < 80; i++) p->sum[q][i] += f->d[i]; pause_found(p, q, n, text); return 1; }
        }
    }
    if (head && p->k == 2) { const pframe *g[2] = {&p->head[0], &p->head[1]}; pause_places(p, g, 2, text); return pause_known(p, f); }
    return 0;
}

/* A frame of the over: was it one of these? Then it becomes the quiet frame before it once more. start: the over was found by its start, its first frame is known. text: a callsign or grid square read from it for the first time in this over, or "". */
static int pause_look(pause_t *p, cd *z, double *c, int start, char *text) {
    pframe f; double e[80]; int at[40], head = start && p->k < 2, is; text[0] = 0; f.all = 0; data_at(at);
    for (int i = 0; i < 56; i++) { f.y[i] = times(z[i], 2 * (1 + dmin(pow(10, c[i]), 30))); f.all += ln_i0(sqrt(pw(f.y[i]))); }
    for (int i = 0; i < 40; i++) { e[2 * i] = clip(sqrt(2) * f.y[at[i]].re, -30, 30); e[2 * i + 1] = clip(sqrt(2) * f.y[at[i]].im, -30, 30); }
    for (int i = 0; i < 80; i++) f.d[i] = e[i * 27 % 80];
    p->k++; if (head) p->head[p->nh++] = f; if (p->nt == 2) { p->tail[0] = p->tail[1]; p->nt = 1; } p->tail[p->nt++] = f; is = pause_is(p, &f, head, text);
    if (is) for (int i = 0; i < 56; i++) { z[i] = p->before ? p->was[i] : c_(0, 0); c[i] = p->before ? p->wc[i] : -2; }
    memcpy(p->was, z, sizeof p->was); memcpy(p->wc, c, sizeof p->wc); p->before = 1; return is;
}
