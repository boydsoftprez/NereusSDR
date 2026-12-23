// =================================================================
// src/core/PaProfileManager.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/setup.cs:23295-23316 (initPAProfiles)
//   Project Files/Source/Console/setup.cs:1920-1959   (RecoverPAProfiles)
//   original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): their rows have a key of their
//                own; a profile saved with both in one is rewritten. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): resetBandToFactory, for a
//                 removed one. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-05-03 — Original implementation for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code. Phase 2 Agent 2B of issue #167.
//   2026-09-25 - R-R3-46 / R-R3-49 (remote-window parity Task 6):
//                 reloadFromSettings(), a read-only reload for the Core
//                 after a window's change and for a remote window.
//                 NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-29 - R-R3-49 / R-IOS-18: profileSaved, bankLoaded and defaultProfileName,
//                 for the Core's paProfiles mirror and verbs. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-18 - load() moves an untouched stored "Default - ANAN_G2E"
//                 from the old shared ANAN7000D gain row to the G2E's own
//                 53.0 dB row (PaGainProfile.cpp). NereusSDR-original.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-21 - The G2E move runs band by band: each untouched band
//                 160 m to 6 m moves, every edited band is kept.
//                 NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): a copied profile saved before
//                 their rows takes the connected radio's gains for them.
//                 J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

// --- From setup.cs ---

//=================================================================
// setup.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to:
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// no-port-check: NereusSDR-original file; Thetis-derived handler logic
// is cited inline below.

#include "PaProfileManager.h"

#include "AppSettings.h"
#include "LogCategories.h"
#include "PaGainProfile.h"
#include "models/Band.h"

#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

QString profilePathPrefix(const QString& mac)
{
    return QStringLiteral("hardware/%1/pa/profile/").arg(mac);
}

QString profileBlobKeyFor(const QString& mac, const QString& name)
{
    return profilePathPrefix(mac) + name;
}

// The transverters' rows. A key of their own: a version without them reads
// the profile's only at its own field count.
QString transverterRowsKeyFor(const QString& mac, const QString& name)
{
    return QStringLiteral("hardware/%1/pa/transverterProfile/%2").arg(mac, name);
}

QString manifestKey(const QString& mac)
{
    return profilePathPrefix(mac) + QStringLiteral("_names");
}

QString activeKey(const QString& mac)
{
    return profilePathPrefix(mac) + QStringLiteral("active");
}

// Map HPSDRModel enum values to their C#-compatible enum names. These match
// the Thetis enum identifiers exactly so factory profile names round-trip
// across implementations (e.g. ANAN_G2 → "ANAN_G2" not "ANAN-G2").
const char* modelEnumName(HPSDRModel m) noexcept
{
    switch (m) {
        case HPSDRModel::HPSDR:        return "HPSDR";
        case HPSDRModel::HERMES:       return "HERMES";
        case HPSDRModel::ANAN10:       return "ANAN10";
        case HPSDRModel::ANAN10E:      return "ANAN10E";
        case HPSDRModel::ANAN100:      return "ANAN100";
        case HPSDRModel::ANAN100B:     return "ANAN100B";
        case HPSDRModel::ANAN100D:     return "ANAN100D";
        case HPSDRModel::ANAN200D:     return "ANAN200D";
        case HPSDRModel::ORIONMKII:    return "ORIONMKII";
        case HPSDRModel::ANAN7000D:    return "ANAN7000D";
        case HPSDRModel::ANAN8000D:    return "ANAN8000D";
        case HPSDRModel::ANAN_G2:      return "ANAN_G2";
        case HPSDRModel::ANAN_G2_1K:   return "ANAN_G2_1K";
        case HPSDRModel::ANVELINAPRO3: return "ANVELINAPRO3";
        case HPSDRModel::HERMESLITE:   return "HERMESLITE";
        case HPSDRModel::REDPITAYA:    return "REDPITAYA";
        case HPSDRModel::ANAN_G2E:     return "ANAN_G2E";  // //N1GP G2E added
        case HPSDRModel::FIRST:
        case HPSDRModel::LAST:         return "Unknown";
    }
    return "Unknown";
}

