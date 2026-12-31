/* PACE (Phase Autoencoded Compact Emission) by N4IP: a digital voice mode 600 Hz wide. The whole modem in plain C, 120 ms a step.
   Speech is 16 kHz mono in +-1, the radio's audio 8 kHz mono in +-1, PACE's signal in it around 1500 Hz.
   Several at once are fine. One pace_t is for one thread at a time. No network, and no file but the weights.
   Most programs need only the first part: nine calls, the same as in NORA and Mondrian. */
#ifndef PACE_H
#define PACE_H
#ifdef __cplusplus
extern "C" {
#endif

#define PACE_VERSION "1.0.2"

/* ---- the nine calls ---- */
typedef struct pace_modem pace_t;
typedef struct {
    int sync;                       /* 1 while an over is followed, through deep fades too: mute the radio's own audio */
    float snr_db;                   /* in 3 kHz, average power; ends at 20 */
    float freq_offset;              /* Hz */
    char callsign[12];              /* of this over, "" until it is read; stays after the over until the next begins */
    char grid[8];                   /* its grid square, "" unless heard */
} pace_status_t;

pace_t *pace_open(const char *weights_path);                                  /* NULL if the file cannot be used */
void pace_close(pace_t *m);

int pace_tx_set_id(pace_t *m, const char *callsign, const char *grid);        /* once is enough; grid may be "". -1: this callsign cannot be sent */
void pace_tx_reset(pace_t *m);                                                /* before a transmission */
#define PACE_TX_MAX_OUT(n) ((n) / 2 + 960)
int pace_tx(pace_t *m, const float *speech, int n, float *out);               /* speech in, audio for the radio out. Any n. Returns the samples written, at most PACE_TX_MAX_OUT(n) */
#define PACE_TX_END_MAX_OUT 14400       /* 1.8 s; usually it is .6 to 1.4. With longer callsign settings (call_due, call_after) end an over with pace_modem_tx() */
int pace_tx_end(pace_t *m, float *out);                                       /* the end of a transmission: the last words, the callsign, the closing chirps. Send all of it. Room for PACE_TX_END_MAX_OUT samples */

void pace_rx_reset(pace_t *m);                                                /* after transmitting or a change of frequency */
#define PACE_RX_MAX_OUT(n) (((n) / 960 + 1) * 15360)
int pace_rx(pace_t *m, const float *in, int n, float *out);                   /* audio from the radio in, speech out. Any n. Returns the samples written, 0 while there is no signal; room for PACE_RX_MAX_OUT(n) */
void pace_rx_status(const pace_t *m, pace_status_t *s);

/* ---- the same in steps of 120 ms, with every setting and everything the receiver knows ---- */
#define PACE_SPEECH 1920            /* samples of speech a step */
#define PACE_AIR 960                /* samples of radio audio a step */
#define PACE_AT_ONCE 8              /* frames worked out in one step at most, when it has to catch up after a lock */
#define PACE_HEARD (PACE_AT_ONCE * PACE_SPEECH)   /* room pace_modem_rx() needs for its speech */

typedef struct pace_modem pace_modem;    /* the same thing as pace_t */

/* What is sent besides the voice. No setting here changes what a receiver understands: every PACE receiver reads all of it by itself. */
typedef struct {
    double call_due;      /* s: the callsign goes in front of an over, .96 s of chirps, when it was not sent for so long. -1: never; 0 every over */
    double call_repeat;   /* s: and again in a pause of a long over: makes that pause about 1.4 s longer. 0: never */
    int grid;             /* the grid square too, in a pause of an over, at most once in call_due (300 s when that is 0 or negative). 0 */
    double grid_from;     /* s into the over before the grid square may go. 8 */
    int call_after;       /* the callsign after the end of every over. 0 */
    double call_pause;    /* s: the callsign, and the grid square if given, inside a pause of the speech: one frame of .12 s in place of a quiet one, at most so often. Nothing gets longer. 10; 0 never */
    int call_ends;        /* two short copies of the callsign, .24 s, right after the start of an over (unless the long one went in front) and two right before its end. 1; 0 none */
} pace_options;

typedef struct {
    int sync, held, searching;      /* an over is followed; it is, but nothing is heard of it just now; none is */
    int chirps;                     /* found by its start (1) or halfway (0) */
    int carriers;                   /* steady carriers taken out of the band just now */
    double snr;                     /* dB in 3 kHz, over 2 to 3 s; ends at 20 */
    double hz, ms, clock;           /* tuning beside 1500 Hz; timing against the start; the other sound card's clock, millionths */
    double fading;                  /* fading speed, Hz: .1, .5, 1.5 or 3 */
    double since;                   /* s, how long this over is followed */
    float path[49];                 /* arrivals from -2 to 4 symbols (2 ms each), eight a symbol; share of the power */
    int fresh;                      /* 1: a voice frame came out in this step, and these two are new */
    float dots[56][2], sinr[14];    /* its voice symbols, average strength 1; dB */
    char call[12], grid[8];         /* heard last, "" if none; may be from an earlier over */
    char over_call[12];             /* the callsign read in this over, "" until then; often only at its very end, so it stays after the over until the next one is found. This is the one to report to a map */
} pace_status;

typedef struct {                    /* a callsign or a grid square was heard */
    char call[12], grid[8];         /* grid: "" unless known for this callsign. A grid square alone has call "" */
    double snr, hz;                 /* dB in 3 kHz; tuning beside 1500 Hz */
    double time;                    /* s since the modem was opened (or reset), of the audio given to pace_modem_rx() */
} pace_event;

const char *pace_version(void);
pace_modem *pace_modem_open(const char *weights, const char **why);   /* NULL on failure, and why in plain words (why may be NULL). weights NULL: no voice, for tests */
void pace_modem_close(pace_modem *m);
void pace_modem_reset(pace_modem *m);                                 /* start anew; callsign and settings stay */

int pace_modem_set_id(pace_modem *m, const char *call, const char *grid);   /* yours; "" or NULL: none. Bit 0 of the answer: the callsign can be sent, bit 1: the grid square can */
pace_options pace_default_options(void);
void pace_modem_set_options(pace_modem *m, const pace_options *o);

/* Sending: every 120 ms, also when the key is up (then speech may be NULL). Returns 1 while something is still going out: hold the radio's key down that long. */
int pace_modem_tx(pace_modem *m, int key, const float *speech, float *air);
/* Hearing: every 120 ms. speech: room for PACE_HEARD samples. Returns how many there are: mostly 0 or 1920, more just after a lock. */
int pace_modem_rx(pace_modem *m, const float *air, float *speech);

void pace_modem_status(const pace_modem *m, pace_status *s);
int pace_modem_event(pace_modem *m, pace_event *e);                   /* the oldest one not yet read (16 are kept): 1, or 0 when there is none */

#ifdef __cplusplus
}
#endif
#endif
