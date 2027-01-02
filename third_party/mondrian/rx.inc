/* Mondrian receiver: streaming acquisition, tracking, equalizer, station ID.
 * Included by mondrian.c. */

#define RX_TAPS 65
#ifndef CR_PILOT
#define CR_PILOT 1
#endif
#ifndef CR_SYM
#define CR_SYM 1
#endif
#ifndef CR_BLANK
#define CR_BLANK 1
#endif
#ifndef CR_HIT
#define CR_HIT 4.0f
#endif
#ifndef CR_MARGIN
#define CR_MARGIN 0.3f
#endif
#ifndef CR_CLIP
#define CR_CLIP 6.0f
#endif
#define RX_CAP (40 * FRAME)       /* complex sample buffer */
#define DF_HZ 50.0
#ifndef RETUNE_ON
#define RETUNE_ON 1
#endif
#ifndef RETUNE_SIGN
#define RETUNE_SIGN 1
#endif
#define ACQ_FRAMES 16             /* longest acquisition window, 1.92 s: for weak and fading signals */
#define ACQ_KEEP 8                /* of that window, only this much is decoded at the lock */
/* A new signal is looked for in windows of 2, 4, 8 and 16 frames. The short ones
 * find a good signal quickly; they see fewer pilots, so noise alone reaches
 * higher, and they need a higher peak to be believed. */
#define ACQ_STEP (FRAME / 2)      /* look every 60 ms while unlocked */
#ifndef ACQ_T2
#define ACQ_T2 18.0f
#endif
/* While locked the receiver keeps looking with the shortest window. A strong
 * signal whose frames start somewhere else, seen twice running, is a new
 * transmission (the old one was cut off without its end marker): move to it. */
#define JUMP_TOL 48               /* samples: closer than this is the signal we already have */
/* A lock from a short window rests on one pair of pilots, and with fading
 * paths a few ms apart that can put the frequency a carrier or more off. So
 * the long window is run again once it fits inside the new signal, and if it
 * disagrees about the frequency, it wins. */
#define VERIFY_TRIES 8
#define VERIFY_FRAMES 8           /* the window that checks a lock from 2 or 4 frames: 16 would leave a wrong one for a second more */
#ifndef ACQ_T4
#define ACQ_T4 12.0f
#endif
/* Noise alone stays under 5.5 with 8 frames and 3.5 with 16. Both are kept at
 * 9.0, a margin against other signals with pilots built like these. */
#define ACQ_T8 9.0f
#define PERIOD (2 * FRAME)
#define ADV 4                     /* FFT window starts 0.5 ms early */
#define ACQ_THRESHOLD MONDRIAN_SEARCH_THRESHOLD   /* pilot metric, peak over mean */
#define LOST_DB -8.5f
#define LOST_FRAMES 12            /* frames of no signal before giving up */
#define KAPPA ((NFFT / (float)NC) / 50.0f)
#define ESN0_PER_SNR (3000.0f * NFFT / FS / NC)

#include "notch.inc"

typedef struct {
    notch_t notch;                /* takes steady carriers out of the input */
    cpx fir[RX_TAPS];
    float hist[RX_TAPS];
    cpx *buf;                     /* band-passed analytic signal */
    long base;                    /* absolute index of buf[0] */
    int len;
    cpx ptime[2][NFFT];           /* pilots in the time domain */
    float *metric;                /* 2 x PERIOD */

    int sync, lost, frame, have_prev;
    float pilot;                  /* latest pilot alone: signal over noise, linear */
    int hit, hits, prev_hit;      /* static crash on the latest pilot, how many running, and on the one before */
    float last_now, lvl, blk, blks[15];
    int blk_n;
    float usual, vol, avg;        /* see rx_gate() */
    long watch_at, w_fstart;      /* the long window while locked, see rx_watch() */
    double w_fo;
    int w_n, verify_n;
    int gone, silent, mute;
    long fstart;                  /* absolute index where the current frame starts */
    long last_search;
    int searches;
    long fresh;                   /* a search window may not start before this: older signal is spent */
    long last_probe, cand_fstart, prev_cand;
    double cand_fo;
    int probe_n;
    long verify_at;               /* run the long window again once the buffer reaches this */
    int verify_left;
    double fo, nco_ph;
    long nco_n;
    float s2, sig;
    cpx Hprev[NC];
    float prof[64];               /* smoothed delay profile, taps -12..51 */
    float early[64];              /* the same, unsmoothed, taps -40..23: is there a path before the window? */
    int early_n;
    int slip_votes, ended, bad, bad_n, cp_n, far;
    double cp_re, cp_im, cp_last;
    float prof2[2][64];           /* delay profile seen by each pilot chirp */

    float id_acc[ID_BLOCK];
    long id_n;
    float data_hist[MONDRIAN_DATA_HIST];   /* newest soft bits of the slow data channel, as a ring */
    float prof_now[MONDRIAN_IMPULSE_POINTS];   /* delay profile of the latest pilot alone */
    float acq[MONDRIAN_SEARCH_POINTS];         /* last search: pilot correlation across one frame pair */
    long acq_serial;
    char call[12], grid[8];
    float scope[ND * NC * 2];     /* last frame's equalized symbols */
    float car_snr[NC];            /* per-carrier SNR, dB */
} rx_t;

