// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

class WsjtxLogging;

// WSJT-X: where it runs, what to set in it, and whether its contacts go into
// the log by themselves. All of it is on this computer.
class NEREUS_GUI_EXPORT WsjtxPage final : public ServicePage {
    Q_OBJECT
public:
    explicit WsjtxPage(RadioModel* model, QWidget* parent = nullptr);

protected:
    void refresh() override;

private:
    void listen(bool on);
    // This computer's own address in its network, as WSJT-X elsewhere needs it.
    static QString ownAddress();

    QPointer<WsjtxLogging> m_wsjtx;
    ServiceStrip* m_strip;
    ServiceSwitch* m_listen;
    QPushButton* m_here;
    QPushButton* m_there;
    QLineEdit* m_address;
    QLineEdit* m_port;
    QPushButton* m_use;
    QLabel* m_said;
    QLabel* m_server;
    QLabel* m_serverPort;
    QLabel* m_serverHelp;
    ServiceSwitch* m_automatic;
    QLabel* m_notice;
    bool m_elsewhere{false};
};

} // namespace NereusSDR
