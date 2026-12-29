#pragma once
// no-port-check: NereusSDR-original helper for Setup > Hardware > OC Outputs.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/setup/hardware/OcDxColumns.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. The Anvelina PRO III's DX OUT 7 to 10 beside pins 1
// to 7 on the OC Outputs pages, shown only while they follow the band.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include <QCoreApplication>
#include <QGridLayout>
#include <QList>
#include <QString>
#include <QWidget>

#include "core/OcMatrix.h"
#include "models/RadioModel.h"

namespace NereusSDR {

// The number on the board of a DX pin, 7 to 10.
inline int ocDxOutput(int pin)
{
    return pin - OcMatrix::kPinCount + OcMatrix::kFirstDxOutput;
}

// "P3", or "DX OUT 7" over two lines, for the top of a pin's column.
inline QString ocPinHeader(int pin)
{
    return OcMatrix::isDxPin(pin)
        ? QCoreApplication::translate("OcOutputs", "DX OUT\n%1").arg(ocDxOutput(pin))
        : QCoreApplication::translate("OcOutputs", "P%1").arg(pin + 1);
}

// "OC pin 3", "DX OUT 7", or "DX OUT 7 (Linear)" with the operator's name.
inline QString ocPinName(const RadioModel* model, int pin)
{
    if (!OcMatrix::isDxPin(pin)) {
        return QCoreApplication::translate("OcOutputs", "OC pin %1").arg(pin + 1);
    }
    const int out = ocDxOutput(pin);
    const QString own = model != nullptr ? model->anvelinaDxOutputs().label(out).trimmed() : QString();
    const QString name = QCoreApplication::translate("OcOutputs", "DX OUT %1").arg(out);
    return own.isEmpty() ? name : QStringLiteral("%1 (%2)").arg(name, own);
}

// The DX cells of one grid. Hidden, they leave the grid as it is on a radio
// without them.
class OcDxColumns
{
public:
    static constexpr int kColumnWidth = 54;

    void add(QGridLayout* grid, int column, QWidget* cell)
    {
        cell->hide();
        m_cells.append({grid, column, cell});
    }
    void setShown(bool shown)
    {
        for (const Cell& cell : std::as_const(m_cells)) {
            cell.widget->setVisible(shown);
            cell.grid->setColumnMinimumWidth(cell.column, shown ? kColumnWidth : 0);
        }
    }

private:
    struct Cell {
        QGridLayout* grid;
        int column;
        QWidget* widget;
    };
    QList<Cell> m_cells;
};

} // namespace NereusSDR