static void rx_open(mondrian_t *m) {
    rx_t *r = calloc(1, sizeof *r);
    m->rx = r;
    r->buf = malloc(sizeof(cpx) * RX_CAP);
    r->metric = malloc(sizeof(float) * 2 * PERIOD);
    /* complex band-pass centred on 1500 Hz, +-1450 Hz: analytic signal */
    for (int i = 0; i < RX_TAPS; i++) {
        double n = i - (RX_TAPS - 1) / 2.0, a = 2.0 * i / (RX_TAPS - 1) - 1.0, fc = 1450.0;
        double lp = n == 0 ? 2 * fc / FS : sin(2 * M_PI * fc / FS * n) / (M_PI * n);
        lp *= bessel_i0(3.0 * sqrt(1 - a * a)) / bessel_i0(3.0);
        r->fir[i].re = (float)(2 * lp * cos(2 * M_PI * 1500.0 / FS * n));
        r->fir[i].im = (float)(2 * lp * sin(2 * M_PI * 1500.0 / FS * n));
    }
    for (int root = 0; root < 2; root++) {
        cpx F[NFFT];
        memset(F, 0, sizeof F);
        memcpy(F + K0, m->pilot[root], sizeof(cpx) * NC);
        fft_inv(&m->f160, F, r->ptime[root]);
    }
    mondrian_rx_reset(m);
}

static void rx_close(mondrian_t *m) {
    rx_t *r = m->rx;
    free(r->buf); free(r->metric); free(r);
}

void mondrian_rx_reset(mondrian_t *m) {
    rx_t *r = m->rx;
    memset(r->hist, 0, sizeof r->hist); memset(&r->notch, 0, sizeof r->notch); r->lvl = 1e9f; r->blk = 0; r->blk_n = 0; memset(r->blks, 0, sizeof r->blks);
    r->base = 0; r->len = 0;
    r->sync = 0; r->lost = 0; r->last_search = 0; r->fresh = 0; r->searches = 0; r->last_probe = 0; r->probe_n = 0; r->verify_left = 0;
    r->id_n = 0; memset(r->id_acc, 0, sizeof r->id_acc);
    r->call[0] = r->grid[0] = 0;
    dec_reset(m);
}

void mondrian_rx_status(const mondrian_t *m, mondrian_status_t *st) {
    const rx_t *r = m->rx;
    memset(st, 0, sizeof *st);
    st->sync = r->sync;
    st->freq_offset = (float)r->fo;
    st->snr_db = r->sync ? 10.0f * log10f(fmaxf((r->sig - r->s2) / r->s2, 1e-3f) / ESN0_PER_SNR) : -99.0f;
    memcpy(st->callsign, r->call, sizeof st->callsign);
    memcpy(st->grid, r->grid, sizeof st->grid);
}

int mondrian_rx_scope(const mondrian_t *m, float *iq, float *carrier_snr_db) {
    const rx_t *r = m->rx;
    if (!r->sync) return 0;
    if (iq) memcpy(iq, r->scope, sizeof r->scope);
    if (carrier_snr_db) memcpy(carrier_snr_db, r->car_snr, sizeof r->car_snr);
    return ND * NC;
}

int mondrian_rx_impulse(const mondrian_t *m, float *power) {
    const rx_t *r = m->rx;
    if (!r->sync) return 0;
    memcpy(power, r->prof_now, sizeof r->prof_now);
    return MONDRIAN_IMPULSE_POINTS;
}

long mondrian_rx_search(const mondrian_t *m, float *ratio) {
    const rx_t *r = m->rx;
    memcpy(ratio, r->acq, sizeof r->acq);
    return r->acq_serial;
}

long mondrian_rx_data(const mondrian_t *m, float *soft, int n) {
    const rx_t *r = m->rx;
    if (n > MONDRIAN_DATA_HIST) n = MONDRIAN_DATA_HIST;
    if (n > r->id_n) n = (int)r->id_n;
    for (int i = 0; i < n; i++) soft[i] = r->data_hist[(r->id_n - n + i) % MONDRIAN_DATA_HIST];
    return r->id_n;
}

/* ------------------------------------------------------------ station ID */
static void id_viterbi(const float *llr, int8_t *bits) {
    enum { N = ID_K, WRAPS = 3, NS = 64 };
    int8_t back[WRAPS * N][NS] = {{0}};
    float metric[NS] = {0}, nm[NS];
    for (int t = 0; t < WRAPS * N; t++) {
        float l0 = llr[2 * (t % N)], l1 = llr[2 * (t % N) + 1], best = -1e30f;
        for (int s = 0; s < NS; s++) nm[s] = -1e30f;
        for (int s = 0; s < NS; s++)
            for (int b = 0; b < 2; b++) {
                int reg = (s << 1) | b, ns = reg & 0x3F;
                float v = metric[s] + (parity(reg & 0133) ? -l0 : l0) + (parity(reg & 0171) ? -l1 : l1);
                if (v > nm[ns]) { nm[ns] = v; back[t][ns] = (int8_t)s; }
            }
        for (int s = 0; s < NS; s++) if (nm[s] > best) best = nm[s];
        for (int s = 0; s < NS; s++) metric[s] = nm[s] - best;
    }
    int s = 0;
    for (int i = 1; i < NS; i++) if (metric[i] > metric[s]) s = i;
    for (int t = WRAPS * N - 1; t >= 0; t--) {
        if (t >= N && t < 2 * N) bits[t - N] = (int8_t)(s & 1);
        s = back[t][s];
    }
}

static void id_try(rx_t *r) {
    float cw[ID_BLOCK], score[ID_BLOCK / 3];
    int8_t bits[ID_K];
    for (int a = 0; a < ID_BLOCK / 3; a++) {
        score[a] = 0;
        for (int i = 0; i < 12; i++)
            score[a] += r->id_acc[((i * 49) % ID_BLOCK + 3 * a) % ID_BLOCK] * (1.0f - 2.0f * ID_SYNC[i]);
    }
    for (int tries = 0; tries < 6; tries++) {
        int a = 0;
        for (int i = 1; i < ID_BLOCK / 3; i++) if (score[i] > score[a]) a = i;
        score[a] = -1e30f;
        for (int i = 0; i < ID_BLOCK; i++) cw[i] = r->id_acc[((i * 49) % ID_BLOCK + 3 * a) % ID_BLOCK];
        id_viterbi(cw + 12, bits);
        int c = 0;
        for (int i = 0; i < ID_CRC; i++) c = (c << 1) | bits[ID_INFO + i];
        if (id_crc(bits, ID_INFO) != c) continue;
        long call = 0; int grid = 0;
        for (int i = 0; i < 28; i++) call = (call << 1) | bits[i];
        for (int i = 0; i < 15; i++) grid = (grid << 1) | bits[28 + i];
        if (call >= 37L * 36 * 10 * 27 * 27 * 27) continue;
        unpack_call(call, r->call);
        unpack_grid(grid, r->grid);
        return;
    }
}

