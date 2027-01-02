/* PACE's modem in plain C: transmitter and receiver, 120 ms at a time. See pace.h. */
#include "pace.h"
#include "net.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include "tables.h"
#include "base.inc"
#include "front.inc"
#include "search.inc"
#include "rx.inc"
#include "call.inc"
#include "pause.inc"

/* ---------------------------------------------------------------- sending */
#define QMAX 8192                   /* symbols waiting to go out */
#define WAITS 64                    /* steps of speech waiting while a callsign goes out */
#define SENT 8
typedef struct {
    fft f240, f960, f3840; double H[960]; cd a[3840], b[3840];
    cd w[240], q[QMAX]; int nq, on; long k;                                    /* two frames before, this one, one after; the queue; frames of this over */
    float wait[WAITS][PACE_SPEECH]; int nwait, first;
    int was, begin; long now, begun; struct { char what[12]; long at; } sent[SENT]; int nsent;
    double top, low; int quiet; long last, turn;                                /* the callsign inside a pause: when the last one went, how many */
} sender;

static int tx_open(sender *t) {
    for (int i = 0; i < 960; i++) { double f = fabs((i < 480 ? i : i - 960) / 240.), h = cos(M_PI / 2 * clip((f - .4) / .2, 0, 1)); t->H[i] = h > 1e-6 ? h : 0; }
    return fft_open(&t->f240, 240) & fft_open(&t->f960, 960) & fft_open(&t->f3840, 3840);
}
static void tx_reset(sender *t) { memset(t->w, 0, sizeof t->w); t->nq = t->on = t->nwait = t->first = t->was = t->begin = t->nsent = t->quiet = 0; t->k = t->now = t->begun = t->turn = 0; t->last = -100000000; t->top = -99; t->low = 0; }

static void tx_put(sender *t, const double (*x)[2], int n) { for (int i = 0; i < n && t->nq < QMAX; i++) t->q[t->nq++] = c_(x[i][0], x[i][1]); }
static void tx_name(sender *t, const char *what, int after) {      /* the bursts of a callsign: before an over the first part stands nearest to the chirps, after it too */
    unsigned n[2]; int k = numbers(what, n); for (int i = 0; i < k; i++) if (t->nq + CLEN <= QMAX) { burst(n[after ? i : k - 1 - i], t->q + t->nq); t->nq += CLEN; }
}
static void tx_voice(sender *t, const float *v) {      /* 4 latents of 14 complex values: a frame with its known symbols */
    if (t->nq + FR > QMAX) return;
    int p = PLACES[t->k++ % 6], j = 0; for (int i = 0; i < FR; i++) {
        if (i >= p && i < p + 4) { t->q[t->nq++] = c_(PIL[i - p][0], PIL[i - p][1]); continue; }
        const float *z = v + 28 * (j % 4) + 2 * (j / 4); double a = dmax(sqrt((double)z[0] * z[0] + (double)z[1] * z[1]), 1e-6); t->q[t->nq++] = c_(z[0] / a, z[1] / a); j++;
    }
}
static void tx_audio(sender *t, float *air) {      /* symbols -> audio: limiter and filter in turn */
    int n = t->nq < FR ? t->nq : FR; cd *a = t->a, *b = t->b; memmove(t->w, t->w + FR, sizeof(cd) * 180); for (int i = 0; i < FR; i++) t->w[180 + i] = i < n ? t->q[i] : c_(0, 0);
    memmove(t->q, t->q + n, sizeof(cd) * (size_t)(t->nq - n)); t->nq -= n;
    fft_go(&t->f240, t->w, b); for (int i = 0; i < 960; i++) a[i] = times(b[i % 240], t->H[i] * 4 / 960);
    fft_back(&t->f960, a, b);
    for (int r = 0; r < 12; r++) {
        double top = pow(10, 1 / 20.) * TX_ROUND[r]; for (int i = 0; i < 960; i++) { double m = dmax(sqrt(pw(b[i])), 1e-6); if (m > top) b[i] = times(b[i], top / m); }
        fft_go(&t->f960, b, a); for (int i = 0; i < 960; i++) a[i] = times(a[i], t->H[i] > 0 ? 1 / 960. : 0);
        fft_back(&t->f960, a, b);
    }
    fft_go(&t->f960, b, a); cd c = c_(0, 0); for (int i = 3839; i >= 0; i--) a[i] = i >= 3360 ? times(a[i - 2880], 1 / 960.) : i < 480 ? times(a[i], 1 / 960.) : c;
    fft_back(&t->f3840, a, b); double g = TX_LEVEL[0] * sqrt(2) / TX_END[0];
    for (int i = 0; i < PACE_AIR; i++) air[i] = (float)(g * mul(b[1920 + i], cis(2 * M_PI * (3 * i % 16) / 16)).re);
}

