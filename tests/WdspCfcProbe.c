// no-port-check: NereusSDR-original test observability; no DSP logic copied.
// Reads the real CFC profile under the same lock used by its public setters.
#include "comm.h"

int nereus_copy_cfc_profile(int channel, double* compression, double* post_eq,
                            int capacity)
{
    CFCOMP profile = txa[channel].cfcomp.p;
    const int count = getMsize_cfcomp(profile);
    if (!profile || !compression || !post_eq || capacity < count) {
        return 0;
    }
    EnterCriticalSection(&ch[channel].csDSP);
    memcpy(compression, getComp_cfcomp(profile), (size_t)count * sizeof(double));
    memcpy(post_eq, getPeq_cfcomp(profile), (size_t)count * sizeof(double));
    LeaveCriticalSection(&ch[channel].csDSP);
    return count;
}
