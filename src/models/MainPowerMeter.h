// no-port-check: NereusSDR-original. Approved common power meter rule.
// Modification history (NereusSDR):
//   2026-12-12 - Identify a paired radio source for the cross dial.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-12 Use the existing shared Core export/import declaration for
//            the new model and its typed Qt signals across Windows DLLs.
//            J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once
#include <QObject>
#include <QElapsedTimer>
#include <QHash>
#include <optional>
#include "core/HpsdrModel.h"
#include "core/NereusCoreExport.h"

namespace NereusSDR {
class AmplifierModel;
class RfKitModel;
class RadioStatus;

// Every consumer uses the mirrored accessory models in both Local and Remote
// roles. This selects readings only; transmit safety remains in RadioModel.
class NEREUS_CORE_EXPORT MainPowerMeter : public QObject {
    Q_OBJECT
public:
    enum class Source { Radio, PowerGenius, RfKit };
    Q_ENUM(Source)
    // Existing panel ranges: AmpApplet.cpp, from AetherSDR
    // src/gui/AmpApplet.cpp:18-22 [@0cd4559]; SMeterWidget::setPowerScale.
    static constexpr int kAmplifierScaleW = 2000;
    // JJ: this is a legal-limit display marker only. It is not hardware
    // capacity or an output cap. Reported watts remain unchanged above it.
    static constexpr int kAmplifierLegalLimitW = 1500;

    MainPowerMeter(AmplifierModel* amplifier, RfKitModel* rfKit,
                   RadioStatus* radio, QObject* parent = nullptr);
    Source source() const { return m_source; }
    bool onAmplifier() const { return m_source != Source::Radio; }
    bool usesRadio(const RadioStatus* radio) const { return !onAmplifier() && radio && radio == m_radio; }
    double forwardW() const { return m_forwardW; }
    double swr() const { return m_swr; }
    double driveW() const { return m_driveW; }
    // The cross dial follows the selected output. Power Genius has no
    // measured reverse watts in this model. Never substitute radio drive.
    std::optional<double> outputReflectedW() const;
    // The standalone Reverse Power binding and measured drive come from the
    // radio. Forward power and SWR follow the selected source.
    enum class Reading { Forward, Swr, Reflected, Drive };
    QString sourceDescription(bool transmitting, Reading reading = Reading::Forward) const;
    // Supplemental snapshots from visible WaveNode panels only. They
    // never enter the selected display source or the station controls.
    void setWaveNodeReport(QObject* panel, const QString& report);
    QString waveNodeReport() const;
    // The visual warning threshold; never a drive, PTT or control limit.
    int visualLimitW() const { return m_visualLimitW; }
    int scaleTopW() const { return m_scaleTopW; }
    void setHardwareModel(HPSDRModel model);
signals:
    void sourceChanged();
    void readingChanged(double forwardW, double swr);
    void driveChanged(double watts);
    void scaleChanged();
private:
    void refresh();
    AmplifierModel* m_amplifier;
    RfKitModel* m_rfKit;
    RadioStatus* m_radio;
    HPSDRModel m_hardwareModel{HPSDRModel::HPSDR};
    Source m_source{Source::Radio};
    struct WaveNodeReport {
        QElapsedTimer stamp;
        QString text;
    };
    QHash<QObject*, WaveNodeReport> m_waveReports;
    // Track observed changes per source, including an unselected amp.
    // Selecting an already populated source is not itself a power change.
    struct ForwardChange {
        double watts{0.0};
        QElapsedTimer stamp;
        void update(double value) {
            if (watts != value) {
                watts = value;
                stamp.start();
            }
        }
    };
    ForwardChange m_radioChange;
    ForwardChange m_pgxlChange;
    ForwardChange m_rfKitChange;
    double m_forwardW{0.0};
    double m_swr{1.0};
    double m_driveW{0.0};
    int m_visualLimitW{0};
    int m_scaleTopW{0};
};
} // namespace NereusSDR