/* ------------------------------------------------------------ acquisition */
/* Search the last `frames` frames of the buffer for a pilot peak of at least
 * `thresh` times the mean. On success sets fstart (an even frame boundary
 * inside the window) and fo. */
static void rx_commit(rx_t *r, long fstart, double fo) {
    r->fo = fo;
    r->fstart = fstart;
    r->nco_n = r->fstart; r->nco_ph = 0;
    r->frame = 0; r->have_prev = 0; r->lost = 0; r->slip_votes = 0; r->ended = 0; r->bad = 0; r->cp_re = r->cp_im = 0; r->cp_n = 0; r->far = 0;
    r->s2 = 0; r->sig = 0;
    r->hit = r->hits = r->prev_hit = 0; r->last_now = 1;
    r->usual = 0; r->vol = 1; r->avg = 0.3f; r->gone = r->silent = r->mute = 0;
    memset(r->prof, 0, sizeof r->prof);
    memset(r->prof2, 0, sizeof r->prof2); r->bad_n = 0;
    memset(r->early, 0, sizeof r->early); r->early_n = 0;
    r->probe_n = 0; r->w_n = 0; r->watch_at = fstart + ACQ_FRAMES * FRAME + NFFT + PERIOD;
}

/* Circular distance between two even-frame starts, in samples. */
static long frame_gap(long a, long b) {
    long d = ((a - b) % PERIOD + PERIOD) % PERIOD;
    return d > PERIOD / 2 ? PERIOD - d : d;
}

/* With probe set, a find is only noted in cand_fstart and cand_fo. */
static int rx_acquire(mondrian_t *m, rx_t *r, int frames, float thresh, int probe) {
    /* The long window leaves 240 ms after it for the frequency estimate; the
     * short ones, which only pass on a strong signal, use what they have. */
    int tail = frames == ACQ_FRAMES || (frames == VERIFY_FRAMES && probe) ? PERIOD : 0;
    int n = frames * FRAME, off = r->len - n - NFFT - tail;
    if (off < 0 || r->base + off < r->fresh) return 0;
    const cpx *y = r->buf + off;
    float *M0 = r->metric, *M1 = r->metric + PERIOD, mean = 0;
    memset(r->metric, 0, sizeof(float) * 2 * PERIOD);
    for (int root = 0; root < 2; root++) {
        float *M = root ? M1 : M0;
        const cpx *p = r->ptime[root];
        for (int i = 0; i < n; i++) {
            float sr = 0, si = 0;
            for (int k = 0; k < NFFT; k++) {       /* y * conj(p) */
                sr += y[i + k].re * p[k].re + y[i + k].im * p[k].im;
                si += y[i + k].im * p[k].re - y[i + k].re * p[k].im;
            }
            M[i % PERIOD] += sr * sr + si * si;
        }
        for (int i = 0; i < PERIOD; i++) mean += M[i] / PERIOD;
    }
    /* A frequency offset f moves the two pilots' peaks by +-KAPPA*f samples.
     * Multiply the metrics so only the shift that lines up every path wins. */
    int bestd = 0; double bests = -1;
    for (int d = -14; d <= 14; d++) {
        double s = 0;
        for (int t = 0; t < PERIOD; t++)
            s += (double)M0[(t - d + PERIOD) % PERIOD] * M1[(t + FRAME + d) % PERIOD];
        if (s > bests) { bests = s; bestd = d; }
    }
    int d = bestd, pk = 0; float peak = 0;
#define MSUM(t) (M0[((t) - d + 2 * PERIOD) % PERIOD] + M1[((t) + FRAME + d + PERIOD) % PERIOD])
    for (int t = 0; t < PERIOD; t++) if (MSUM(t) > peak) { peak = MSUM(t); pk = t; }
    if (!probe && getenv("MONDRIAN_DEBUG")) fprintf(stderr, "acq %d q %.2f d %d pk %d\n", frames, peak / (mean + 1e-20f), d, pk);
    if (frames == ACQ_FRAMES) for (int i = 0; i < MONDRIAN_SEARCH_POINTS; i++) {       /* for a display: strongest point of each bin */
        float b = 0;
        for (int t = i * (PERIOD / MONDRIAN_SEARCH_POINTS); t < (i + 1) * (PERIOD / MONDRIAN_SEARCH_POINTS); t++)
            if (MSUM(t) > b) b = MSUM(t);
        r->acq[i] = b / (mean + 1e-20f);
    }
    if (frames == ACQ_FRAMES) r->acq_serial++;
    if (peak / (mean + 1e-20f) < thresh) return 0;
    /* Both pilots must be there. With only one in the window (a signal that
     * has just started, or the tail of one) the frequency would be a guess. */
    {
        float a = M0[(pk - d + 2 * PERIOD) % PERIOD], b = M1[(pk + FRAME + d + PERIOD) % PERIOD];
        if ((a < b ? a : b) < 0.25f * (a + b)) return 0;
    }
    for (int back = 36; back > 0; back--)          /* earliest strong path */
        if (MSUM(pk - back + PERIOD) > 0.35f * peak) { pk = (pk - back + PERIOD) % PERIOD; break; }
#undef MSUM
    int t0 = (pk - NCP + PERIOD) % PERIOD;         /* even frame start, relative to y */
    double fo = bestd / KAPPA;
    /* Fine frequency from the cyclic prefix (+-25 Hz around the coarse value). */
    double ar = 0, ai = 0, w = 2 * M_PI * fo * NFFT / FS;
    for (int s = t0 % NSYM; s + NSYM + NFFT < n + NFFT + tail; s += NSYM)
        for (int i = NWIN; i < NCP; i++) {
            cpx a = y[s + i], b = y[s + i + NFFT];
            ar += b.re * a.re + b.im * a.im;
            ai += b.im * a.re - b.re * a.im;
        }
    double cr = ar * cos(w) + ai * sin(w), ci = ai * cos(w) - ar * sin(w);   /* remove coarse rotation */
    fo += atan2(ci, cr) / (2 * M_PI * NFFT / FS);
    r->cand_fstart = r->base + off + t0; r->cand_fo = fo;
    if (!probe) {
        rx_commit(r, r->cand_fstart + (frames > ACQ_KEEP ? (frames - ACQ_KEEP) * FRAME : 0), fo);
        r->verify_left = frames == ACQ_FRAMES ? 0 : VERIFY_TRIES;
        r->verify_n = frames < VERIFY_FRAMES ? VERIFY_FRAMES : ACQ_FRAMES;
        r->verify_at = r->cand_fstart + r->verify_n * FRAME + NFFT + PERIOD;
    }
    (void)m;
    return 1;
}