/* How many steps the speaker has been quiet: 28 dB under the loudest of late, or near the quietest and 18 dB under the loudest. */
static int quiet(sender *t, const float *x) {
    double m = 0; for (int i = 0; i < 4; i++) { double s = 0; for (int j = 0; j < 480; j++) s += (double)x[480 * i + j] * x[480 * i + j]; m = dmax(m, s / 480); }
    double l = 10 * log10(m + 1e-10); t->top = dmax(l, t->top - .12); t->low = dmin(l, t->low + .12);
    return t->quiet = t->top > -60 && (l < t->top - 28 || (l < t->low + 9 && l < t->top - 18)) ? t->quiet + 1 : 0;
}
static int due(const sender *t, const char *what, double after) {
    if (!*what || after < 0) return 0;
    for (int i = 0; i < t->nsent; i++) if (!strcmp(t->sent[i].what, what)) return (double)(t->now - t->sent[i].at) * .12 > after;
    return 1;
}
static void did(sender *t, const char *what) {
    int i = 0; while (i < t->nsent && strcmp(t->sent[i].what, what)) i++;
    if (i == t->nsent) { if (t->nsent < SENT) t->nsent++; else { i = 0; for (int q = 1; q < SENT; q++) if (t->sent[q].at < t->sent[i].at) i = q; } snprintf(t->sent[i].what, sizeof t->sent[i].what, "%s", what); }
    t->sent[i].at = t->now;
}

/* ---------------------------------------------------------------- receiving */
#define NS 32
#define HEARD 16
#ifndef SEED
#define SEED 3
#endif
#ifndef CATCH_UP
#define CATCH_UP 10                 /* frames worked out in one step at most: after a halfway lock up to 25 are waiting */
#endif
typedef struct { int fresh, quiet; cd z[56]; double c[56]; } frame_t;
typedef struct {
    front f; search s; work w; over ov[2]; over *o, *e;                        /* the over that is followed; the one that just ended */
    start_t S[NS], late[8]; int nS, nlate; double old; long asked_start, asked_mid; int mid_done, mid_ok; find_t mid;      /* a search's answer is used in the next step */
    double pos, e_at, skip, num; int e_late, said, follow, fresh, strong, good, chirps, found, moved; find_t h; mem_t mem;
    frame_t out[PACE_AT_ONCE]; int nout, worked; long steps;
    char call[12], grid[8], over_call[12]; pace_event ev[HEARD]; int nev, first; pace_event hold, last; int held; pause_t pause;      /* what was heard; one that waits until strength and tuning are known; the last one told */
    over ended; int old_call, called; float loud;      /* the over the last frames came from, for a callsign read when it is done; over_call is of the over before */
} receiver;

struct pace_modem { sender t; receiver r; pace_net_t *net; pace_options opt; char call[12], grid[8]; float part_tx[PACE_SPEECH], part_rx[PACE_AIR]; int ntx, nrx; };

