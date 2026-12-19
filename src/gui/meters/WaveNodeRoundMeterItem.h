#pragma once
// WaveNode round-dial meter item for the imported Thetis WaveNode canvas.
// A native MeterItem (not a child widget), so it shares the legacy canvas
// with the text overlays, temperature bars and buttons.
#include "MeterItem.h"

namespace NereusSDR {

class WaveNodeRoundMeterItem : public MeterItem {
public:
    explicit WaveNodeRoundMeterItem(QObject* parent = nullptr);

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