/* One OFDM symbol starting (prefix) at absolute sample s -> NC carriers. */
static void rx_symbol(mondrian_t *m, rx_t *r, long s, cpx *Y) {
    cpx x[NFFT], F[NFFT];
    const cpx *y = r->buf + (s + NCP - ADV - r->base);
    double ph = r->nco_ph + 2 * M_PI * r->fo * (double)(s + NCP - ADV - r->nco_n) / FS;
    double dph = 2 * M_PI * r->fo / FS;
    float cr = (float)cos(ph), ci = (float)-sin(ph), sr = (float)cos(dph), si = (float)-sin(dph);
    for (int i = 0; i < NFFT; i++) {
        x[i].re = y[i].re * cr - y[i].im * ci;
        x[i].im = y[i].re * ci + y[i].im * cr;
        float t = cr * sr - ci * si; ci = cr * si + ci * sr; cr = t;
    }
    fft_fwd(&m->f160, x, F);
    const float g = sqrtf((float)NC) / NFFT;
    for (int k = 0; k < NC; k++) { Y[k].re = F[K0 + k].re * g; Y[k].im = F[K0 + k].im * g; }
}

/* Pilot symbol -> smoothed channel estimate; updates noise and level. */
static void rx_pilot(mondrian_t *m, rx_t *r, long s, int root, cpx *H, cpx *Hls) {
    cpx Y[NC], own[NC];
    if (!Hls) Hls = own;
    rx_symbol(m, r, s, Y);
    const cpx *P = m->pilot[root];
    float sig = 0, res = 0, tr = 0;
    for (int k = 0; k < NC; k++) {
        Hls[k].re = Y[k].re * P[k].re + Y[k].im * P[k].im;
        Hls[k].im = Y[k].im * P[k].re - Y[k].re * P[k].im;
        sig += Hls[k].re * Hls[k].re + Hls[k].im * Hls[k].im;
    }
    const float *W0 = m->bank + (size_t)1 * NC * NC * 2;
    for (int j = 0; j < NC; j++) {
        float hr = 0, hi = 0;
        const float *w = W0 + (size_t)j * NC * 2;
        for (int k = 0; k < NC; k++) {
            hr += Hls[k].re * w[2 * k] - Hls[k].im * w[2 * k + 1];
            hi += Hls[k].re * w[2 * k + 1] + Hls[k].im * w[2 * k];
        }
        res += (Hls[j].re - hr) * (Hls[j].re - hr) + (Hls[j].im - hi) * (Hls[j].im - hi);
        tr += w[2 * j];
    }
    float s2 = res / NC / (1.0f - tr / NC);
    sig /= NC;
    r->pilot = (sig - s2) / (s2 + 1e-20f);
    /* A static crash: far more noise than usual on this one pilot, and more power, not less. It is not
     * the noise level, and the channel it shows is not to be used. Five running: the noise has risen. */
    r->hit = CR_PILOT && r->s2 > 0 && s2 > CR_HIT * r->s2 && sig > r->sig && s2 > 0.05f * sig && (sig - s2) * r->s2 < (r->sig - r->s2) * s2 / CR_HIT;
    r->hits = r->hit ? r->hits + 1 : 0;
    if (r->hits > 5) r->hit = 0;
    if (r->s2 <= 0) { r->s2 = s2; r->sig = sig; }
    else if (!r->hit) { r->s2 += 0.15f * (s2 - r->s2); r->sig += 0.15f * (sig - r->sig); }
    float snr_db = 10.0f * log10f(fmaxf((r->sig - r->s2) / r->s2, 1e-3f));
    int idx = snr_db < 4 ? 0 : snr_db < 12 ? 1 : snr_db < 21 ? 2 : 3;
    const float *Wb = m->bank + (size_t)idx * NC * NC * 2;
    for (int j = 0; j < NC; j++) {
        float hr = 0, hi = 0;
        const float *w = Wb + (size_t)j * NC * 2;
        for (int k = 0; k < NC; k++) {
            hr += Hls[k].re * w[2 * k] - Hls[k].im * w[2 * k + 1];
            hi += Hls[k].re * w[2 * k + 1] + Hls[k].im * w[2 * k];
        }
        H[j].re = hr; H[j].im = hi;
    }
}

/* Where is the earliest strong path? Returns its delay in samples relative
 * to the FFT window start (ADV when timing is right). */
