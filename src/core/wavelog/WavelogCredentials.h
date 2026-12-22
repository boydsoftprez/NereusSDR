// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original local storage for Wavelog credentials.
#pragma once
#include "core/NereusCoreExport.h"

#include <QString>

namespace NereusSDR {
class WavelogSync;

namespace WavelogCredentials {
// Returns false only when no service credential is supplied. A malformed
// credential keeps uploads off and must not fall back to a different account.
NEREUS_CORE_EXPORT bool restoreService(WavelogSync& sync, const QString& directory,
                                        const QString& stateDirectory = {});
NEREUS_CORE_EXPORT bool configureService(WavelogSync& sync, const QString& input);
NEREUS_CORE_EXPORT bool remembered();
NEREUS_CORE_EXPORT bool save(const WavelogSync& sync);
NEREUS_CORE_EXPORT bool forget();
NEREUS_CORE_EXPORT void restore(WavelogSync& sync);
} // namespace WavelogCredentials
} // namespace NereusSDR