QString defaultProfileNameForModel(HPSDRModel model)
{
    // Thetis setup.cs:23309 [v2.10.3.13] — "Default - " + model.ToString()
    // (C# enum.ToString() yields the enum name). NereusSDR uses the same
    // name format so manifest entries can be cross-referenced byte-for-byte
    // with Thetis-formatted profile names.
    return QStringLiteral("Default - ") +
           QString::fromLatin1(modelEnumName(model));
}

// Reverse-map a "Default - <model>" name back to the corresponding
// HPSDRModel. For any name that doesn't match the prefix, returns FIRST
// (which the Bypass path handles via its own branch in seedFactoryProfile).
// From Thetis setup.cs:23394 [v2.10.3.15] — iterate n < (int)HPSDRModel.LAST
// so future SKU additions auto-include without updating this loop bound.
HPSDRModel modelFromFactoryName(const QString& name) noexcept
{
    for (int n = static_cast<int>(HPSDRModel::HPSDR);
         n < static_cast<int>(HPSDRModel::LAST); ++n) {
        const HPSDRModel m = static_cast<HPSDRModel>(n);
        if (name == QStringLiteral("Default - ") +
                    QString::fromLatin1(modelEnumName(m))) {
            return m;
        }
    }
    return HPSDRModel::FIRST;
}

// The string the Thetis Setup → PA Gain editor uses for the bypass entry.
// From Thetis setup.cs:23314 [v2.10.3.13] — `_sPA_PROFILE_BYPASS = "Bypass"`.
constexpr const char* kBypassProfileName = "Bypass";

// NereusSDR-original (2026-10-18). The 160 m to 6 m gains every stored
// "Default - ANAN_G2E" was seeded with before the G2E got its own row:
// the Thetis ANAN7000D row, from Thetis clsHardwareSpecific.cs:698-713
// [v2.10.3.15]. Kept here, not read from PaGainProfile, so the check
// still means "the old G2E seed" if that row ever changes.
constexpr float kOldG2eHfGains[] = {
    47.9f, 50.5f, 50.8f, 50.8f, 50.9f, 50.9f,
    50.5f, 47.0f, 47.9f, 46.5f, 44.6f
};
constexpr int kOldG2eHfBandCount =
    static_cast<int>(sizeof(kOldG2eHfGains) / sizeof(kOldG2eHfGains[0]));

// True when band `band` of `p` still holds the old G2E seed `oldGain`
// with no drive-step adjusts. A band the user edited (a different gain,
// or any adjust) makes it false, and that band is left alone.
bool bandHoldsOldG2eSeed(const PaProfile& p, Band band, float oldGain) noexcept
{
    constexpr float kTolerance = 0.005f;
    if (std::fabs(p.getGainForBand(band) - oldGain) > kTolerance) {
        return false;
    }
    for (int step = 0; step < PaProfile::kDriveSteps; ++step) {
        if (p.getAdjust(band, step) != 0.0f) {
            return false;
        }
    }
    return true;
}

}  // namespace

// ---------------------------------------------------------------------------
// Construction / dtor
// ---------------------------------------------------------------------------

PaProfileManager::PaProfileManager(QObject* parent)
    : QObject(parent)
{
}

PaProfileManager::~PaProfileManager() = default;

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void PaProfileManager::setMacAddress(const QString& mac)
{
    m_mac = mac;
}