static void tell(receiver *r) {      /* the event that waited goes out, with the over's strength and tuning as they are now */
    if (!r->held) return;
    const over *o = r->o ? r->o : r->e; r->held = 0; if (o) { if (o->k >= 0) r->hold.snr = o->meter; r->hold.hz = o->f0 + o->f; }
    /* the same burst can be read after one over and again in front of the next */
    if (!strcmp(r->hold.call, r->last.call) && !strcmp(r->hold.grid, r->last.grid) && r->hold.time - r->last.time < 2.5) { r->last.time = r->hold.time; return; }
    r->last = r->hold;
    if (r->nev == HEARD) { r->first = (r->first + 1) % HEARD; r->nev--; }
    r->ev[(r->first + r->nev++) % HEARD] = r->hold;
}
static void heard(receiver *r, const over *o, const char *c, int wait) {
    if (!*c) return;
    pace_event v; memset(&v, 0, sizeof v); int g = is_grid(c), own = *r->over_call && !strcmp(r->over_call, r->call);      /* a locator belongs to the callsign heard in the same over, never to the station before */
    if (g) { if (own) strcpy(r->grid, c); } else { if (strcmp(c, r->call)) r->grid[0] = 0; strcpy(r->call, c); strcpy(r->over_call, c); r->old_call = 0; strcpy(v.call, c); }
    tell(r); strcpy(v.grid, g ? c : r->grid); if (g && own) strcpy(v.call, r->call);
    v.snr = o->k >= 0 ? o->meter : -10 * log10(6 * dmax(dmax(o->n0, 1e-300) / dmax(o->S, 1e-12 * o->pt) - OWN, 1 / 600.)); v.hz = o->f0 + o->f; v.time = (double)r->steps * .12; r->hold = v; r->held = 1; if (!wait) { over *a = r->o, *b = r->e; r->o = NULL; r->e = NULL; tell(r); r->o = a; r->e = b; }
}

static void in_pause(receiver *r, const over *o, const char *c) {      /* read inside a pause or at an end of over o: told unless this over has told it already */
    int g = is_grid(c); if (!o) return;
    if (!strcmp(c, g ? r->last.grid : r->last.call) && (!g || !strcmp(r->call, r->last.call)) && r->last.time > (double)(r->steps - o->k) * .12 - .5) return;
    heard(r, o, c, 0);
}

static void rx_reset(receiver *r) {
    front_reset(&r->f); search_reset(&r->s); r->o = r->e = NULL; r->nS = r->nlate = 0; r->old = -1e9; r->asked_start = r->asked_mid = 0; r->mid_done = 0; r->pos = 0; r->follow = r->found = r->moved = r->mem.has = 0; r->nout = 0; r->steps = 0; r->call[0] = r->grid[0] = r->over_call[0] = 0; r->nev = r->first = r->held = 0; memset(&r->last, 0, sizeof r->last); pause_new(&r->pause);
    uint32_t q = SEED; float a[2][250]; for (int i = 0; i < 28; i++) { for (int j = 0; j < 250; j++) for (int c = 0; c < 2; c++) { double s = 0; for (int n = 0; n < 12; n++) { q = q * 1664525u + 1013904223u; s += (double)q / 4294967296.; } a[c][j] = (float)((s - 6) * 1e-3); } front_put(&r->f, a[0], a[1], 250); search_feed(&r->s, &r->f); }      /* 3.5 s of faint noise in front: the searches want a past. A seed with which silence after it is not taken for an over */
}

