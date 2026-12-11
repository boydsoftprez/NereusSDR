// SPDX-License-Identifier: GPL-3.0-or-later
#include "gui/setup/hardware/UsbBcdOutput.h"
#include "models/Band.h"
#include <QtTest>

using namespace NereusSDR;

class TestUsbBcdOutput : public QObject {
    Q_OBJECT

private slots:
    void thetisBandTable()
    {
        const QList<Band> bands{Band::Band160m, Band::Band80m, Band::Band40m, Band::Band30m,
            Band::Band20m, Band::Band17m, Band::Band15m, Band::Band12m, Band::Band10m, Band::Band6m};
        for (qsizetype i = 0; i < bands.size(); ++i) {
            QCOMPARE(UsbBcdOutput::bandCode(bands.at(i)), quint8(i + 1));
        }
        for (const Band band : {Band::Band60m, Band::Band2m, Band::GEN, Band::WWV, Band::XVTR, Band::Band49m}) {
            QCOMPARE(UsbBcdOutput::bandCode(band), quint8(0));
        }
    }
};

QTEST_APPLESS_MAIN(TestUsbBcdOutput)
#include "tst_usb_bcd_output.moc"