static float rx_delay(rx_t *r, const cpx *H, int parity) {
    float peak = 0;
    for (int t = 0; t < 64; t++) {
        double tau = t - 12, sr = 0, si = 0, wr = 0, wi = 0;
        for (int k = 0; k < NC; k++) {
            double a = 2 * M_PI * (K0 + k) * tau / NFFT;
            double xr = H[k].re * cos(a) - H[k].im * sin(a), xi = H[k].re * sin(a) + H[k].im * cos(a);
            double w = 0.5 - 0.5 * cos(2 * M_PI * (k + 0.5) / NC);      /* for the display: no sidelobes */
            sr += xr; si += xi; wr += w * xr; wi += w * xi;
        }
        r->prof_now[t] = (float)(wr * wr + wi * wi);
        r->prof[t] += 0.1f * ((float)(sr * sr + si * si) - r->prof[t]);
        r->prof2[parity][t] += 0.4f * ((float)(sr * sr + si * si) - r->prof2[parity][t]);
        if (r->prof[t] > peak) peak = r->prof[t];
    }
    for (int t = 0; t < 64; t++)
        if (r->prof[t] > 0.35f * peak) return (float)(t - 12);
    return ADV;
}

/* A lock can land on a late path when the first one was in a fade at that
 * moment. The smoothed channel estimate leaves out what lies before the
 * window, so this looks at the bare pilot: samples to move back, or 0. */
#define EARLY_PEAK 3.2f
#define EARLY_MIN 6               /* smaller errors are left to the slow tracking */
static int rx_early(rx_t *r, const cpx *Hls) {
    float peak = 0, mean = 0;
    for (int t = 0; t < 64; t++) {
        double a0 = 2 * M_PI * (t - 40) / NFFT, sr = 0, si = 0, c = cos(a0 * K0), d = sin(a0 * K0), cs = cos(a0), sn = sin(a0);
        for (int k = 0; k < NC; k++) {
            double w = 0.5 - 0.5 * cos(2 * M_PI * (k + 0.5) / NC);
            sr += w * (Hls[k].re * c - Hls[k].im * d); si += w * (Hls[k].re * d + Hls[k].im * c);
            double x = c * cs - d * sn; d = c * sn + d * cs; c = x;
        }
        r->early[t] += 0.1f * ((float)(sr * sr + si * si) - r->early[t]);
        if (r->early[t] > peak) peak = r->early[t];
        mean += r->early[t] / 64;
    }
    if (peak < EARLY_PEAK * mean) { r->early_n = 0; return 0; }   /* noise alone is flat */
    int t = 0;
    while (r->early[t] < 0.35f * peak) t++;
    while (t < 63 && r->early[t + 1] > r->early[t]) t++;       /* the top of that path, not its slope */
    int back = ADV - (t - 40);
    r->early_n = back >= EARLY_MIN ? r->early_n + 1 : 0;
    return r->early_n >= 6 ? back : 0;
}

/* Frequency error left after correction, from the cyclic prefixes of the
 * five symbols of the frame starting at s, as a complex correlation whose
 * angle is 2 pi f / 50 Hz (range +-25 Hz). */
static void rx_cp_corr(rx_t *r, long s, double *cr, double *ci) {
    double ar = 0, ai = 0;
    for (int l = 0; l < 5; l++) {
        const cpx *y = r->buf + (s + (long)l * NSYM - r->base);
        for (int i = 8; i < NCP; i++) {
            cpx a = y[i], b = y[i + NFFT];
            ar += b.re * a.re + b.im * a.im;
            ai += b.im * a.re - b.re * a.im;
        }
    }
    double w = 2 * M_PI * r->fo * NFFT / FS;
    *cr = ar * cos(w) + ai * sin(w); *ci = ai * cos(w) - ar * sin(w);
}

/* A transmission normally ends with a marker. If that is lost, the lock is kept
 * for a while, as the signal may only be fading, and the decoder would turn the
 * noise into voice-like sound. So the sound is turned off when the pilots are
 * gone. `now` is one pilot's signal over noise: without a signal it stays under
 * PILOT_NONE 19 times in 20. A signal that was strong is believed gone at once,
 * a fair one after two pilots. A weak one (-6 dB in 3 kHz gives about 0.37) is
 * often under PILOT_NONE, so there the average over about four pilots decides:
 * noise alone keeps that under AVG_ON 999 times in 1000. Returns 1 when the
 * signal has been gone long enough to give up the lock. */
#define PILOT_NONE 0.3f
#define PILOT_SURE 0.6f
#define PILOT_STRONG 30.0f        /* about 14 dB SNR */
#define PILOT_WEAK 4.0f           /* about 5 dB */
#define AVG_OFF 0.12f
#define AVG_ON 0.22f
#define SILENT_FRAMES 16          /* 1.9 s */
static int rx_gate(rx_t *r, float now, float *out, int n) {
    r->avg += 0.25f * (fminf(now, 2.0f) - r->avg);
    if (now < PILOT_NONE) r->gone++;
    else { r->gone = 0; r->usual += 0.15f * (now - r->usual); }
    if (r->mute) { if (now > PILOT_SURE || r->avg > AVG_ON) r->mute = 0; }
    else if (r->usual > PILOT_WEAK ? r->gone >= (r->usual > PILOT_STRONG ? 1 : 2) : r->avg < AVG_OFF) { r->mute = 1; r->avg = fminf(r->avg, AVG_OFF); }
    r->silent = r->mute ? r->silent + 1 : 0;
    const float to = r->mute ? 0.0f : 1.0f, by = 1.0f / 160;  /* over 10 ms */
    for (int i = 0; i < n; i++) {
        r->vol = r->vol < to ? fminf(r->vol + by, to) : fmaxf(r->vol - by, to);
        out[i] *= r->vol;
    }
    return r->silent >= SILENT_FRAMES;
}

#define CLEAR_DB -3.0f            /* carrier SNR, average over about 0.8 s */

