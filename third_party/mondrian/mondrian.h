/* Mondrian: neural digital voice for HF radio.
 * Plain C99, no dependencies beyond libm. MIT license.
 *
 * Speech is 16 kHz mono float in +-1. Modem audio is 8 kHz mono float: feed
 * it to (or take it from) an SSB radio with a 2.4 kHz or wider filter.
 */
#ifndef MONDRIAN_H
#define MONDRIAN_H

#ifdef __cplusplus
extern "C" {
#endif

#define MONDRIAN_SPEECH_RATE 16000
#define MONDRIAN_MODEM_RATE 8000
#define MONDRIAN_SPEECH_FRAME 480 /* speech samples per data symbol (30 ms) */

typedef struct mondrian mondrian_t;

/* Load a weights file. NULL on failure. */
mondrian_t *mondrian_open(const char *weights_path);
void mondrian_close(mondrian_t *m);

/* ---- transmit ---- */
/* Station ID sent on the slow data channel; NULL or "" sends idle bits.
 * Returns 0, or -1 if the callsign cannot be packed. */
int mondrian_tx_set_id(mondrian_t *m, const char *callsign, const char *grid);
/* Start a new transmission (resets encoder and framing). */
void mondrian_tx_reset(mondrian_t *m);
/* Feed speech, get modem audio. Any n; out needs room for n/2 + 1024
 * samples. Returns the number of modem samples written. */
int mondrian_tx(mondrian_t *m, const float *speech, int n, float *out);
/* End the transmission: flushes the last frame and the closing pilot.
 * Also sends the end marker that mutes receivers at once.
 * out needs room for 2048 samples. */
int mondrian_tx_end(mondrian_t *m, float *out);

/* ---- receive ---- */
typedef struct {
    int sync;          /* 1 while locked to a signal */
    float snr_db;      /* estimated SNR in 3 kHz */
    float freq_offset; /* Hz */
    char callsign[12]; /* last decoded station ID, "" if none */
    char grid[8];
} mondrian_status_t;

void mondrian_rx_reset(mondrian_t *m);
/* Feed modem audio, get speech. Any n. Returns the number of speech samples
 * written (0 while unlocked). Speech normally comes 1920 samples at a time,
 * but at the moment of lock the receiver decodes everything it had buffered
 * while searching, up to ten frames in one call: out needs room for
 * MONDRIAN_RX_MAX_OUT(n) samples. */
#define MONDRIAN_RX_MAX_OUT(n) (2 * (n) + 19200)
int mondrian_rx(mondrian_t *m, const float *modem, int n, float *out);
void mondrian_rx_status(const mondrian_t *m, mondrian_status_t *st);

/* For a constellation display: the equalized symbols of the last frame
 * (MONDRIAN_SCOPE_POINTS I/Q pairs, 4 symbols x 47 carriers) and the SNR of
 * each of the 47 carriers in dB. Either pointer may be NULL. Returns the
 * number of points, 0 while unlocked. Costs nothing extra. */
#define MONDRIAN_SCOPE_POINTS 188
#define MONDRIAN_CARRIERS 47
int mondrian_rx_scope(const mondrian_t *m, float *iq, float *carrier_snr_db);

/* The pilots with their chirp taken off, two views for a display.
 * mondrian_rx_impulse: while locked, the channel's impulse response as the
 * latest pilot saw it: power at MONDRIAN_IMPULSE_POINTS delays, 0.125 ms
 * apart, from -1.5 ms to +6.375 ms around the receiver's timing. A single
 * path is one spike; multipath shows as more. Returns the number of points,
 * 0 while unlocked.
 * mondrian_rx_search: what the last search for a signal saw: the pilot
 * correlation across one 240 ms frame pair, in MONDRIAN_SEARCH_POINTS bins of
 * 1 ms, as a ratio to its mean (a lock needs a spike of about
 * MONDRIAN_SEARCH_THRESHOLD). Searches run only while unlocked. Returns the
 * number of searches made so far, so a caller can tell when it is new. */
#define MONDRIAN_IMPULSE_POINTS 64
#define MONDRIAN_SEARCH_POINTS 240
#define MONDRIAN_SEARCH_THRESHOLD 9.0f
int mondrian_rx_impulse(const mondrian_t *m, float *power);
long mondrian_rx_search(const mondrian_t *m, float *ratio);

/* For a data display: the newest soft bits of the 25 bit/s slow data channel
 * as received, before any decoding, oldest first (positive = 0, negative =
 * 1, size = confidence). Copies up to n of them (at most
 * MONDRIAN_DATA_HIST) and returns the number of bits received since the
 * receiver was reset, so a caller can tell how many are new. */
#define MONDRIAN_DATA_HIST 48
long mondrian_rx_data(const mondrian_t *m, float *soft, int n);

/* ---- for tests: the network halves on their own ---- */
/* One 480-sample speech frame -> 44 complex voice symbols (88 floats). */
void mondrian_encode_frame(mondrian_t *m, const float *speech480, float *sym88);
/* 44 equalized symbols (88 floats) + 44 log10-SNR values -> speech.
 * Returns samples written to out (0 or 480). */
int mondrian_decode_frame(mondrian_t *m, const float *sym88, const float *csi44, float *out);
/* For tests: on = 0 turns off the random phases of the noise part, which makes
 * the decoder repeatable. A receiver reset turns them back on. */
void mondrian_decoder_noise(mondrian_t *m, int on);

#ifdef __cplusplus
}
#endif
#endif
