// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - SpotTableModel: QAbstractTableModel wrapping a bounded
// QVector<DxSpot> with 8 columns (Time, Freq, DxCall, Comment, Spotter,
// Band, Mode, Source). Newest spot at row 0; bounded at 500 (default).
// addSpot / addSpots / clear / setMaxSpots / freqAtRow API. Used by the
// DX cluster + spot-collector + RBN + WSJT-X + POTA + FreeDV + PSK
// dialogs (Phase F SpotHubDialog).
//
// Ported from AetherSDR src/gui/DxClusterDialog.h:33-58 [@0cd4559].
// AetherSDR is (C) its contributors and is licensed GPL-3.0-or-later
// (see https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// Modification history (NereusSDR):
//   2026-05-11  J.J. Boyd / KG4VCF  Phase 3J-2 Task D2. Initial port.
//                                    AetherSDR's "AetherSDR" namespace
//                                    becomes "NereusSDR". Both
//                                    SpotTableModel and BandFilterProxy
//                                    lived inline in AetherSDR's
//                                    DxClusterDialog.h:33-75 (with
//                                    implementations in
//                                    DxClusterDialog.cpp:75-226);
//                                    extracted to standalone src/models/
//                                    files so the SpotHubDialog (Phase F)
//                                    can reuse them. 8-column enum
//                                    (ColTime, ColFreq, ColDxCall,
//                                    ColComment, ColSpotter, ColBand,
//                                    ColMode, ColSource, ColCount)
//                                    preserved verbatim. Public surface
//                                    (addSpot, addSpots, clear,
//                                    setMaxSpots, freqAtRow, extractMode,
//                                    rowCount, columnCount, data,
//                                    headerData) preserved verbatim.
//                                    Default cap of 500 spots
//                                    (m_maxSpots{500}) preserved
//                                    verbatim. AI tooling: Anthropic
//                                    Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Rotor control plan Task 8: a ninth
//                                    column, ColBearing (appended, so the
//                                    eight above keep their numbers): the
//                                    Core's bearing to the spot, else the
//                                    one setBearingResolver works out.
//                                    AI-assisted via Anthropic Claude Code.

#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QPointer>

#include <functional>

#include "core/DxSpot.h"

namespace NereusSDR {

class DxccColorProvider;

// From AetherSDR src/gui/DxClusterDialog.h:33-58 [@0cd4559]
class SpotTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column { ColTime, ColFreq, ColDxCall, ColComment, ColSpotter, ColBand, ColMode, ColSource,
                  ColBearing, ColCount };
    static QString extractMode(const QString& comment);
    /// NereusSDR addition: what the spot's source says, else its comment.
    static QString modeOf(const DxSpot& spot);

    explicit SpotTableModel(QObject* parent = nullptr) : QAbstractTableModel(parent) {}

    int rowCount(const QModelIndex& = {}) const override { return m_spots.size(); }
    int columnCount(const QModelIndex& = {}) const override { return ColCount; }
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setColorProvider(DxccColorProvider* provider);
    void addSpot(const DxSpot& spot);
    void addSpots(const QVector<DxSpot>& spots);
    void clear();
    void setMaxSpots(int max) { m_maxSpots = max; }
    double freqAtRow(int row) const;

    /// Rotor control plan Task 8: a spot's short-path bearing for the
    /// Bearing column when the Core served none (DxSpot::bearingDeg -1):
    /// given the DX call, 0 to under 360, or -1 when there is none.
    using BearingResolver = std::function<double(const QString& call)>;
    void setBearingResolver(BearingResolver resolver);
    /// The row's bearing as the Bearing column shows it: the Core's, else
    /// the resolver's; -1 when there is none.
    double bearingAtRow(int row) const;
    /// The row's Core-served bearing (DxSpot::bearingDeg), -1 when none.
    double servedBearingAtRow(int row) const;

private:
    static QString bandForFreq(double mhz);

    QVector<DxSpot> m_spots;
    int m_maxSpots{500};
    BearingResolver m_bearingResolver;
    QPointer<DxccColorProvider> m_colors;
};

} // namespace NereusSDR