void PaProfileManager::load(HPSDRModel connectedModel)
{
    if (m_mac.isEmpty()) {
        return;
    }

    m_connectedModel = connectedModel;
    QStringList names = readManifest();
    const bool firstLaunch = names.isEmpty();

    if (firstLaunch) {
        // First-launch seed.
        // From Thetis setup.cs:23295-23316 [v2.10.3.13] — initPAProfiles
        // builds one "Default - <model>" entry per HPSDRModel.LAST iteration
        // plus one "Bypass" profile. NereusSDR persists each profile blob
        // under hardware/<mac>/pa/profile/<name> as its dataToString() form.
        const QStringList factoryNames = factoryProfileNames();
        for (const QString& name : factoryNames) {
            const bool isBypass =
                (name == QString::fromLatin1(kBypassProfileName));
            // Bypass uses HPSDRModel::FIRST sentinel — the PaProfile
            // constructor maps that to the all-100.0f bypass row via
            // PaGainProfile (Thetis precedent: setup.cs:23314 passes
            // HPSDRModel.FIRST so ResetGainDefaultsForModel hits the
            // sentinel branch).
            const HPSDRModel modelForRow =
                isBypass ? HPSDRModel::FIRST
                         : modelFromFactoryName(name);
            seedFactoryProfile(name, modelForRow, isBypass);
        }
        names = factoryNames;
        writeManifest(names);
        emit profileListChanged();
    } else {
        // Reconnect path. Stored profiles win over factory defaults.
        // From Thetis setup.cs:1920-1959 [v2.10.3.13] — RecoverPAProfiles
        // reads the persisted blobs into _PAProfiles, replacing any
        // factory defaults with the same name. NereusSDR does the same:
        // pull each profile blob from AppSettings into the in-memory cache.
        m_profiles.clear();
        for (const QString& name : names) {
            PaProfile p;
            if (readProfileBlob(name, p)) {
                m_profiles.insert(name, p);
                // Written with every row in one string by a development
                // version: into its two keys.
                if (storedJoined(name)) {
                    writeProfileBlob(name, p);
                }
            }
        }

        // NereusSDR-original (2026-10-18): the G2E's factory row moved off
        // the shared ANAN7000D row, which overdrives the G2E, to its own
        // 53.0 dB row. Stored profiles win over factory values, so an
        // existing "Default - ANAN_G2E" would keep the old gains. Move it
        // band by band (2026-10-21): each band 160 m to 6 m that still
        // holds the old seed with no adjusts takes the new row's value;
        // every band the user edited keeps its stored gain and adjusts.
        // Max-power settings and bands outside 160 m to 6 m stay as
        // stored. Moved bands no longer match the old seed, so a later
        // connect moves nothing.
        const QString g2eDefault =
            defaultProfileNameForModel(HPSDRModel::ANAN_G2E);
        auto g2eIt = m_profiles.find(g2eDefault);
        if (g2eIt != m_profiles.end() && g2eIt->isFactoryDefault()
            && g2eIt->model() == HPSDRModel::ANAN_G2E) {
            int moved = 0;
            int kept = 0;
            for (int n = 0; n < kOldG2eHfBandCount; ++n) {
                const Band band = static_cast<Band>(n);
                if (bandHoldsOldG2eSeed(*g2eIt, band, kOldG2eHfGains[n])) {
                    g2eIt->setGainForBand(
                        band, defaultPaGainsForBand(HPSDRModel::ANAN_G2E, band));
                    ++moved;
                } else {
                    ++kept;
                }
            }
            if (moved > 0) {
                writeProfileBlob(g2eDefault, *g2eIt);
                qCInfo(lcDsp) << "PA profile" << g2eDefault << "moved" << moved
                              << "bands from the old shared gain row to the G2E row;"
                              << kept << "edited bands kept";
            }
        }

        // 2026-05-22 bench-finding (ANAN-G2E port): existing per-MAC
        // manifests created BEFORE a new HPSDRModel SKU lands won't
        // contain the new "Default - <model>" entry, even after the
        // factoryProfileNames() loop is updated.  PaSetupPages filters
        // the combo down to `Default - <connectedModel>` + user profiles
        // (per Thetis setup.cs:23341-23344 [v2.10.3.13]), so the dropdown
        // is empty for the new SKU until the user manually creates one.
        //
        // Backfill: any factory profile name now in factoryProfileNames()
        // that isn't in the existing manifest gets seeded with the
        // canonical PaGainProfile values and added to the manifest.
        // User-customized profiles are untouched.
        const QStringList factory = factoryProfileNames();
        bool addedAny = false;
        for (const QString& fname : factory) {
            if (!names.contains(fname)) {
                const bool isBypass =
                    (fname == QString::fromLatin1(kBypassProfileName));
                const HPSDRModel modelForRow =
                    isBypass ? HPSDRModel::FIRST
                             : modelFromFactoryName(fname);
                seedFactoryProfile(fname, modelForRow, isBypass);
                names.append(fname);
                addedAny = true;
            }
        }
        if (addedAny) {
            std::sort(names.begin(), names.end());
            writeManifest(names);
            emit profileListChanged();
        }
    }

    // Active-profile-on-connect (NereusSDR-spin):
    //   1. Stored active in manifest AND visible under current connectedModel?
    //      Use it.  Visible = NOT a factory-default for some other model.
    //   2. Else if "Default - <connectedModel>" exists, use it.
    //   3. Else fall back to the first profile in the sorted manifest.
    //
    // 2026-05-22 bench-finding (ANAN-G2E port): previously this resolver
    // accepted any storedActive that was in the manifest, even if it was
    // a `Default - <other model>` that PaSetupPages' combo filter
    // (userVisibleProfileNames) would hide.  Symptom on the bench: G2E
    // connect → storedActive = "Default - HERMES" from prior testing →
    // resolver kept it → Hermes 41 dB gains applied to G2E → 1 W slider
    // produced 29 W out.  Adding a `is the storedActive visible?` check
    // so that an obviously-wrong inherited factory default gets switched
    // to the model-appropriate one on connect.  User-customised profiles
    // are always visible and so always retain priority.
    const QString storedActive = readActiveKey();
    QString resolved;
    bool storedActiveVisible = false;
    if (!storedActive.isEmpty() && names.contains(storedActive)) {
        const PaProfile* p = profileByName(storedActive);
        // Visible if user-customised (!isFactoryDefault) OR if it's a
        // factory default for THIS connected model (or for FIRST/Bypass
        // sentinel which is always visible when explicitly selected).
        if (!p) {
            storedActiveVisible = false;
        } else if (!p->isFactoryDefault()) {
            storedActiveVisible = true;
        } else if (p->model() == connectedModel) {
            storedActiveVisible = true;
        } else if (storedActive == QString::fromLatin1(kBypassProfileName)) {
            storedActiveVisible = true;
        }
    }
    if (storedActiveVisible) {
        resolved = storedActive;
    } else {
        const QString defaultName = defaultProfileNameForModel(connectedModel);
        if (names.contains(defaultName)) {
            resolved = defaultName;
        } else if (!names.isEmpty()) {
            QStringList sorted = names;
            std::sort(sorted.begin(), sorted.end());
            resolved = sorted.first();
        }
    }

    m_activeProfileName = resolved;
    if (!resolved.isEmpty()) {
        writeActiveKey(resolved);
    }
    emit bankLoaded();
}

