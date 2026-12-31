/* The callsign: bursts of 15 chirps of 32 symbols, each moved round by one of 16 steps; 28 bits and 12 to check, 10 values made 15 by a Reed-Solomon code. Part of pace.c. */
#define NC 15
#define ND 32
#define CLEN (NC * ND)
#define USUAL 262177560u            /* 37 x 36 x 10 x 27^3 usual callsigns; then the parts of long ones, grid squares; the rest is free for later kinds */
#define PART 2085136u               /* 38^4 */
static const char A37[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", A27[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ", A38[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/";
static const unsigned char GEXP[15] = {1, 2, 4, 8, 3, 6, 12, 11, 5, 10, 7, 14, 15, 13, 9}, GLOG[16] = {0, 0, 1, 4, 2, 8, 5, 10, 3, 14, 9, 7, 6, 13, 11, 12};
static int gmul(int a, int b) { return a && b ? GEXP[(GLOG[a] + GLOG[b]) % 15] : 0; }
static int point(int i, int j) { return GEXP[i * j % 15]; }
static int within(char c, char a, char b) { return c >= a && c <= b; }
static int is_grid(const char *t) { return strlen(t) == 4 && within(t[0], 'A', 'R') && within(t[1], 'A', 'R') && within(t[2], '0', '9') && within(t[3], '0', '9'); }
static unsigned number(const char *s, const char *set, int n) { unsigned v = 0; for (int i = 0; i < n; i++) v = v * (unsigned)strlen(set) + (unsigned)(strchr(set, s[i]) - set); return v; }

/* Capitals, no spaces around. */
static void tidy(const char *s, char *o, size_t n) { size_t k = 0; if (s) { while (*s == ' ') s++; for (; *s && k + 1 < n; s++) o[k++] = within(*s, 'a', 'z') ? (char)(*s - 32) : *s; while (k && o[k - 1] == ' ') k--; } o[k] = 0; }

static int usual(const char *q) {      /* one or two characters, a digit, up to three letters */
    size_t n = strlen(q); if (n < 4 || n > 6 || !(q[0] == ' ' || within(q[0], '0', '9') || within(q[0], 'A', 'Z')) || !(within(q[1], '0', '9') || within(q[1], 'A', 'Z')) || !within(q[2], '0', '9')) return 0;
    for (size_t i = 3; i < n; i++) if (!within(q[i], 'A', 'Z')) return 0;
    return 1;
}
/* The numbers of a callsign's or grid square's bursts, the one nearest to the start chirps first; how many, 0 if it cannot be sent. */
static int numbers(const char *c, unsigned *o) {
    size_t n = strlen(c); if (n > 11) return 0;
    if (is_grid(c)) { o[0] = USUAL + 2 * PART + ((unsigned)(c[0] - 'A') * 18 + (unsigned)(c[1] - 'A')) * 100 + (unsigned)(c[2] - '0') * 10 + (unsigned)(c[3] - '0'); return 1; }
    for (int t = 0; t < 2; t++) {
        char q[14]; snprintf(q, sizeof q, "%s%s", t ? " " : "", c); if (!usual(q)) continue;
        char s[7] = "      "; memcpy(s, q, strlen(q));
        o[0] = ((number(s, A37, 1) * 36 + number(s + 1, A37 + 1, 1)) * 10 + (unsigned)(s[2] - '0')) * 19683 + number(s + 3, A27, 3); return 1;
    }
    if (n < 3 || n > 8) return 0;
    for (size_t i = 0; i < n; i++) if (!(within(c[i], '0', '9') || within(c[i], 'A', 'Z') || c[i] == '/')) return 0;
    char s[9] = "        "; memcpy(s, c, n); o[0] = USUAL + number(s, A38, 4); o[1] = USUAL + PART + number(s + 4, A38, 4); return 2;
}
static void letters(unsigned n, const char *set, int k, char *o) { unsigned b = (unsigned)strlen(set); for (o[k] = 0; k > 0; n /= b) o[--k] = set[n % b]; }
enum { OTHER, CALL, FIRST4, LAST4, GRID };
static int words(unsigned n, char *o) {      /* what a number means; OTHER: a kind of a later version, nothing to say about it */
    char s[8]; o[0] = 0;
    if (n < USUAL) { letters(n % 19683, A27, 3, s + 3); n /= 19683; s[2] = (char)('0' + n % 10); n /= 10; s[1] = A37[1 + n % 36]; s[0] = A37[n / 36]; tidy(s, o, 8); return CALL; }
    n -= USUAL; if (n < 2 * PART) { letters(n % PART, A38, 4, o); return n / PART ? LAST4 : FIRST4; }
    n -= 2 * PART; if (n >= 32400) return OTHER;
    o[0] = (char)('A' + n / 1800); o[1] = (char)('A' + n / 100 % 18); o[2] = (char)('0' + n / 10 % 10); o[3] = (char)('0' + n % 10); o[4] = 0; return GRID;
}
static unsigned check12(unsigned n) { uint64_t r = (uint64_t)n << 12; for (int i = 39; i > 11; i--) if (r >> i & 1) r ^= (uint64_t)0x180F << (i - 12); return (unsigned)r ^ 0x5A3; }
static void burst(unsigned n, cd *o) {
    uint64_t w = (uint64_t)n << 12 | check12(n);
    for (int b = 0; b < NC; b++) { int v = 0; for (int j = 0; j < 10; j++) v ^= gmul(point(b, j), (int)(w >> 4 * j & 15)); for (int i = 0; i < ND; i++) { const double *u = UP32[imod(i - 2 * v, ND)]; o[b * ND + i] = c_(u[0], u[1]); } }
}

/* w[chirp][step]: how strongly each step was seen; h the same for each arrival, 0 if not given. The 10 surest chirps fix a word, so do they with the second best guess in any of them; the word that explains all 15 best is then checked.
   -> 1 and the number if the check is right; margin: how much better than the second best; v: the word. */
static int solve(double w[NC][16], double h[NC][16][20], unsigned *num, double *margin, int *v) {
    int o[NC][16], at[NC], M[10][20];
    for (int b = 0; b < NC; b++) { for (int s = 0; s < 16; s++) o[b][s] = s; for (int s = 0; s < 4; s++) for (int q = 15; q > s; q--) if (w[b][o[b][q]] > w[b][o[b][q - 1]]) { int t = o[b][q]; o[b][q] = o[b][q - 1]; o[b][q - 1] = t; } at[b] = b; }
#define EDGE(b) (w[b][o[b][0]] - w[b][o[b][1]])
    for (int i = 0; i < 10; i++) for (int q = NC - 1; q > i; q--) if (EDGE(at[q]) > EDGE(at[q - 1])) { int t = at[q]; at[q] = at[q - 1]; at[q - 1] = t; }
    for (int i = 0; i < 10; i++) for (int j = 0; j < 20; j++) M[i][j] = j < 10 ? point(at[i], j) : j - 10 == i;
    for (int i = 0; i < 10; i++) {
        int p = i; while (p < 9 && !M[p][i]) p++;
        for (int j = 0; j < 20; j++) { int t = M[i][j]; M[i][j] = M[p][j]; M[p][j] = t; }
        int inv = GEXP[(15 - GLOG[M[i][i]]) % 15]; for (int j = 0; j < 20; j++) M[i][j] = gmul(M[i][j], inv);
        for (int r = 0; r < 10; r++) if (r != i && M[r][i]) { int f = M[r][i]; for (int j = 0; j < 20; j++) M[r][j] ^= gmul(M[i][j], f); }
    }
    double top = -1, second = -1; int best[10] = {0}, bv[NC] = {0};
    for (int pass = 0; pass < 2; pass++) for (int t = 0; t < 1044; t++) {      /* first the best word, then the best other one */
        int c[10], u[NC]; double q = 0; memset(c, 0, sizeof c);
        for (int i = 0; i < 10; i++) { int g = t < 1024 ? t >> (9 - i) & 1 : (t - 1024) / 2 == i ? 2 + (t - 1024) % 2 : 0, x = o[at[i]][g]; for (int j = 0; j < 10; j++) c[j] ^= gmul(M[j][10 + i], x); }
        for (int b = 0; b < NC; b++) { u[b] = 0; for (int j = 0; j < 10; j++) u[b] ^= gmul(point(b, j), c[j]); }
        if (!h) for (int b = 0; b < NC; b++) q += w[b][u[b]];
        else for (int l = 0; l < 20; l++) { double s = -NC; for (int b = 0; b < NC; b++) s += h[b][u[b]][l]; if (s > 0) q += s * s; }
        if (!pass) { if (q > top) { top = q; memcpy(best, c, sizeof c); memcpy(bv, u, sizeof u); } }
        else if (q > second && memcmp(u, bv, sizeof u)) second = q;
    }
    uint64_t n = 0; for (int i = 9; i >= 0; i--) n = n << 4 | (uint64_t)best[i];
    memcpy(v, bv, sizeof bv); *margin = (top - dmax(second, 0)) / (top + 1e-9); *num = (unsigned)(n >> 12); return check12(*num) == (n & 4095);
}

/* The burst whose first symbol is number first; known: the two chirps near by, their first symbol at a. off, f: the over's timing and tuning. */
static int read_burst(const over *o, double first, double a, const double (*known_)[2], double off, double f, unsigned *num) {
    double p[20] = {0}, r[NC][2][ND], all[NC * 2 * ND], h[NC][16][20], w[NC][16], best = -1; cd z[80]; int found = 0;
    for (int c = 0; c < 2; c++) {                                              /* half symbols: arrivals from 7 ms before the place to 12 ms after */
        double e[20], t[20];
        for (int s = 0; s < 2; s++) { sym(o, a + 60 * c - 4 + .5 * s, 70, off, f, 0, z); for (int l = 0; l < 20; l++) if (((l - 7) & 1) == s) { int d = (l - 7 - s) / 2 + 4; cd x = c_(0, 0); for (int j = 0; j < 60; j++) x = add(x, cmul(c_(known_[60 * c + j][0], known_[60 * c + j][1]), z[d + j])); e[l] = t[l] = pw(x) / 60; } }
        double m = median(t, 20); for (int l = 0; l < 20; l++) p[l] += dmax(e[l] - m, 0);
    }
    int n = 0; for (int b = 0; b < NC; b++) for (int s = 0; s < 2; s++) { sym(o, first + b * ND + .5 * s, ND, off, f, 0, z); for (int q = 0; q < ND; q++) { cd x = c_(0, 0); for (int j = 0; j < ND; j++) { const double *u = UP32[(j - q) & 31]; x = add(x, cmul(c_(u[0], u[1]), z[j])); } r[b][s][q] = all[n++] = pw(x) * ND; } }
    double one = median(all, n) / .693 + 1e-20;                                /* noise 1 */
    for (int b = 0; b < NC; b++) for (int v = 0; v < 16; v++) for (int l = 0; l < 20; l++) { int s = (l - 7) & 1; h[b][v][l] = r[b][s][(2 * v + (l - 7 - s) / 2) & 31] / one; }
    for (int it = 0; it < 3; it++) {                                           /* the path from the known chirps, then from the burst itself */
        double g[20], big = 0, s = 1e-20, m; int v[NC]; unsigned k; for (int l = 0; l < 20; l++) big = dmax(big, p[l]);
        for (int l = 0; l < 20; l++) s += g[l] = dmax(p[l] - .05 * big, 0);
        for (int b = 0; b < NC; b++) for (int q = 0; q < 16; q++) { w[b][q] = 0; for (int l = 0; l < 20; l++) w[b][q] += h[b][q][l] * g[l] / s; }
        if (solve(w, h, &k, &m, v) && m > best) { best = m; *num = k; found = 1; }
        for (int l = 0; l < 20; l++) { p[l] = -NC; for (int b = 0; b < NC; b++) p[l] += h[b][v[b]][l]; p[l] = dmax(p[l], 0); }
    }
    return found;
}

/* The callsign or grid square sent before an over's start chirps, or after its closing ones -> text or "". */
static void called(const over *o, int start, char *out) {
    double a = start ? 0 : (double)((o->k + 1 + C0) * FR), f = start ? 0 : o->f, off = start ? 0 : o->off; char got[2][12]; int n = 0; out[0] = 0;
    for (int b = 0; b < 2; b++) {
        double i = start ? a - (b + 1) * CLEN : a + 2 * NP + b * CLEN; unsigned k; char t[12]; int what;
        if ((o->at + i) * OS < 8 || (o->at + i + CLEN + 6) * OS > (double)o->y->n) break;
        if (!read_burst(o, i, a, start ? CHIRP : END, off, f, &k)) break;
        what = words(k, t); if (!b && (what == CALL || what == GRID)) { strcpy(out, t); return; }
        if (what != (b ? LAST4 : FIRST4)) break;
        strcpy(got[n++], t);
    }
    if (n == 2) { char s[24]; snprintf(s, sizeof s, "%.4s%.4s", got[0], got[1]); tidy(s, out, 12); }
}

/* After closing chirps and a callsign the same station may go right on, with start chirps: where they would be is known to the sample. */
static int again(const over *o, start_t *g) {
    double a = (double)((o->k + 1 + C0) * FR + 2 * NP), top = -1;
    for (int n = 1; n < 3; n++) {
        double i = a + n * CLEN; int l; if ((o->at + i + 2 * NP - 1 + 6) * OS > (double)o->y->n) break;
        double q = both(o, i, CHIRP, &l); if (q > 16 && q > top) { top = q; g->a = (o->at + i + o->off) * OS; g->tune = o->f0 + o->f; g->share = clip(q / (2 * NP), .05, .97); g->num = 99; }
    }
    return top > 0;
}