/* Process one frame (pilot, 4 data symbols, next pilot). Returns speech samples. */
static int rx_frame(mondrian_t *m, rx_t *r, float *out) {
    cpx Hn[NC], Hb[NC], Y[NC];
    int root = r->frame & 1, nout = 0;
    if (!r->have_prev) { rx_pilot(m, r, r->fstart, root, r->Hprev, 0); r->have_prev = 1; }
    /* End of transmission: two marker symbols follow the closing pilot. */
    int marks = 0;
    for (int j = 1; j <= 2; j++) {
        float cr = 0, py = 0, ph = 0;
        rx_symbol(m, r, r->fstart + (long)j * NSYM, Y);
        for (int k = 0; k < NC; k++) {
            cpx e = m->eoo[k], h = r->Hprev[k];
            float er = e.re * h.re - e.im * h.im, ei = e.re * h.im + e.im * h.re;   /* expected */
            cr += Y[k].re * er + Y[k].im * ei;
            py += Y[k].re * Y[k].re + Y[k].im * Y[k].im;
            ph += er * er + ei * ei;
        }
        marks += cr > 0.45f * sqrtf(py * ph + 1e-20f);
    }
    if (marks == 2) { r->sync = 0; r->last_search = r->fstart + 3 * NSYM; r->fresh = r->fstart + 4 * NSYM; r->ended = 1; dec_reset(m); return 0; }
    rx_pilot(m, r, r->fstart + FRAME, root ^ 1, Hn, Hb);
    const int hitn = r->hit, hitp = r->prev_hit;
    const float now = hitn ? fmaxf(r->pilot, r->last_now) : r->pilot;     /* a crash is not the signal going away */
    r->last_now = now; r->prev_hit = hitn;
    float rr = 0, ri = 0;
    for (int k = 0; k < NC; k++) {                 /* common rotation between the pilots */
        rr += Hn[k].re * r->Hprev[k].re + Hn[k].im * r->Hprev[k].im;
        ri += Hn[k].im * r->Hprev[k].re - Hn[k].re * r->Hprev[k].im;
    }
    float phi = hitn || hitp ? 0 : atan2f(ri, rr), llr[NSLOT] = {0}, s0 = fmaxf(r->s2, 1e-6f);
    for (int j = 0; j < ND; j++) {
        float w = (j + 1) / (float)NF, sym[2 * NV], csi[NV];
        if (hitn != hitp) w = hitn ? 0 : 1;             /* one pilot under a crash: the other one alone */
        float ca = cosf(phi * w), sa = sinf(phi * w), cb = cosf(phi * (1 - w)), sb = -sinf(phi * (1 - w));
        cpx Hd[NC]; float py = 0, ph = 0;
        rx_symbol(m, r, r->fstart + (long)(j + 1) * NSYM, Y);
        for (int k = 0; k < NC; k++) {
            cpx a = r->Hprev[k], b = Hn[k];
            Hd[k].re = (a.re * ca - a.im * sa) * (1 - w) + (b.re * cb - b.im * sb) * w;
            Hd[k].im = (a.re * sa + a.im * ca) * (1 - w) + (b.re * sb + b.im * cb) * w;
            py += Y[k].re * Y[k].re + Y[k].im * Y[k].im; ph += Hd[k].re * Hd[k].re + Hd[k].im * Hd[k].im;
        }
        /* Noise of this symbol alone. A crash shows as more power than signal and usual noise explain;
         * the decoder is told, as it is of a fade. The margin is for the ups and downs of signal and noise. */
        float s2 = s0;
        if (CR_SYM) s2 += fmaxf(0.0f, py / NC - (1 + CR_MARGIN) * (ph / NC + s0));
        for (int k = 0, i = 0; k < NC; k++) {
            cpx H = Hd[k];
            float p = H.re * H.re + H.im * H.im;
            float zr = Y[k].re * H.re + Y[k].im * H.im, zi = Y[k].im * H.re - Y[k].re * H.im;
            int slot = -1;
            for (int q = 0; q < NSLOT; q++) if (slot_carrier(j, q) == k) slot = q;
            r->scope[(j * NC + k) * 2] = zr / (p + s2);
            r->scope[(j * NC + k) * 2 + 1] = zi / (p + s2);
            if (slot >= 0) { llr[(slot + j) % NSLOT] += zr / s2; continue; }
            sym[2 * i] = zr / (p + s2); sym[2 * i + 1] = zi / (p + s2);
            float snr = p / s2;
            csi[i++] = log10f(snr < 1e-2f ? 1e-2f : snr > 1e4f ? 1e4f : snr);
        }
        nout += mondrian_decode_frame(m, sym, csi, out + nout);
    }
    const int over = rx_gate(r, now, out, nout);
    const float s2 = s0;
    if (!hitn) for (int k = 0; k < NC; k++)
        r->car_snr[k] = 10.0f * log10f((Hn[k].re * Hn[k].re + Hn[k].im * Hn[k].im) / s2 + 1e-6f);
    for (int b = 0; b < NSLOT; b++) r->id_acc[(r->id_n + b) % ID_BLOCK] += llr[b];
    for (int b = 0; b < NSLOT; b++) r->data_hist[(r->id_n + b) % MONDRIAN_DATA_HIST] = llr[b];
    r->id_n += NSLOT;
    if (r->id_n >= ID_BLOCK && (r->id_n / NSLOT) % 10 == 0) id_try(r);

    /* tracking: frequency from the pilot-to-pilot rotation, timing from the delay profile */
    long next = r->fstart + FRAME;
    r->nco_ph += 2 * M_PI * r->fo * (double)(next - r->nco_n) / FS;
    r->nco_ph = fmod(r->nco_ph, 2 * M_PI);
    r->nco_n = next;
    float snr_db = 10.0f * log10f(fmaxf((r->sig - r->s2) / r->s2, 1e-3f));
    /* The pilot-to-pilot phase only sees +-4 Hz. The cyclic prefix sees +-25 Hz:
     * use it to catch a retune (someone turning the dial) and jump there. */
    double cr, ci;
    rx_cp_corr(r, r->fstart, &cr, &ci);
    r->cp_re = 0.75 * r->cp_re + cr; r->cp_im = 0.75 * r->cp_im + ci; r->cp_n++;
    double cpf = atan2(r->cp_im, r->cp_re) / (2 * M_PI * NFFT / FS);      /* averaged over about 0.5 s */
    double cp1 = atan2(ci, cr) / (2 * M_PI * NFFT / FS);                  /* this frame alone */
    /* The pilot phase is precise but only sees +-4 Hz. Beyond that, go by the
     * prefix estimate: jump when the half-second average and the last frames
     * agree that we are off, by what those frames measured. */
    /* In a fade the noise looks like a change of tuning. So frequency and timing
     * only follow what this frame says while there is a signal to go by; for a
     * weak one the long window keeps watch instead, see rx_watch(). */
    const int clear = snr_db > CLEAR_DB && now > PILOT_SURE && !hitn && !hitp;
    double fphi = phi / (2 * M_PI * FRAME / FS);
    double rep = FS / (double)FRAME;                       /* the pilot phase repeats every 8.33 Hz */
    double agree = fabs(remainder(fphi - cp1, rep));       /* does it fit the prefix estimate? */
    int off = fabs(cpf) > 3.5 && fabs(cp1) > 3.5 && cp1 * cpf > 0 && (r->far == 0 || fabs(cp1 - r->cp_last) < 4.0)
              && (fabs(cpf) > 8.0 || agree < 2.0);
    r->far = off ? r->far + 1 : 0;
    if (RETUNE_ON && clear && r->cp_n >= 3 && r->far >= (fabs(cpf) > 8.0 ? 2 : 3)) {
        r->fo += 0.5 * (cp1 + r->cp_last);
        r->cp_re = r->cp_im = 0; r->cp_n = 0; r->bad = 0; r->far = 0;
        memset(r->prof2, 0, sizeof r->prof2);       /* so a whole-carrier error shows up fast */
    } else r->fo += 0.15 * fphi * fminf(1.0f, fmaxf(0.0f, now));
    r->cp_last = cp1;
    float dly = rx_delay(r, Hn, (r->frame + 1) & 1);
    if (hitn) dly = ADV;
    r->slip_votes += dly > ADV + 2.5f ? 1 : dly < ADV - 2.5f ? -1 : -(r->slip_votes > 0) + (r->slip_votes < 0);
    memcpy(r->Hprev, Hn, sizeof Hn);
    r->fstart = next;
    r->frame++;
    if (snr_db <= CLEAR_DB) r->slip_votes = 0;
    if (r->slip_votes >= 8 || r->slip_votes <= -8) {
        int step = r->slip_votes > 0 ? 1 : -1;
        r->fstart += step;                              /* move the window */
        memmove(r->prof + (step > 0 ? 0 : 1), r->prof + (step > 0 ? 1 : 0), sizeof(float) * 63);
        r->slip_votes = 0;
        rx_pilot(m, r, r->fstart, r->frame & 1, r->Hprev, 0);   /* same pilot, new timing */
    }
    int back = hitn ? 0 : rx_early(r, Hb);
    if (back && r->fstart - back + NCP - ADV >= r->base) {     /* locked on a late path: go to the first one */
        r->fstart -= back;
        memset(r->prof, 0, sizeof r->prof); memset(r->prof2, 0, sizeof r->prof2); memset(r->early, 0, sizeof r->early);
        r->early_n = 0; r->slip_votes = 0;
        r->s2 = 0;                                              /* the noise was measured with the wrong timing */
        rx_pilot(m, r, r->fstart, r->frame & 1, r->Hprev, 0);
    }
    /* Off by a whole carrier or more (a big retune): the two pilot chirps then
     * see the channel at different delays, KAPPA samples per Hz apart. Compare
     * their delay profiles; if they disagree steadily, move by that many carriers. */
    {
        float best = 0; int lag = 0;
        for (int L = -15; L <= 15; L++) {
            float c = 0;
            for (int t = 15; t < 49; t++) c += r->prof2[0][t] * r->prof2[1][t + L];
            if (c > best) { best = c; lag = L; }
        }
        int n = (int)lround(lag / (2.0 * KAPPA * DF_HZ));
        r->bad = n != 0 && n == r->bad_n ? r->bad + 1 : 0;
        r->bad_n = n;
        if (RETUNE_ON && clear && r->bad >= 3) {
            r->fo += RETUNE_SIGN * n * DF_HZ;
            r->bad = 0; r->cp_re = r->cp_im = 0; r->cp_n = 0;
            memset(r->prof2, 0, sizeof r->prof2);
        }
    }
    r->lost = snr_db < LOST_DB ? r->lost + 1 : 0;
    if (r->lost > LOST_FRAMES || over) { r->sync = 0; r->last_search = r->base + r->len; r->fresh = r->fstart; dec_reset(m); }
    return nout;
}