// R-R3-46 / R-R3-49 (remote-window parity Task 6). NereusSDR-original: a
// read-only reload of what load() reads, with no seeding and no writes, so
// it can run in a remote window (whose writes would go to the Core) and on
// the Core after a window's change.
void PaProfileManager::reloadFromSettings(HPSDRModel connectedModel)
{
    m_connectedModel = connectedModel;
    if (m_mac.isEmpty()) {
        return;
    }
    const QStringList names = readManifest();
    QHash<QString, PaProfile> profiles;
    for (const QString& name : names) {
        PaProfile p;
        if (readProfileBlob(name, p)) {
            profiles.insert(name, p);
        }
    }
    QStringList oldNames = m_profiles.keys();
    QStringList newNames = profiles.keys();
    std::sort(oldNames.begin(), oldNames.end());
    std::sort(newNames.begin(), newNames.end());
    const bool listChanged = oldNames != newNames;
    bool dataChanged = false;
    for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it) {
        const auto old = m_profiles.constFind(it.key());
        if (old != m_profiles.constEnd()
            && !old.value().storesAs(it.value())) {
            dataChanged = true;
        }
    }
    m_profiles = profiles;

    const QString storedActive = readActiveKey();
    const bool activeChanged = !storedActive.isEmpty() && storedActive != m_activeProfileName
        && m_profiles.contains(storedActive);
    if (activeChanged) {
        m_activeProfileName = storedActive;
    }
    if (listChanged) {
        emit profileListChanged();
    }
    if (activeChanged) {
        emit activeProfileChanged(m_activeProfileName);
    }
    if (dataChanged) {
        emit profileDataChanged();
    }
}

QStringList PaProfileManager::profileNames() const
{
    QStringList names = readManifest();
    std::sort(names.begin(), names.end());
    return names;
}