static void rx_starts(receiver *r) {
    for (int i = 0; i < r->nlate; i++) if (r->late[i].a > r->old + 240) { if (r->nS == NS) { memmove(r->S, r->S + 1, sizeof(start_t) * (NS - 1)); r->nS--; } r->S[r->nS++] = r->late[i]; r->old = r->late[i].a; }
    r->nlate = 0; if (r->f.n - r->asked_start >= 480) { r->asked_start = r->f.n; r->nlate = find_starts(&r->s, &r->f, r->f.n, r->late); }
}
static int rx_mid(receiver *r, long every, const mem_t *mem, find_t *h) {
    int ok = r->mid_done && r->mid_ok; if (ok) *h = r->mid;
    r->mid_done = 0; if (r->f.n - r->asked_mid >= every && r->f.n >= 6840) { r->asked_mid = r->f.n; r->mid_ok = find_mid(&r->s, r->f.n, mem, &r->mid); r->mid_done = 1; }
    return ok;
}
static void keep_from(receiver *r, double a) { int n = 0; for (int i = 0; i < r->nS; i++) if (r->S[i].a >= a) r->S[n++] = r->S[i]; r->nS = n; }

/* Nothing is followed: an over from here on? */
static int rx_seek(receiver *r) {
    char t[12]; double n = (double)r->f.n; rx_starts(r);
    if (r->e && n >= r->e_at) {                                                /* the callsign after the end, then: does the station go right on? */
        const over *e = r->e;
        if (!r->e_late) { called(e, 0, t); r->said = *t != 0; heard(r, e, t, 0); r->e_at = n + (2 * NP + 10) * OS; r->e_late = 1; }
        else {
            if (r->e_late > 1 && !r->said) { called(e, 0, t); heard(r, e, t, 0); }      /* a long callsign takes two */
            start_t g; int go = again(e, &g); if (r->e_late > 1 || go) r->e = NULL; else { r->e_at = n + CLEN * OS; r->e_late = 2; }
            if (go) { keep_from(r, g.a + 2 * NP * OS + 1e-9); if (r->nS == NS) r->nS--; memmove(r->S + 1, r->S, sizeof(start_t) * (size_t)r->nS); r->S[0] = g; r->nS++; r->pos = dmin(r->pos, g.a); }
        }
    }
    keep_from(r, r->pos - 8); int h = r->found, moved = h; find_t f = r->h; r->found = 0;
    if (!h && !r->nS && n - 6840 > r->pos - 2 * LONGL) h = rx_mid(r, 240, &r->mem, &f) && f.end - 480 >= r->pos;
    if (!h && !r->nS) return 0;
    over *o = r->e == &r->ov[0] ? &r->ov[1] : &r->ov[0];
    if (h) { r->skip = f.end; over_open(o, &r->f, f.at - 2 * NP * OS, f.tune, f.share, 0, (int)floor((f.end - f.at) / (FR * OS)), f.p0); r->num = 0; }
    else { start_t q = r->S[0]; memmove(r->S, r->S + 1, sizeof(start_t) * (size_t)--r->nS); r->skip = q.a; r->num = q.num; over_open(o, &r->f, q.a, q.tune, q.share, 1, 0, 0); }
    r->e = NULL; r->o = o; r->old_call = 1; r->follow = r->fresh = 1; r->moved = moved; r->strong = r->chirps = !h; r->good = 0;
    if (!h) { called(o, 1, t); heard(r, o, t, 1); }
    return 1;
}

