// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
//
// Audio Chain inspector: the receive or transmit audio stages in signal
// order, with a live meter at each observable stage and the stage's current
// setting. Read-only measurement; adjustments stay on the existing controls
// (mic gain, EQ, CFC, leveler, ALC, AF, volume, RX EQ, NR) so nothing in the
// established path changes unless the operator moves it.
#pragma once

#include <QDialog>
#include <QString>
#include <QVector>

class QLabel;
class QProgressBar;
class QTimer;
class QVBoxLayout;

namespace NereusSDR {

class RadioModel;

class AudioChainDialog : public QDialog {
    Q_OBJECT
public:
    enum class Path { Rx, Tx };

    static AudioChainDialog* instance(RadioModel* model, Path path,
                                      QWidget* parent = nullptr);
    ~AudioChainDialog() override;

public slots:
    void refresh();

private:
    struct Row {
        QLabel* detail = nullptr;
        QProgressBar* meter = nullptr;
        QLabel* reading = nullptr;
    };

    AudioChainDialog(RadioModel* model, Path path, QWidget* parent);
    void addRow(const QString& name, const QString& detail);
    void setRow(int index, bool present, double db, const QString& detail);
    static int meterPercent(double db);

    RadioModel* m_model = nullptr;
    Path m_path = Path::Rx;
    QTimer* m_timer = nullptr;
    QVBoxLayout* m_rowsLayout = nullptr;
    QVector<Row> m_rows;
    QLabel* m_note = nullptr;
};

} // namespace NereusSDR