QStringList PaProfileManager::userVisibleProfileNames(
    HPSDRModel connectedModel,
    const QString& currentSelectedName) const
{
    // Faithful port of Thetis's combo filter at setup.cs:23335-23344
    // [v2.10.3.13]:
    //   if (sSelectProfile == _sPA_PROFILE_BYPASS)
    //   {
    //       if (p.ProfileName == _sPA_PROFILE_BYPASS)
    //           comboPAProfile.Items.Add(p.ProfileName);
    //   }
    //   else
    //   {
    //       if ((p.IsDefault && p.Model == HardwareSpecific.Model) || !p.IsDefault)
    //           comboPAProfile.Items.Add(p.ProfileName);
    //   }
    QStringList allNames = readManifest();
    QStringList out;

    const QString bypassName = QString::fromLatin1(kBypassProfileName);
    const bool bypassMode = (currentSelectedName == bypassName);

    for (const QString& name : allNames) {
        if (bypassMode) {
            if (name == bypassName) {
                out.append(name);
            }
            continue;
        }
        const PaProfile* p = profileByName(name);
        if (!p) {
            // Manifest entry without a loaded blob — shouldn't happen but
            // skip defensively to avoid emitting ghost names.
            continue;
        }
        const bool isDefault = p->isFactoryDefault();
        if (isDefault) {
            if (p->model() == connectedModel) {
                out.append(name);
            }
            // Else: hidden — `Default - <other model>` would apply the
            // wrong gain row to this radio.
        } else {
            // User-customised profile — always visible.
            out.append(name);
        }
    }

    std::sort(out.begin(), out.end());
    return out;
}

QString PaProfileManager::activeProfileName() const
{
    return m_activeProfileName;
}

const PaProfile* PaProfileManager::profileByName(const QString& name) const
{
    auto it = m_profiles.find(name);
    if (it == m_profiles.end()) {
        return nullptr;
    }
    return &it.value();
}

const PaProfile* PaProfileManager::activeProfile() const
{
    if (m_activeProfileName.isEmpty()) {
        return nullptr;
    }
    return profileByName(m_activeProfileName);
}

bool PaProfileManager::setActiveProfile(const QString& name)
{
    if (m_mac.isEmpty()) {
        return false;
    }

    const QStringList names = readManifest();
    if (!names.contains(name)) {
        return false;
    }

    m_activeProfileName = name;
    writeActiveKey(name);
    emit activeProfileChanged(name);
    return true;
}

bool PaProfileManager::saveProfile(const QString& rawName, const PaProfile& profile)
{
    if (m_mac.isEmpty()) {
        return false;
    }

    // Comma-strip on save — keeps the comma-separated manifest unambiguous.
    // Thetis precedent: setup.cs:9550-9552 [v2.10.3.13] (TX-profile flow)
    //   no more , in profile names, because it will make the tci tx profile messages look like they have multiple parts
    //   existing ones will cause issues no doubt, but just not worth the effort to reparse the database
    // PA profiles aren't sent over TCI today, but applying the same rule
    // here keeps PaProfileManager and MicProfileManager consistent.
    QString name = rawName;
    name.replace(QLatin1Char(','), QLatin1Char('_'));

    if (name.isEmpty()) {
        return false;
    }

    writeProfileBlob(name, profile);
    m_profiles.insert(name, profile);

    QStringList names = readManifest();
    const bool wasInList = names.contains(name);
    if (!wasInList) {
        names.append(name);
        writeManifest(names);
        emit profileListChanged();
    }
    emit profileSaved(name);
    return true;
}

void PaProfileManager::resetBandToFactory(const QString& mac, Band band)
{
    if (mac.isEmpty()) {
        return;
    }
    // A disconnect clears the MAC but keeps the radio's profiles in memory.
    const QString connectedMac = m_mac;
    m_mac = mac;
    bool changed = false;
    for (auto it = m_profiles.begin(); it != m_profiles.end(); ++it) {
        PaProfile reset = it.value();
        reset.resetBandToFactory(band, m_connectedModel);
        if (!reset.storesAs(it.value())) {
            it.value() = reset;
            writeProfileBlob(it.key(), reset);
            changed = true;
        }
    }
    m_mac = connectedMac;
    if (changed) {
        emit profileDataChanged();
    }
}