/* While locked, the long window looks again about once a second. If it finds the
 * signal at another frequency or timing than the one being followed, twice
 * running and in the same place, move there. */
static void rx_watch(mondrian_t *m, rx_t *r) {
    if (r->silent < 6 || r->base + r->len < r->watch_at) { if (r->silent < 6) r->w_n = 0; return; }
    r->watch_at = r->base + r->len + 2 * FRAME;
    const long mine = r->fstart - (r->frame & 1) * FRAME;
    if (!rx_acquire(m, r, ACQ_FRAMES, ACQ_THRESHOLD, 1)) return;
    const long c = r->cand_fstart; const double f = r->cand_fo;
    if (fabs(f - r->fo) < 4.0 && frame_gap(c, mine) <= 12) { r->w_n = 0; return; }
    if (r->w_n && frame_gap(c, r->w_fstart) <= 24 && fabs(f - r->w_fo) < 4.0) {
        long k = (r->fstart - c + PERIOD / 2) / PERIOD;
        if (getenv("MONDRIAN_DEBUG")) fprintf(stderr, "watch: %.1f -> %.1f Hz, %ld samples\n", r->fo, f, frame_gap(c, mine));
        rx_commit(r, c + k * PERIOD, f);
        dec_reset(m);
    } else { r->w_n = 1; r->w_fstart = c; r->w_fo = f; }
}