/* One over, as far as there is audio. 1: it is done, 0: wait for more. */
static int rx_follow(receiver *r) {
    const double per = FR * OS; over *o = r->o; double cut = -1; int found = 0;
#define WHERE ((o->at + (double)(o->k + C0 + 1) * FR) * OS)
    while (cut < 0) {
        if (!over_ready(o) || r->nout == PACE_AT_ONCE || r->worked == CATCH_UP) return 0;
        if ((o->k >= 2 || o->chirps) && ended(o)) { o->over = 1; cut = WHERE + (2 * NP + 8) * OS; break; }
        frame_t *x = &r->out[r->nout]; over_frame(o, &r->w, x->z, x->c); r->worked++; x->quiet = vanished(o, x->z, x->c); double t = (o->at + (double)(o->k + C0) * FR) * OS;
        if (t >= r->skip) { x->fresh = r->fresh; r->fresh = 0; r->nout++; }
        if (o->k == 10) tell(r);
        if (!o->gone && ++r->good >= 25 && o->proved) { r->mem.has = 1; r->mem.at = (o->at + (double)(o->k + C0) * FR + o->off - (double)(imod(o->k + o->p0, 6) * FR)) * OS; r->mem.tune = o->f0 + o->f; r->mem.until = WHERE + 15 * 2000; }
        if ((o->gone >= 4 || o->quiet || doubt(o)) && WHERE > r->skip + 12 * per) {        /* clearly somewhere else? */
            find_t h; if (rx_mid(r, 480, NULL, &h) && (fabs(h.tune - o->f0 - o->f) > 2.5 || fabs(pymod(h.at - (o->at + o->off) * OS + per / 2, per) - per / 2) > 5 * OS) && (o->gone >= 4 || moved_to(o, &h))) { found = 1; r->h = h; cut = WHERE; break; }
        }
        if (o->gone >= LOST || false_(o)) { cut = WHERE; break; }
        keep_from(r, r->skip + 8 + 1e-9);
        if (r->strong) { for (int i = 0; i < r->nS && cut < 0; i++) if (r->S[i].num > 2 * r->num && r->S[i].a < r->skip + 25 * per) cut = r->S[i].a; if (cut >= 0) break; }      /* a piece of a callsign can pass for a start */
        while (r->nS && WHERE > r->S[0].a + 12 * per) { if (o->gone || o->quiet) { cut = r->S[0].a; break; } memmove(r->S, r->S + 1, sizeof(start_t) * (size_t)--r->nS); }
    }
    tell(r);
    if (o->over) { r->e = o; r->e_at = cut + (CLEN + 10) * OS; r->e_late = 0; r->mem.has = 0; }
    r->o = NULL; r->follow = 0; r->found = found; r->pos = found ? cut : dmax(cut, r->skip + 2 * NP * OS); return 1;
}

/* 120 ms of the radio's audio -> frames in out[] */
static void rx_step(receiver *r) {
    r->nout = r->worked = 0; r->steps++; search_feed(&r->s, &r->f); if (r->follow) rx_starts(r);
    for (;;) { if (!r->follow && !rx_seek(r)) return; if (!rx_follow(r)) return; }
}

/* ---------------------------------------------------------------- the library */
const char *pace_version(void) { return PACE_VERSION; }
pace_options pace_default_options(void) { pace_options o = {-1, 0, 0, 8, 0, 10, 1}; return o; }

void pace_modem_reset(pace_modem *m) { m->ntx = m->nrx = 0; tx_reset(&m->t); rx_reset(&m->r); if (m->net) { pace_reset_encoder(m->net); pace_reset_decoder(m->net); } }

pace_modem *pace_modem_open(const char *weights, const char **why) {
    const char *no = NULL; pace_modem *m = calloc(1, sizeof *m); if (why) *why = "";
    if (!m) no = "not enough memory";
    else if (!(tx_open(&m->t) & front_open(&m->r.f) & work_open(&m->r.w))) no = "not enough memory";
    else if (weights) {
        FILE *f = fopen(weights, "rb"); char h[4] = {0}; size_t n = f ? fread(h, 1, 4, f) : 0; if (f) fclose(f);
        if (!f) no = "the weights file cannot be opened"; else if (n != 4 || memcmp(h, "PACE", 4)) no = "this is not a file of PACE weights"; else if (!(m->net = pace_net_open(weights))) no = "the weights file is damaged or of another version";
    }
    if (no) { if (why) *why = no; pace_modem_close(m); return NULL; }
    search_open(&m->r.s); m->opt = pace_default_options(); pace_modem_reset(m); return m;
}
void pace_modem_close(pace_modem *m) {
    if (!m) return;
    if (m->net) pace_net_close(m->net);
    work_close(&m->r.w); free(m->r.f.f.w); free(m->t.f240.w); free(m->t.f960.w); free(m->t.f3840.w); free(m);
}