QString PaProfileManager::defaultProfileName(HPSDRModel model)
{
    return defaultProfileNameForModel(model);
}

bool PaProfileManager::deleteProfile(const QString& name)
{
    if (m_mac.isEmpty()) {
        return false;
    }

    QStringList names = readManifest();

    // Last-profile guard. Thetis precedent: setup.cs:9617-9624 [v2.10.3.13]
    //   if (comboTXProfileName.Items.Count == 1) { MessageBox.Show("It is not
    //   possible to delete the last remaining TX profile."); return; }
    // Same rule applied to PA profiles for consistency with MicProfileManager.
    if (names.size() <= 1) {
        qCWarning(lcDsp)
            << "It is not possible to delete the last remaining PA profile";
        return false;
    }

    if (!names.contains(name)) {
        return false;
    }

    removeProfileBlob(name);
    m_profiles.remove(name);
    names.removeAll(name);
    writeManifest(names);

    // Active fallback. If we just deleted the active profile, fall back to
    // the lexicographically-first remaining profile (same surface the UI
    // sees via profileNames()).
    if (m_activeProfileName == name) {
        QStringList sorted = names;
        std::sort(sorted.begin(), sorted.end());
        const QString fallback = sorted.first();
        m_activeProfileName = fallback;
        writeActiveKey(fallback);
        emit activeProfileChanged(fallback);
    }

    emit profileListChanged();
    return true;
}

void PaProfileManager::regenerateFactoryDefaults(HPSDRModel connectedModel)
{
    Q_UNUSED(connectedModel);  // factory rows are pulled from each row's own
                                // model (not the connected one) — connected
                                // model only matters for the initial active-
                                // selection logic in load().

    if (m_mac.isEmpty()) {
        return;
    }

    QStringList names = readManifest();
    const QStringList factoryNames = factoryProfileNames();

    // Re-seed every factory entry. Custom profiles (any name not in
    // factoryNames) are left untouched — the user's Reset Defaults click
    // refreshes only canonical rows.
    bool manifestChanged = false;
    for (const QString& name : factoryNames) {
        const bool isBypass =
            (name == QString::fromLatin1(kBypassProfileName));
        const HPSDRModel modelForRow =
            isBypass ? HPSDRModel::FIRST
                     : modelFromFactoryName(name);
        seedFactoryProfile(name, modelForRow, isBypass);
        if (!names.contains(name)) {
            names.append(name);
            manifestChanged = true;
        }
    }

    if (manifestChanged) {
        writeManifest(names);
        emit profileListChanged();
    }
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

QStringList PaProfileManager::readManifest() const
{
    if (m_mac.isEmpty()) {
        return {};
    }
    const QString raw = AppSettings::instance().value(manifestKey(m_mac)).toString();
    if (raw.isEmpty()) {
        return {};
    }
    QStringList names = raw.split(QLatin1Char(','), Qt::SkipEmptyParts);
    names.removeDuplicates();
    return names;
}

void PaProfileManager::writeManifest(const QStringList& names)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(manifestKey(m_mac),
                                      names.join(QLatin1Char(',')));
}

QString PaProfileManager::readActiveKey() const
{
    if (m_mac.isEmpty()) {
        return {};
    }
    return AppSettings::instance().value(activeKey(m_mac)).toString();
}

void PaProfileManager::writeActiveKey(const QString& name)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(activeKey(m_mac), name);
}

void PaProfileManager::writeProfileBlob(const QString& name, const PaProfile& profile)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings& settings = AppSettings::instance();
    settings.setValue(profileBlobKeyFor(m_mac, name), profile.dataToString());
    // Rows a reader fills in by itself are not written; once stored, they
    // are kept in step.
    const QString rowsKey = transverterRowsKeyFor(m_mac, name);
    PaProfile unstored;
    const QString rows = profile.transverterRowsToString();
    if (settings.contains(rowsKey)
            ? settings.value(rowsKey).toString() != rows
            : !readProfileText(profile.dataToString(), unstored)
                  || unstored.transverterRowsToString() != rows) {
        settings.setValue(rowsKey, rows);
    }
}