int mondrian_rx(mondrian_t *m, const float *modem, int n, float *out) {
    rx_t *r = m->rx;
    int nout = 0;
    while (n > 0) {
        int chunk = n > FRAME ? FRAME : n;
        if (r->len + chunk > RX_CAP) {                  /* drop the oldest part */
            long keep_from = r->sync ? r->fstart - (ACQ_FRAMES + 3) * FRAME : r->base + r->len - (ACQ_FRAMES + 3) * FRAME;
            int drop = (int)(keep_from - r->base);
            if (drop > r->len) drop = r->len;
            if (drop < chunk) drop = chunk;             /* cannot happen with these sizes */
            memmove(r->buf, r->buf + drop, sizeof(cpx) * (size_t)(r->len - drop));
            r->len -= drop; r->base += drop;
        }
        for (int i = 0; i < chunk; i++) {
            memmove(r->hist, r->hist + 1, sizeof(float) * (RX_TAPS - 1));
            float e = notch(&r->notch, modem[i]), a = fabsf(e);
            /* Limiter: the signal has low peaks, so what stands far above the usual level is a crash. */
            r->blk += a;
            if (++r->blk_n == 80) {                     /* usual level: the median of the last 15 pieces of 10 ms */
                float s[15]; memmove(r->blks, r->blks + 1, sizeof(float) * 14); r->blks[14] = r->blk / 80; r->blk = 0; r->blk_n = 0;
                memcpy(s, r->blks, sizeof s); qsort(s, 15, sizeof *s, nt_cmp); r->lvl = s[7];
                if (r->blks[0] == 0) r->lvl = 1e9f;       /* not known yet */
            }
            if (CR_BLANK && r->sync && a > CR_CLIP * r->lvl) e *= CR_CLIP * r->lvl / a;
            r->hist[RX_TAPS - 1] = e;
            float sr = 0, si = 0;
            for (int k = 0; k < RX_TAPS; k++) {       /* convolution: newest sample meets tap 0 */
                sr += r->fir[RX_TAPS - 1 - k].re * r->hist[k]; si += r->fir[RX_TAPS - 1 - k].im * r->hist[k];
            }
            r->buf[r->len].re = sr; r->buf[r->len].im = si; r->len++;
        }
        modem += chunk; n -= chunk;
        if (!r->sync && r->base + r->len - r->last_search >= ACQ_STEP) {
            r->last_search = r->base + r->len;
            int full = ++r->searches % (PERIOD / ACQ_STEP) == 0;    /* the long window every 240 ms, as before */
            if (rx_acquire(m, r, 2, ACQ_T2, 0) || rx_acquire(m, r, 4, ACQ_T4, 0)
                || (full && (rx_acquire(m, r, 8, ACQ_T8, 0) || rx_acquire(m, r, ACQ_FRAMES, ACQ_THRESHOLD, 0)))) { r->sync = 1; dec_reset(m); }
            r->last_probe = r->base + r->len;
        }
        if (r->sync && r->base + r->len - r->last_probe >= ACQ_STEP) {
            r->last_probe = r->base + r->len;
            long mine = r->fstart - (r->frame & 1) * FRAME;
            /* A smaller timing difference counts too, when what we are tracking has gone bad. */
            if (rx_acquire(m, r, 2, ACQ_T2, 1) && (frame_gap(r->cand_fstart, mine) > JUMP_TOL
                                                   || (frame_gap(r->cand_fstart, mine) > 8 && r->lost >= 2))) {
                if (r->probe_n && frame_gap(r->cand_fstart, r->prev_cand) <= 8) {
                    if (getenv("MONDRIAN_DEBUG")) fprintf(stderr, "jump %ld samples\n", frame_gap(r->cand_fstart, mine));
                    rx_commit(r, r->cand_fstart, r->cand_fo);
                    r->verify_left = VERIFY_TRIES;
                    r->verify_n = VERIFY_FRAMES;
                    r->verify_at = r->cand_fstart + VERIFY_FRAMES * FRAME + NFFT + PERIOD;
                    dec_reset(m);
                } else { r->prev_cand = r->cand_fstart; r->probe_n = 1; }
            } else r->probe_n = 0;
            if (r->sync && r->verify_left && r->base + r->len >= r->verify_at) {
                r->verify_left--; r->verify_at += PERIOD;
                if (rx_acquire(m, r, r->verify_n, r->verify_n == ACQ_FRAMES ? ACQ_THRESHOLD : ACQ_T8, 1) && frame_gap(r->cand_fstart, mine) <= JUMP_TOL) {
                    r->verify_left = 0;
                    if (fabs(r->cand_fo - r->fo) > 25.0) {
                        /* same signal, other frequency: restart on it at the frame now due */
                        long k = (r->fstart - r->cand_fstart + PERIOD / 2) / PERIOD;
                        if (getenv("MONDRIAN_DEBUG")) fprintf(stderr, "retune %.1f -> %.1f Hz\n", r->fo, r->cand_fo);
                        rx_commit(r, r->cand_fstart + k * PERIOD, r->cand_fo);
                        dec_reset(m);
                    } else if (fabs(r->cand_fo - r->fo) > 2.0) {
                        /* a few Hz out: the long window measured it over more signal, take its value */
                        r->fo = r->cand_fo;
                        r->cp_re = r->cp_im = 0; r->cp_n = 0; r->far = 0;
                    }
                }
            }
        }
        if (r->sync) rx_watch(m, r);
        while (r->sync && r->fstart + FRAME + NSYM + NFFT + 8 <= r->base + r->len) {
            if (r->fstart + NCP - ADV < r->base) { r->fstart += PERIOD; continue; }
            nout += rx_frame(m, r, out + nout);
        }
    }
    return nout;
}