int pace_modem_set_id(pace_modem *m, const char *call, const char *grid) {
    unsigned n[2]; char g[12]; tidy(call, m->call, sizeof m->call); tidy(grid, g, sizeof g); if (!numbers(m->call, n)) m->call[0] = 0;
    m->grid[0] = 0; if (is_grid(g)) strcpy(m->grid, g);
    return (m->call[0] != 0) | (m->grid[0] != 0) << 1;
}
void pace_modem_set_options(pace_modem *m, const pace_options *o) { m->opt = *o; }

static void tx_call(sender *t, int kind, unsigned n) { cd x[56]; float v[112]; pause_frame(kind, n, x); for (int i = 0; i < 56; i++) { v[28 * (i % 4) + 2 * (i / 4)] = (float)x[i].re; v[28 * (i % 4) + 2 * (i / 4) + 1] = (float)x[i].im; } tx_voice(t, v); }
static void tx_ends(sender *t, const char *call) { unsigned n[2]; int k = numbers(call, n); if (k) { tx_call(t, 0, n[0]); tx_call(t, k - 1, n[k - 1]); } }      /* two copies, or the two halves of a long one */

int pace_modem_tx(pace_modem *m, int key, const float *speech, float *air) {
    static const float none[PACE_SPEECH] = {0}; sender *t = &m->t; const pace_options *o = &m->opt; if (!speech) speech = none;
    /* The callsign takes a second before the voice begins: what is said waits, and the pauses give the time back. */
    if (key && !t->was) { t->top = -99; t->low = 0; t->quiet = 0; t->begun = t->now; t->begin = 1; }
    if (key) {
        int q = quiet(t, speech);
        if (!(q > 2 && t->nwait) && t->nwait < WAITS) memcpy(t->wait[(t->first + t->nwait++) % WAITS], speech, sizeof t->wait[0]);
        if (t->on && o->call_pause > 0 && q > 2 && t->nwait <= 1 && t->nq < FR && !t->begin && (double)(t->now - t->last) * .12 >= o->call_pause) {      /* inside a pause: one frame in place of a quiet one. What was sent last was quiet already; what waits now takes the place of a later quiet one */
            int kind; unsigned n; if (pause_pick(m->call, m->grid, t->turn, &kind, &n)) { tx_call(t, kind, n); t->turn++; t->last = t->now; }
        }
        if (t->on && q > 3 && t->nwait <= 2 && !t->begin) {                    /* a pause in a long over: the grid square, or the callsign again */
            const char *what = o->grid && due(t, m->grid, o->call_due > 0 ? o->call_due : 300) && (double)(t->now - t->begun) * .12 > o->grid_from ? m->grid : o->call_repeat > 0 && due(t, m->call, o->call_repeat) && (o->call_due >= 0 || (double)(t->now - t->begun) * .12 > o->call_repeat) ? m->call : NULL;
            if (what) { tx_put(t, END, 120); tx_name(t, what, 1); tx_put(t, CHIRP, 120); t->k = 0; did(t, what); }
        }
    }
    t->was = key != 0; t->now++;
    if (t->begin && !t->on && t->nq < QMAX / 2) { if (m->net) pace_reset_encoder(m->net); t->last = -100000000; if (due(t, m->call, o->call_due)) { tx_name(t, m->call, 0); did(t, m->call); t->last = t->now; } tx_put(t, CHIRP, 120); t->k = 0; t->on = 1; t->begin = 0; if (o->call_ends && t->last < 0) tx_ends(t, m->call); if (o->call_ends) t->last = t->now; }
    while (t->nq < FR && t->nwait && t->on) { float v[112] = {0}; const float *x = t->wait[t->first]; if (m->net) for (int i = 0; i < 4; i++) pace_encode_frame(m->net, x + 480 * i, v + 28 * i); t->first = (t->first + 1) % WAITS; t->nwait--; tx_voice(t, v); }
    if (!key && t->on && !t->nwait) { if (o->call_ends) tx_ends(t, m->call); tx_put(t, END, 120); if (o->call_after && m->call[0]) { tx_name(t, m->call, 1); did(t, m->call); } t->on = 0; }
    tx_audio(t, air); int busy = t->on || t->nq || t->begin; for (int i = 60; i < 240; i++) busy |= pw(t->w[i]) > 0; return busy;
}

