/* NORA V2, Narrow OFDM Radio Autoencoder: neural digital voice for HF radio, 29 carriers on 1111 to 1889 Hz.
 * Plain C99, no dependencies beyond libm. MIT license.
 *
 * Speech is 16 kHz mono float in +-1. Modem audio is 8 kHz mono float. */
#ifndef NORA2_H
#define NORA2_H

#ifdef __cplusplus
extern "C" {
#endif

#define NORA2_SPEECH_RATE 16000
#define NORA2_MODEM_RATE 8000
#define NORA2_SPEECH_FRAME 480 /* speech samples per latent (30 ms); four make a frame */

/* Most speech samples nora2_rx can return for n modem samples. */
#define NORA2_RX_MAX_OUT(n) (2 * (n) + 49152)

typedef struct nora2 nora2_t;

/* Load weights/nora2.bin. NULL on failure, also for the weights of NORA V1 or of Mondrian. */
nora2_t *nora2_open(const char *weights_path);
void nora2_close(nora2_t *m);

/* ---- transmit ---- */
/* Callsign and grid square, sent in pauses of the voice and at the end. NULL or "": none.
 * Returns 0, or -1 if the callsign cannot be packed. */
int nora2_tx_set_id(nora2_t *m, const char *callsign, const char *grid);
/* Start a new transmission. Its first 120 ms carry the start frame, not voice. */
void nora2_tx_reset(nora2_t *m);
/* Feed speech, get modem audio, 960 samples for every 1920. Any n; out needs room for n/2 + 1024 samples.
 * Returns the number of modem samples written. */
int nora2_tx(nora2_t *m, const float *speech, int n, float *out);
/* End the transmission: the last frame, then 0.5 s of callsign and end marker. out needs room for 6144 samples. */
int nora2_tx_end(nora2_t *m, float *out);

/* ---- receive ---- */
typedef struct {
    int sync;          /* 1 while following a signal */
    float snr_db;      /* estimated SNR in 3 kHz */
    float freq_offset; /* Hz */
    char callsign[12]; /* last station heard in this over, "" if none yet */
    char grid[8];
} nora2_status_t;

void nora2_rx_reset(nora2_t *m);
/* Feed modem audio, get speech. Any n. Returns the number of speech samples written, 1920 for each frame of 120 ms while there
 * is a signal, 0 otherwise. out needs room for NORA2_RX_MAX_OUT(n) samples. */
int nora2_rx(nora2_t *m, const float *in, int n, float *out);
void nora2_rx_status(const nora2_t *m, nora2_status_t *s);

/* ---- parts, for tests ---- */
void nora2_encode_frame(nora2_t *m, const float *speech, float *sym);
int nora2_decode_frame(nora2_t *m, const float *sym, const float *csi, float *out);
void nora2_decoder_noise(nora2_t *m, int on);

#ifdef __cplusplus
}
#endif
#endif
