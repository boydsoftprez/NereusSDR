// no-port-check: NereusSDR-original test observability; no DSP logic copied.
// Copies the TX EQ's current impulse under the same lock its public setters
// hold while they rebuild it.
#include "comm.h"

int nereus_copy_txa_eq_impulse(int channel, double* impulse, int capacity)
{
    EQP eq = txa[channel].eqp.p;
    const int nc = getNc_eqp(eq);
    const int count = 2 * nc;
    if (!eq || !impulse || nc <= 0 || capacity < count) {
        return 0;
    }
    lock_eqp(eq);
    memcpy(impulse, getImpulse_eqp(eq), (size_t)count * sizeof(double));
    unlock_eqp(eq);
    return count;
}

double nereus_txa_eq_samplerate(int channel)
{
    return getSamplerate_eqp(txa[channel].eqp.p);
}
