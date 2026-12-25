// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original local storage for Wavelog credentials.
#pragma once
#include "core/NereusCoreExport.h"

#include <QString>

#include <functional>

namespace NereusSDR {
class WavelogSync;

namespace WavelogCredentials {
// Returns false only when no service credential is supplied. A malformed
// credential keeps uploads off and must not fall back to a different account.
NEREUS_CORE_EXPORT bool restoreService(WavelogSync& sync, const QString& directory,
                                        const QString& stateDirectory = {});
NEREUS_CORE_EXPORT bool configureService(WavelogSync& sync, const QString& input);
NEREUS_CORE_EXPORT bool remembered();
// These two and restoreSoon() use the uploads' own store (setSignIns), and
// never hold up the thread they are called on.
NEREUS_CORE_EXPORT void save(WavelogSync& sync, std::function<void(bool)> done);
NEREUS_CORE_EXPORT void forget(WavelogSync& sync, std::function<void(bool)> done);
// `done` runs when it is in use, or there is none.
NEREUS_CORE_EXPORT void restoreSoon(WavelogSync& sync, std::function<void()> done = {});
// For a Core without a window.
NEREUS_CORE_EXPORT void restore(WavelogSync& sync);
} // namespace WavelogCredentials
} // namespace NereusSDR
