// no-port-check: NereusSDR-original test observability; no DSP logic copied.
// Reads the automatic notch's settings as WDSP holds them, for
// tst_anf_tuning. anf.c keeps its struct to itself, so the leading fields
// are laid out here as anf.c declares them; dline_size and mask are read
// back so a changed layout fails the test instead of passing by chance.
#include "comm.h"
#ifdef _WIN32
// The test executable also links static WDSP; read the table the Core DLL runs.
extern __declspec(dllimport) struct _rxa rxa[];
#endif

struct _anf
{
    int run;
    int position;
    int buff_size;
    double *in_buff;
    double *out_buff;
    int dline_size;
    int mask;
    int n_taps;
    int delay;
    double two_mu;
    double gamma;
};

int nereus_anf_layout_ok(int channel)
{
    ANF a = rxa[channel].anf.p;
    return a != 0 && a->dline_size == ANF_DLINE_SIZE && a->mask == ANF_DLINE_SIZE - 1;
}

void nereus_anf_read(int channel, int* taps, int* delay, double* gain, double* leakage,
                     int* position)
{
    ANF a = rxa[channel].anf.p;
    *taps = a->n_taps;
    *delay = a->delay;
    *gain = a->two_mu;
    *leakage = a->gamma;
    *position = a->position;
}