bool PaProfileManager::storedJoined(const QString& name) const
{
    return AppSettings::instance().value(profileBlobKeyFor(m_mac, name)).toString()
               .count(QLatin1Char('|')) + 1 == PaProfile::kJoinedFieldCount;
}

bool PaProfileManager::readProfileText(const QString& text, PaProfile& outProfile) const
{
    if (!outProfile.dataFromString(text, m_connectedModel)) {
        return false;
    }
    // The bypass profile's rows are its own, not a radio's (seedFactoryProfile).
    if (outProfile.isFactoryDefault() && outProfile.model() == HPSDRModel::FIRST
        && text.count(QLatin1Char('|')) + 1 != PaProfile::kJoinedFieldCount) {
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const Band band = bandForTransverterSlot(slot);
            outProfile.setGainForBand(band, bypassPaGainsForBand(band));
        }
    }
    return true;
}

bool PaProfileManager::readProfileBlob(const QString& name, PaProfile& outProfile) const
{
    if (m_mac.isEmpty()) {
        return false;
    }
    const AppSettings& settings = AppSettings::instance();
    const QString blob = settings.value(profileBlobKeyFor(m_mac, name)).toString();
    if (blob.isEmpty() || !readProfileText(blob, outProfile)) {
        return false;
    }
    if (!storedJoined(name)) {
        outProfile.transverterRowsFromString(
            settings.value(transverterRowsKeyFor(m_mac, name)).toString());
    }
    return true;
}

void PaProfileManager::removeProfileBlob(const QString& name)
{
    if (m_mac.isEmpty()) {
        return;
    }
    AppSettings::instance().remove(profileBlobKeyFor(m_mac, name));
    AppSettings::instance().remove(transverterRowsKeyFor(m_mac, name));
}

void PaProfileManager::seedFactoryProfile(const QString& name,
                                           HPSDRModel modelForDefaults,
                                           bool isBypass)
{
    // Thetis setup.cs:23309 [v2.10.3.13] passes isFactoryDefault=true so
    // PaProfile::PaProfile(name, model, true) builds a row with the
    // canonical PaGainProfile values via ResetGainDefaultsForModel.
    PaProfile p(name, modelForDefaults, /*isFactoryDefault=*/true);

    // NereusSDR-spin: the Bypass profile must use the all-100.0f sentinel
    // row from `bypassPaGainsForBand` (PaGainProfile.h), NOT the
    // HPSDRModel::FIRST row from `defaultPaGainsForBand` (which Thetis
    // groups with HERMES at 41.x dB). The 100.0f sentinel triggers the
    // gbb >= 99.5 short-circuit in `TransmitModel::computeAudioVolume`
    // (Phase 3B), giving callers a linear-fallback path that's the
    // documented purpose of the Bypass entry.
    if (isBypass) {
        for (int n = 0; n < PaProfile::kBandCount; ++n) {
            const Band band = PaProfile::bandForRow(n);
            p.setGainForBand(band, bypassPaGainsForBand(band));
        }
    }

    writeProfileBlob(name, p);
    m_profiles.insert(name, p);
}

QStringList PaProfileManager::factoryProfileNames()
{
    // From Thetis setup.cs:23394 [v2.10.3.15] — initPAProfiles loops
    // for (int n = 0; n < (int)HPSDRModel.LAST; n++) and adds one
    // "Default - <model>" per iteration, then appends one "Bypass" entry.
    // NereusSDR walks the same enum range (HPSDR=0 .. LAST exclusive) and
    // appends Bypass at the end — manifest order matches Thetis combo order.
    // Using < LAST (not <= REDPITAYA) means future SKU additions auto-include.
    QStringList out;
    for (int n = static_cast<int>(HPSDRModel::HPSDR);
         n < static_cast<int>(HPSDRModel::LAST); ++n) {
        const HPSDRModel m = static_cast<HPSDRModel>(n);
        out.append(QStringLiteral("Default - ") +
                   QString::fromLatin1(modelEnumName(m)));
    }
    out.append(QString::fromLatin1(kBypassProfileName));
    return out;
}

}  // namespace NereusSDR
