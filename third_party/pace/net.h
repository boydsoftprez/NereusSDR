/* PACE's voice networks, streaming. Speech 16 kHz mono in +-1. */
#ifndef PACE_NET_H
#define PACE_NET_H
typedef struct pace pace_net_t;
pace_net_t *pace_net_open(const char *weights_path);                                    /* NULL on failure */
void pace_net_close(pace_net_t *m);
void pace_encode_frame(pace_net_t *m, const float *speech, float *sym);             /* 480 samples -> 14 complex values */
int pace_decode_frame(pace_net_t *m, const float *sym, const float *csi, float *out); /* 14 complex values and their log10 SINR -> up to 480 samples */
void pace_decoder_noise(pace_net_t *m, int on);
void pace_reset_encoder(pace_net_t *m);
void pace_reset_decoder(pace_net_t *m);
#endif