#define HUSH -1.f      /* after the callsign frames: 60 ms more of silence for the last of their noise, then 60 ms up. The first syllable comes just after that, 120 ms behind its frame's first sample */
int pace_modem_rx(pace_modem *m, const float *air, float *speech) {
    receiver *r = &m->r; int n = 0; front_feed(&r->f, air); rx_step(r);
    for (int i = 0; i < r->nout; i++) {
        frame_t *x = &r->out[i]; char t[12]; if (x->fresh) { if (r->pause.k) { char w[12]; int old = r->old_call; strcpy(w, r->over_call); pause_end(&r->pause, t); if (*t) in_pause(r, &r->ended, t); strcpy(r->over_call, w); r->old_call = old; }
            if (r->old_call) r->over_call[0] = 0; r->old_call = 0; pause_new(&r->pause); if (m->net) pace_reset_decoder(m->net); }
        int is; { const over *o = r->o ? r->o : r->e; if (o) r->ended = *o; is = pause_look(&r->pause, x->z, x->c, r->chirps, t); if (*t) in_pause(r, &r->ended, t); }
        if (x->quiet) for (int q = 0; q < 56; q++) { x->z[q] = c_(0, 0); x->c[q] = -2; }
        if (!m->net) continue;
        int n0 = n; if (x->fresh) { r->loud = 1; r->called = 0; }
        int hush = 0;
        if (r->chirps && r->pause.k <= 2) {                                    /* right after the start come two callsign frames. The network, just reset, makes a burst of noise of them, also of blanks: not heard. Blanks prepare it best for the voice (silence as a sender makes it: worse). Not recognized on a weak signal, but not clearly voice either: most likely still a callsign */
            double mc = 0; for (int q = 0; q < 56; q++) mc += x->c[q] / 56;
            hush = is || r->called || (mc < .5 && r->pause.mark > -10); r->called |= is; if (hush) for (int q = 0; q < 56; q++) { x->z[q] = c_(0, 0); x->c[q] = -2; }
        }
        for (int l = 0; l < 4; l++) { float s[28], c[14]; for (int v = 0; v < 14; v++) { const cd *z = &x->z[4 * v + l]; s[2 * v] = (float)z->re; s[2 * v + 1] = (float)z->im; c[v] = (float)x->c[4 * v + l]; } n += pace_decode_frame(m->net, s, c, speech + n); }
        float to = x->quiet ? 0 : 1; for (int j = n0; j < n; j++) { r->loud += (to > r->loud ? 1 : -1) * dmin(fabs(to - r->loud), 1 / 960.); speech[j] *= dmax(r->loud, 0); }      /* the signal is gone: silence, 60 ms down and up; the network alone would leave a soft hiss */
        if (hush) { memset(speech + n0, 0, sizeof(float) * (size_t)(n - n0)); r->loud = HUSH; }
    }
    if (!r->o && r->pause.k) { char t[12]; pause_end(&r->pause, t); if (*t) in_pause(r, &r->ended, t); }
    return n;
}

