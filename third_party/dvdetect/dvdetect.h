/* Which digital voice mode is on this SSB radio? RADE V1, RADE V2, NORA V1, NORA V2, Mondrian, PACE, or none.
   Plain C99, no dependencies, one thread. Audio of an SSB receiver on the same sideband as the sender (these modes use USB): 8000 samples a second, any level (full scale is 1).

     dvd *d = dvd_open();
     while (audio) if (dvd_push(d, x, n)) { dvd_state s = dvd_get(d); ... s.mode has changed ... }
     dvd_close(d);                                                                                          */
#ifndef DVDETECT_H
#define DVDETECT_H
#ifdef __cplusplus
extern "C" {
#endif
enum { DVD_NONE = -1, DVD_RADE_V1, DVD_RADE_V2, DVD_NORA_V1, DVD_NORA_V2, DVD_MONDRIAN, DVD_PACE, DVD_MODES };
typedef struct dvd dvd;
typedef struct {
    int mode;                   /* what is on now, or DVD_NONE */
    float score;                /* how sure: 8 is just enough, 20 is beyond doubt */
    float tune;                 /* Hz the signal lies above its place; settles in the first second */
    double time;                /* s of audio when mode last changed */
    float fade;                 /* how fast the path fades, Hz (Doppler spread), over the last 4 s: .05 to 4. 0: not known (yet). Never for RADE V2 */
    float fade_top;             /* the fastest of the last 15 s, 2 s at a time: bursts stay to be seen. 0: not known */
} dvd_state;
dvd *dvd_open(void);                                    /* NULL if there is no memory (it takes about 30 MB) */
void dvd_close(dvd *);
void dvd_reset(dvd *);                                  /* forget everything: after tuning, or after the own transmission */
int dvd_push(dvd *, const float *audio, int n);         /* any number of samples; 1 if the mode changed */
dvd_state dvd_get(const dvd *);
const char *dvd_name(int mode);
void dvd_scores(const dvd *, float score[DVD_MODES], float tune[DVD_MODES]);      /* of the last 20 ms step, for tests */
void dvd_every_step(dvd *, int on);                     /* for tests: look at the pilots every 20 ms, also after a call */
#ifdef __cplusplus
}
#endif
#endif
