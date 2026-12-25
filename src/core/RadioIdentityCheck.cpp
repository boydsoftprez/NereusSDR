// =================================================================
// src/core/RadioIdentityCheck.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Tells a different radio from no answer; a
//                 typed-in radio's remembered MAC counts. Idea by Joe Torrey
//                 (WD5Y). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-12-25 - Implemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code. Joe
//                 Torrey (WD5Y) found the fault it fixes.
// =================================================================

#include "core/RadioIdentityCheck.h"

#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "core/RadioRows.h"

#include <QLoggingCategory>

#include <chrono>

namespace NereusSDR {

namespace {

constexpr int kProbeMs = 1500;      // RadioDiscovery::probeAddress()'s own default
constexpr int kBackstopMs = 4000;   // only for a reply sent from another address

// The key an entry typed in without a MAC is saved under (AddCustomRadioDialog).
bool hasMac(const RadioInfo& saved)
{
    return !saved.macAddress.isEmpty()
        && !saved.macAddress.startsWith(QLatin1String("MANUAL:"));
}

} // namespace

bool RadioIdentityCheck::needsAnswer(const RadioInfo& saved)
{
    return saved.modelOverride == HPSDRModel::FIRST
        && saved.firmwareVersion == 0
        && (saved.boardType == HPSDRHW::Unknown || saved.boardType == HPSDRHW::HermesLite);
}

bool RadioIdentityCheck::isAnswerFor(const RadioInfo& saved, const RadioInfo& reported)
{
    if (hasMac(saved)) {
        return saved.macAddress.compare(reported.macAddress, Qt::CaseInsensitive) == 0;
    }
    if (const auto entry = AppSettings::instance().savedRadio(saved.macAddress)) {
        if (!entry->reportedMac.isEmpty()
            && entry->reportedMac.compare(reported.macAddress, Qt::CaseInsensitive) != 0) {
            return false;   // the MAC that answered here before
        }
    }
    return !saved.address.isNull() && saved.address.isEqual(reported.address);
}

RadioInfo RadioIdentityCheck::withAnswer(const RadioInfo& saved, const RadioInfo& reported)
{
    RadioInfo info = reported;
    if (!saved.name.isEmpty()) { info.name = saved.name; }
    info.macAddress = saved.macAddress;
    info.address = saved.address;
    info.port = saved.port;
    info.modelOverride = saved.modelOverride;
    return info;
}

bool RadioIdentityCheck::completeSavedRadios(const RadioInfo& reported)
{
    AppSettings& settings = AppSettings::instance();
    bool changed = false;
    const QList<SavedRadio> radios = settings.savedRadios();
    for (const SavedRadio& saved : radios) {
        if (!needsAnswer(saved.info) || !isAnswerFor(saved.info, reported)) { continue; }
        const RadioInfo info = withAnswer(saved.info, reported);
        if (needsAnswer(info)) { continue; }   // the reply said nothing new
        settings.saveRadio(info, saved.pinToMac, saved.autoConnect);
        changed = true;
    }
    return changed;
}

RadioIdentityCheck::RadioIdentityCheck(RadioDiscovery* discovery, const RadioInfo& saved,
                                       QObject* parent)
    : QObject(parent)
    , m_discovery(discovery)
    , m_saved(saved)
{
    m_backstop.setSingleShot(true);
    connect(&m_backstop, &QTimer::timeout, this, &RadioIdentityCheck::onBackstop);
}

void RadioIdentityCheck::start()
{
    if (!m_discovery) {
        onNoAnswer();
        return;
    }
    connect(m_discovery, &RadioDiscovery::radioDiscovered, this, &RadioIdentityCheck::onRadio);
    connect(m_discovery, &RadioDiscovery::radioUpdated, this, &RadioIdentityCheck::onRadio);
    connect(m_discovery, &RadioDiscovery::probeFailed, this,
            [this](const QHostAddress& address, quint16 port) {
        if (address.isEqual(m_saved.address) && port == m_saved.port) { onNoAnswer(); }
    });
    m_backstop.start(kBackstopMs);
    m_discovery->probeAddress(m_saved.address, m_saved.port, std::chrono::milliseconds(kProbeMs));
}

void RadioIdentityCheck::onRadio(const RadioInfo& reported)
{
    if (m_done) { return; }
    if (isAnswerFor(m_saved, reported)) {
        finish();
        RadioRows::rememberAnswer(m_saved.macAddress, reported);
        qCInfo(lcConnection) << "Saved radio at" << m_saved.address.toString()
                             << "reports board" << static_cast<int>(reported.boardType)
                             << "protocol" << static_cast<int>(reported.protocol);
        emit answered(withAnswer(m_saved, reported));
        return;
    }
    if (m_saved.address.isEqual(reported.address)) {
        finish();
        m_differentRadio = true;
        emit failed(differentRadioReason(m_saved, reported));
    }
}

QString RadioIdentityCheck::differentRadioReason(const RadioInfo& saved, const RadioInfo& reported)
{
    return tr("A different radio (%1) answered at %2. Edit this radio and correct "
              "its MAC address or its IP address.")
        .arg(reported.macAddress, saved.address.toString());
}

void RadioIdentityCheck::onNoAnswer()
{
    if (m_done) { return; }
    finish();
    emit failed(tr("The radio at %1 did not answer, so its model is not known yet. Check that "
                   "it is on and that the address is right, or edit it and choose its model.")
                    .arg(m_saved.address.toString()));
}

void RadioIdentityCheck::onBackstop()
{
    // The quiet period after a disconnect holds the probe back; wait for it.
    if (m_discovery && m_discovery->holdOffRemainingMs() > 0) {
        m_backstop.start(kBackstopMs);
        return;
    }
    onNoAnswer();
}

void RadioIdentityCheck::finish()
{
    m_done = true;
    m_backstop.stop();
    if (m_discovery) { disconnect(m_discovery, nullptr, this, nullptr); }
}

} // namespace NereusSDR