void pace_modem_status(const pace_modem *m, pace_status *s) {
    const receiver *r = &m->r; const over *o = r->o && (r->chirps || !r->fresh || r->moved) ? r->o : NULL; memset(s, 0, sizeof *s);      /* what is found halfway while searching counts once it has given a voice frame: often it is only the over that just ended */ s->searching = !o; s->carriers = r->f.lines; strcpy(s->call, r->call); strcpy(s->grid, r->grid); if (!o || !r->old_call) strcpy(s->over_call, r->over_call);
    if (o) {
        s->held = o->gone > 0 || o->quiet; s->sync = !s->held; s->chirps = r->chirps;
        if (o->k >= 0) { s->snr = o->meter; s->hz = o->f0 + o->f; s->ms = o->off * 2; s->clock = -o->dr / FR * 1e6; s->fading = SPREAD[o->cl]; s->since = (double)o->k * .12; if (o->arrived) for (int i = 0; i < 49; i++) s->path[i] = (float)(dmax(o->G[i], 0) / dmax(o->pt, 1e-12)); }
    }
    if (r->nout) {
        const frame_t *x = &r->out[r->nout - 1]; double e = 0; for (int i = 0; i < 56; i++) e += pw(x->z[i]) / 56; e = sqrt(e) + 1e-9; s->fresh = 1;
        for (int l = 0; l < 4; l++) for (int v = 0; v < 14; v++) { s->dots[14 * l + v][0] = (float)(x->z[4 * v + l].re / e); s->dots[14 * l + v][1] = (float)(x->z[4 * v + l].im / e); s->sinr[v] += (float)(10 * x->c[4 * v + l] / 4); }
    }
}
int pace_modem_event(pace_modem *m, pace_event *e) { receiver *r = &m->r; if (!r->nev) return 0; *e = r->ev[r->first]; r->first = (r->first + 1) % HEARD; r->nev--; return 1; }

/* The nine calls of pace.h: pieces of any size gathered to the steps above. */
pace_t *pace_open(const char *weights) { return weights ? pace_modem_open(weights, NULL) : NULL; }
void pace_close(pace_t *m) { pace_modem_close(m); }
int pace_tx_set_id(pace_t *m, const char *callsign, const char *grid) { return pace_modem_set_id(m, callsign, grid) & 1 || !callsign || !*callsign ? 0 : -1; }
void pace_tx_reset(pace_t *m) { long turn = m->t.turn; m->ntx = 0; tx_reset(&m->t); m->t.turn = turn; if (m->net) pace_reset_encoder(m->net); }
int pace_tx(pace_t *m, const float *speech, int n, float *out) {
    int k = 0;
    for (int i = 0; i < n; i++) { m->part_tx[m->ntx++] = speech[i]; if (m->ntx == PACE_SPEECH) { m->ntx = 0; pace_modem_tx(m, 1, m->part_tx, out + k); k += PACE_AIR; } }
    return k;
}
int pace_tx_end(pace_t *m, float *out) {
    int k = 0, busy = 1;
    if (m->ntx) { memset(m->part_tx + m->ntx, 0, (size_t)(PACE_SPEECH - m->ntx) * sizeof(float)); m->ntx = 0; pace_modem_tx(m, 1, m->part_tx, out); k = PACE_AIR; }
    while (busy && k + PACE_AIR <= PACE_TX_END_MAX_OUT) { busy = pace_modem_tx(m, 0, NULL, out + k); k += PACE_AIR; }
    return k;
}
void pace_rx_reset(pace_t *m) { m->nrx = 0; rx_reset(&m->r); if (m->net) pace_reset_decoder(m->net); }
int pace_rx(pace_t *m, const float *in, int n, float *out) {
    int k = 0;
    for (int i = 0; i < n; i++) { m->part_rx[m->nrx++] = in[i]; if (m->nrx == PACE_AIR) { m->nrx = 0; k += pace_modem_rx(m, m->part_rx, out + k); } }
    return k;
}
void pace_rx_status(const pace_t *m, pace_status_t *s) {
    pace_status a; pace_modem_status(m, &a); memset(s, 0, sizeof *s); s->sync = a.sync || a.held; s->snr_db = (float)a.snr; s->freq_offset = (float)a.hz; strcpy(s->callsign, a.over_call); if (*a.over_call && !strcmp(a.over_call, a.call)) strcpy(s->grid, a.grid);
}
