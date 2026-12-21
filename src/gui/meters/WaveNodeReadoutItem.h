#pragma once
// WaveNode numeric readout as a movable MeterItem.
//
// The cross and round meter faces used to draw their RF/SWR/REF block inside
// the dial. This item owns that block instead, so it can be moved and resized
// independently of the dial and the Amp-In/Amp-Out caption.
#include "MeterItem.h"

namespace NereusSDR {

class WaveNodeReadoutItem : public MeterItem {
public:
    explicit WaveNodeReadoutItem(QObject* parent = nullptr);

    void paint(QPainter& p, int widgetW, int widgetH) override;
    Layer renderLayer() const override { return Layer::OverlayDynamic; }
    QString serialize() const override;
    bool deserialize(const QString& data) override;
    void setSecondaryValue(int index, double value) override;

    void setSensor(int sensor) { m_sensor = sensor == 1 ? 1 : 0; }
    int sensor() const { return m_sensor; }

private:
    int m_sensor = 0;
    double m_ref = 0.0;
    double m_swr = 1.0;
};

} // namespace NereusSDR
