// =================================================================
// src/core/StartupRadioWait.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Keeps trying a radio that is still booting when the program
//                 starts. Idea by Joe Torrey (WD5Y). Written for NereusSDR
//                 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================

#include "core/StartupRadioWait.h"

#include "core/LogCategories.h"
#include "core/PinnedRadioWait.h"
#include "core/RadioIdentityCheck.h"

#include <QLoggingCategory>

namespace NereusSDR {

namespace {

int s_waitMs = StartupRadioWait::kWaitMs;
int s_pauseMs = StartupRadioWait::kPauseMs;

} // namespace

#ifdef NEREUS_BUILD_TESTS
void StartupRadioWait::setTimingForTest(int waitMs, int pauseMs)
{
    s_waitMs = waitMs;
    s_pauseMs = pauseMs;
}
#endif

StartupRadioWait::StartupRadioWait(RadioDiscovery* discovery, const SavedRadio& saved, QObject* parent)
    : QObject(parent)
    , m_discovery(discovery)
    , m_saved(saved)
{
    m_elapsed.start();
    m_pause.setSingleShot(true);
    m_deadline.setSingleShot(true);
    connect(&m_pause, &QTimer::timeout, this, &StartupRadioWait::startRound);
    connect(&m_deadline, &QTimer::timeout, this, &StartupRadioWait::onTimeUp);
}

StartupRadioWait::~StartupRadioWait()
{
    stop();
}

bool StartupRadioWait::looksForMac(const SavedRadio& saved)
{
    return saved.pinToMac && !saved.info.macAddress.startsWith(QLatin1String("MANUAL:"));
}

qint64 StartupRadioWait::remainingMs() const
{
    return qint64(s_waitMs) - m_elapsed.elapsed();
}

bool StartupRadioWait::tryAgain()
{
    const qint64 left = remainingMs();
    if (m_done || !m_discovery || left <= 0) {
        stop();
        return false;
    }
    m_deadline.start(int(left));
    m_pause.start(s_pauseMs);
    return true;
}

void StartupRadioWait::stop()
{
    m_done = true;
    m_pause.stop();
    m_deadline.stop();
    endRound();
}

void StartupRadioWait::startRound()
{
    if (m_done || !m_discovery) { return; }
    qCInfo(lcConnection) << "Startup: looking for" << m_saved.info.macAddress << "again,"
                         << remainingMs() / 1000 << "s left";
    if (looksForMac(m_saved)) {
        // The Fast profile only for a scan this round starts itself.
        m_setFastProfile = !m_discovery->isScanRunning();
        if (m_setFastProfile) { m_discovery->setProfile(DiscoveryProfile::Fast); }
        auto* wait = new PinnedRadioWait(m_discovery, m_saved.info.macAddress, this);
        m_round = wait;
        connect(wait, &PinnedRadioWait::found, this, &StartupRadioWait::onRadioFound);
        connect(wait, &PinnedRadioWait::gaveUp, this, &StartupRadioWait::onRoundEmpty);
        wait->start();
        return;
    }
    auto* check = new RadioIdentityCheck(m_discovery, m_saved.info, this);
    m_round = check;
    connect(check, &RadioIdentityCheck::answered, this, &StartupRadioWait::onRadioFound);
    connect(check, &RadioIdentityCheck::failed, this, [this, check](const QString& reason) {
        if (!check->differentRadioAnswered()) {
            onRoundEmpty();
            return;
        }
        stop();
        emit differentRadio(reason);
    });
    check->start();
}

// The round object may be the one whose signal is being handled.
void StartupRadioWait::endRound()
{
    if (m_round) {
        disconnect(m_round, nullptr, this, nullptr);
        m_round->deleteLater();
        m_round = nullptr;
    }
    if (m_setFastProfile && m_discovery) {
        m_discovery->setProfile(DiscoveryProfile::SafeDefault);
    }
    m_setFastProfile = false;
}

void StartupRadioWait::onRadioFound(const RadioInfo& info)
{
    // The time does not run out while the owner connects.
    m_deadline.stop();
    const RadioInfo radio = info;
    endRound();
    emit found(radio);
}

void StartupRadioWait::onRoundEmpty()
{
    endRound();
    if (looksForMac(m_saved) && m_discovery) {
        // The scan heard another radio at this one's saved address.
        const QList<RadioInfo> listed = m_discovery->discoveredRadios();
        for (const RadioInfo& other : listed) {
            if (!m_saved.info.address.isNull() && other.address.isEqual(m_saved.info.address)) {
                stop();
                emit differentRadio(RadioIdentityCheck::differentRadioReason(m_saved.info, other));
                return;
            }
        }
    }
    if (remainingMs() <= 0) {
        onTimeUp();
        return;
    }
    m_pause.start(s_pauseMs);
}

void StartupRadioWait::onTimeUp()
{
    if (m_done) { return; }
    stop();
    qCInfo(lcConnection) << "Startup: gave up on" << m_saved.info.macAddress;
    emit timedOut();
}

} // namespace NereusSDR
