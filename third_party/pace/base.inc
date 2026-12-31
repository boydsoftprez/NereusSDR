/* Small things: complex numbers, sums, Fourier transform, medians. Part of pace.c. */
typedef struct { double re, im; } cd;
static cd c_(double a, double b) { cd z; z.re = a; z.im = b; return z; }
static cd cis(double p) { return c_(cos(p), sin(p)); }
static cd mul(cd a, cd b) { return c_(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re); }
static cd cmul(cd a, cd b) { return c_(a.re * b.re + a.im * b.im, a.re * b.im - a.im * b.re); }     /* conj(a) b */
static cd add(cd a, cd b) { return c_(a.re + b.re, a.im + b.im); }
static cd times(cd a, double s) { return c_(a.re * s, a.im * s); }
static double pw(cd a) { return a.re * a.re + a.im * a.im; }
static double dmax(double a, double b) { return a > b ? a : b; }
static double dmin(double a, double b) { return a < b ? a : b; }
static double clip(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double pymod(double a, double b) { double r = fmod(a, b); return r < 0 ? r + b : r; }
static long imod(long a, long b) { long r = a % b; return r < 0 ? r + b : r; }

/* Several running sums side by side, so that the compiler can use the processor's vector instructions. */
#define LANES 16

/* a real filter over a complex signal */
static void fir(const float *restrict re, const float *restrict im, const float *restrict h, int n, float *or_, float *oi) {
    float a[LANES] = {0}, b[LANES] = {0}, x = 0, y = 0; int i = 0;
    for (; i + LANES <= n; i += LANES) for (int j = 0; j < LANES; j++) { a[j] += re[i + j] * h[i + j]; b[j] += im[i + j] * h[i + j]; }
    for (int j = 0; j < LANES; j++) { x += a[j]; y += b[j]; }
    for (; i < n; i++) { x += re[i] * h[i]; y += im[i] * h[i]; }
    *or_ = x; *oi = y;
}

/* the four products of two complex rows: rr, ii, ri, ir */
static void four(const float *restrict ar, const float *restrict ai, const float *restrict br, const float *restrict bi, int n, float o[4]) {
    float a[LANES] = {0}, b[LANES] = {0}, c[LANES] = {0}, d[LANES] = {0}; int i = 0; o[0] = o[1] = o[2] = o[3] = 0;
    for (; i + LANES <= n; i += LANES) for (int j = 0; j < LANES; j++) {
        a[j] += ar[i + j] * br[i + j]; b[j] += ai[i + j] * bi[i + j]; c[j] += ar[i + j] * bi[i + j]; d[j] += ai[i + j] * br[i + j];
    }
    for (int j = 0; j < LANES; j++) { o[0] += a[j]; o[1] += b[j]; o[2] += c[j]; o[3] += d[j]; }
    for (; i < n; i++) { o[0] += ar[i] * br[i]; o[1] += ai[i] * bi[i]; o[2] += ar[i] * bi[i]; o[3] += ai[i] * br[i]; }
}

/* Two numbers at a time where the compiler has vectors (GCC, Clang), one otherwise. */
#if defined(__GNUC__) || defined(__clang__)
typedef double v2_t __attribute__((vector_size(16), aligned(8), may_alias));
#define VN 2
#define ALL(v) ((v)[0] + (v)[1])
#else
typedef double v2_t;
#define VN 1
#define ALL(v) (v)
#endif
#define AT(p, i) (*(const v2_t *)((p) + (i)))

/* sum of a conj(b) */
static cd dotc(const double *restrict ar, const double *restrict ai, const double *restrict br, const double *restrict bi, int n) {
    v2_t r0 = {0}, r1 = r0, r2 = r0, r3 = r0, s0 = r0, s1 = r0, s2 = r0, s3 = r0; int i = 0;
    for (; i + 4 * VN <= n; i += 4 * VN) {
        v2_t a = AT(ar, i), b = AT(ai, i), c = AT(br, i), d = AT(bi, i); r0 += a * c; r0 += b * d; s0 += b * c; s0 -= a * d;
        a = AT(ar, i + VN); b = AT(ai, i + VN); c = AT(br, i + VN); d = AT(bi, i + VN); r1 += a * c; r1 += b * d; s1 += b * c; s1 -= a * d;
        a = AT(ar, i + 2 * VN); b = AT(ai, i + 2 * VN); c = AT(br, i + 2 * VN); d = AT(bi, i + 2 * VN); r2 += a * c; r2 += b * d; s2 += b * c; s2 -= a * d;
        a = AT(ar, i + 3 * VN); b = AT(ai, i + 3 * VN); c = AT(br, i + 3 * VN); d = AT(bi, i + 3 * VN); r3 += a * c; r3 += b * d; s3 += b * c; s3 -= a * d;
    }
    r0 += r1 + r2 + r3; s0 += s1 + s2 + s3; double x = ALL(r0), y = ALL(s0);
    for (; i < n; i++) { x += ar[i] * br[i] + ai[i] * bi[i]; y += ai[i] * br[i] - ar[i] * bi[i]; }
    return c_(x, y);
}

/* sums of a real row with two others */
static cd dot2(const double *restrict v, const double *restrict re, const double *restrict im, int n) {
    v2_t r0 = {0}, r1 = r0, r2 = r0, r3 = r0, s0 = r0, s1 = r0, s2 = r0, s3 = r0; int i = 0;
    for (; i + 4 * VN <= n; i += 4 * VN) {
        v2_t a = AT(v, i), b = AT(v, i + VN), c = AT(v, i + 2 * VN), d = AT(v, i + 3 * VN);
        r0 += a * AT(re, i); s0 += a * AT(im, i); r1 += b * AT(re, i + VN); s1 += b * AT(im, i + VN); r2 += c * AT(re, i + 2 * VN); s2 += c * AT(im, i + 2 * VN); r3 += d * AT(re, i + 3 * VN); s3 += d * AT(im, i + 3 * VN);
    }
    r0 += r1 + r2 + r3; s0 += s1 + s2 + s3; double x = ALL(r0), y = ALL(s0);
    for (; i < n; i++) { x += v[i] * re[i]; y += v[i] * im[i]; }
    return c_(x, y);
}

/* z += (a + jb) y, four rows y at a time into one */
static void add4(double *restrict zr, double *restrict zi, const double *const *yr, const double *const *yi, const double *a, const double *b, int n) {
    for (int j = 0; j < n; j++) {
        double x = zr[j], y = zi[j];
        x += a[0] * yr[0][j]; x -= b[0] * yi[0][j]; y += a[0] * yi[0][j]; y += b[0] * yr[0][j]; x += a[1] * yr[1][j]; x -= b[1] * yi[1][j]; y += a[1] * yi[1][j]; y += b[1] * yr[1][j];
        x += a[2] * yr[2][j]; x -= b[2] * yi[2][j]; y += a[2] * yi[2][j]; y += b[2] * yr[2][j]; x += a[3] * yr[3][j]; x -= b[3] * yi[3][j]; y += a[3] * yi[3][j]; y += b[3] * yr[3][j];
        zr[j] = x; zi[j] = y;
    }
}

/* ---- Fourier transform of any length made of 2, 3, 5; 4 at a time where it goes */
#define FFT_MAX 8192
typedef struct { int n; cd *w; } fft;
static int fft_open(fft *f, int n) {
    f->n = n; f->w = malloc(sizeof(cd) * (size_t)n); if (!f->w) return 0;
    for (int i = 0; i < n; i++) f->w[i] = cis(-2 * M_PI * i / n);
    return 1;
}
static void fft_part(const fft *f, const cd *in, cd *out, int n, int step) {
    if (n == 1) { out[0] = in[0]; return; }
    int p = n % 4 == 0 ? 4 : n % 2 == 0 ? 2 : n % 3 == 0 ? 3 : 5, m = n / p, s = f->n / n; const cd *w = f->w;
    for (int q = 0; q < p; q++) fft_part(f, in + q * step, out + q * m, m, step * p);
    for (int k = 0; k < m; k++) {
        cd t[5]; t[0] = out[k]; for (int q = 1; q < p; q++) t[q] = mul(out[k + q * m], w[q * k * s]);
        if (p == 4) {
            cd a = add(t[0], t[2]), b = c_(t[0].re - t[2].re, t[0].im - t[2].im), c = add(t[1], t[3]), d = c_(t[1].im - t[3].im, t[3].re - t[1].re);      /* d = -j (t1 - t3) */
            out[k] = add(a, c); out[k + m] = add(b, d); out[k + 2 * m] = c_(a.re - c.re, a.im - c.im); out[k + 3 * m] = c_(b.re - d.re, b.im - d.im);
        } else if (p == 2) { out[k] = add(t[0], t[1]); out[k + m] = c_(t[0].re - t[1].re, t[0].im - t[1].im); }
        else for (int r = 0; r < p; r++) { cd z = t[0]; for (int q = 1; q < p; q++) z = add(z, mul(t[q], w[(q * r % p) * (f->n / p)])); out[k + r * m] = z; }
    }
}
static void fft_go(const fft *f, const cd *in, cd *out) { fft_part(f, in, out, f->n, 1); }
static void fft_back(const fft *f, cd *in, cd *out) {      /* unscaled; in is spoilt */
    for (int i = 0; i < f->n; i++) in[i].im = -in[i].im;
    fft_part(f, in, out, f->n, 1);
    for (int i = 0; i < f->n; i++) out[i].im = -out[i].im;
}

/* the k-th smallest; a is stirred */
static double kth(double *a, int n, int k) {
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        double p = a[lo + (hi - lo) / 2]; int i = lo, j = hi;
        while (i <= j) {
            while (a[i] < p) i++;
            while (a[j] > p) j--;
            if (i <= j) { double t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; }
        }
        if (k <= j) hi = j; else if (k >= i) lo = i; else break;
    }
    return a[k];
}
static double median(double *a, int n) { double b = kth(a, n, n / 2); return n % 2 ? b : (b + kth(a, n, n / 2 - 1)) / 2; }

/* np.interp for a table with even steps, first place x0 */
static double interp(double x, double x0, double step, const double *y, int n) {
    double t = (x - x0) / step; if (t <= 0) return y[0]; if (t >= n - 1) return y[n - 1];
    int i = (int)t; t -= i; return y[i] + t * (y[i + 1] - y[i]);
}
