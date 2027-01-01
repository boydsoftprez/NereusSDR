#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/core/accessories/TransverterFacade.h  (NereusSDR)
// =================================================================
//
// The mirrored `transverters` object (transvertersVersion 1): the Core's
// transverters, and the one way to change them from Setup, here or in a
// remote window.
//
//   json      {ready, tunePowerFromTransverter, transverters: [{slot, name,
//             enabled, beginMhz, endMhz, loMhz, loErrorKhz, rxGainDb, input,
//             transmitThrough}]}. Empty while Transverters is on the unbuilt
//             list. `ready` is false until the Core has seen a radio.
//   revision  moves by one each time `json` changes, and at no other time.
//
// On the Core it follows RadioModel's TransverterTable, and an edit goes to
// that table, which refuses what it cannot use. In a remote window it fills
// the window's own table with what the Core last sent, and an edit goes to
// the Core as a transverter.* verb. The window shows it at once and takes the
// Core's values back when the Core refuses. Design:
// docs/architecture/2026-10-25-transverter-design.md, section 5.11.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28: changed() also when unavailableReason() does. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariant>

namespace NereusSDR {

class RadioModel;
struct Transverter;

class NEREUS_CORE_EXPORT TransverterFacade final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString json READ json NOTIFY changed)
    Q_PROPERTY(quint32 revision READ revision NOTIFY changed)

public:
    // What Setup's boxes take, and so all a remote edit may bring.
    // From Thetis Console/xvtr.cs:3925-3943, 3436-3454, 4414-4432, 1614-1632
    // [v2.10.3.15]: udFreqBegin0 and udFreqEnd0 (0 to 99000), udLOOffset0
    // (-144 to 99000), udRXGain0 (-100 to 100).
    static constexpr double kMaxFrequencyMhz = 99000.0;
    static constexpr double kMinLoMhz        = -144.0;
    static constexpr double kMaxLoMhz        = 99000.0;
    static constexpr double kMaxRxGainDb     = 100.0;

    explicit TransverterFacade(RadioModel* model);

    QString json() const { return m_json; }
    quint32 revision() const { return m_revision; }

    /// Why Setup cannot change the transverters here: a remote window whose
    /// Core does not share them. Empty when it can.
    QString unavailableReason() const;
    /// A radio's transverters are here to be changed.
    bool hasRadio() const;

    // ── Edits from Setup ─────────────────────────────────────────────────
    /// As TransverterTable::setSlot: false when the table refuses `value`.
    bool setSlot(int slot, const Transverter& value);
    /// The slot taken, or -1: none is free, or the Core is still to say.
    int addSlot();
    void removeSlot(int slot);
    void setTunePowerFromTransverter(bool on);
    /// The RF power the transverter remembers, 0 to 100.
    void setPower(int slot, int percent);

    // ── The Core's side of a remote edit ─────────────────────────────────
    /// Changes the fields named and keeps the others. Returns why not, or
    /// empty. Refuses what Setup would not let the operator enter.
    QString applyRemoteEdit(int slot, const QJsonObject& fields);
    /// True when `fields` changes where or through what it transmits: the
    /// range, the LO, its error or the transmit output. Only a device that
    /// may transmit changes those.
    static bool changesTransmit(const QJsonObject& fields);
    QString applyRemoteRemove(int slot);
    QString applyRemotePower(int slot, int percent);

    // ── A remote window's copy ───────────────────────────────────────────
    /// True when the property is one of this object's.
    bool applyStationValue(const QByteArray& propertyName, const QVariant& value);
    void clearStationValues();
    /// The Core refused an edit: its values are shown again.
    void restoreStationValues();

signals:
    /// The transverters, or why they cannot be changed here.
    void changed();

private:
    bool isRemote() const;
    void refresh();
    void send(const QString& verb, const QJsonObject& arguments);

    RadioModel* m_model;
    QString m_json;
    QString m_reasonTold;   // unavailableReason() as last signaled
    quint32 m_revision{0};
    bool m_stationReady{false};
};

} // namespace NereusSDR
