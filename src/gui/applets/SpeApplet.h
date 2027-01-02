// =================================================================
// src/gui/applets/SpeApplet.h  (NereusSDR-native)
// =================================================================
// Front panel for an SPE Expert 1.5K-FA amplifier cabled to this computer:
// its screen, lamps and keys, after the contributor's "spe-term". It works
// the same with a local or a remote Core, as the cable is on this computer.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include "AppletWidget.h"
#include "core/accessories/SpeProtocol.h"

#include <QHash>

class QComboBox;
class QLabel;
class QPushButton;

namespace NereusSDR {

class SpeAmpConnection;
class SpeLcdWidget;

class NEREUS_GUI_EXPORT SpeApplet : public AppletWidget {
    Q_OBJECT
public:
    // The panel's keys. On is a control-line pulse, the rest send a code.
    enum class Button {
        Input, BandDown, BandUp, Antenna, LDown, LUp, CDown, CUp, Tune, Off,
        Power, Display, Operate, Cat, Left, Right, Set, On
    };

    // `connection` is for tests; by default the panel makes its own.
    explicit SpeApplet(RadioModel* model, QWidget* parent = nullptr,
                       SpeAmpConnection* connection = nullptr);

    QString appletId() const override { return QStringLiteral("Spe"); }
    QString appletTitle() const override { return QStringLiteral("SPE Expert 1.5K-FA"); }
    void syncFromModel() override {}
    bool canFloat() const override { return true; }

    // Test seams.
    SpeAmpConnection* connectionForTesting() const { return m_amp; }
    QPushButton* buttonForTesting(Button button) const { return m_buttons.value(button); }
    void latchForTesting(Button button) { toggleLatch(button); }
    void pressForTesting(Button button) { press(button); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void press(Button button);
    void toggleLatch(Button button);
    void setLatch(Button button, bool on);
    // The code a key sends, given the latched keys; releases a used latch.
    Spe::Key resolve(Button button);
    // Keys that move relays wait while the radio is on the air.
    bool refusedOnAir(Button button);
    void connectOrDisconnect();
    void refreshPorts();
    void updateDisplay();
    void updateOpenState(bool open);
    void copyScreen();

    SpeAmpConnection* m_amp = nullptr;
    SpeLcdWidget* m_lcd = nullptr;
    QComboBox* m_port = nullptr;
    QComboBox* m_link = nullptr;
    QComboBox* m_baud = nullptr;
    QPushButton* m_connect = nullptr;
    QPushButton* m_freeze = nullptr;
    QLabel* m_status = nullptr;
    QList<QLabel*> m_lamps;
    QHash<Button, QPushButton*> m_buttons;
    QHash<Button, bool> m_latched;
};

} // namespace NereusSDR
