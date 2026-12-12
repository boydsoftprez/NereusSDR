// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original USB band output.
#pragma once

#include "core/NereusCoreExport.h"

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>

namespace NereusSDR {

enum class Band : int;
class RadioModel;

class NEREUS_CORE_EXPORT UsbBcdOutput final : public QObject {
    Q_OBJECT

public:
    explicit UsbBcdOutput(RadioModel* radio);
    ~UsbBcdOutput() override;

    static quint8 bandCode(Band band);
    QStringList devices();
    QString status() const { return m_status; }
    void configurationChanged();

signals:
    void statusChanged(const QString& status);

private:
    class Driver;
    void followReceiver();
    void refresh();
    void setStatus(const QString& status);

    RadioModel* m_radio;
    std::unique_ptr<Driver> m_driver;
    QTimer m_timer;
    QElapsedTimer m_retry;
    QElapsedTimer m_health;
    QString m_serial;
    QString m_status;
    int m_lastCode{-1};
};

} // namespace NereusSDR
