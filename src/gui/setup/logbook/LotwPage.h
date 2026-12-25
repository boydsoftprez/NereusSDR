// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

class LotwSigner;

// LoTW: TQSL on this computer, which signs, and the website, which the Core
// asks for confirmations.
class NEREUS_GUI_EXPORT LotwPage final : public ServicePage {
    Q_OBJECT
public:
    explicit LotwPage(RadioModel* model, QWidget* parent = nullptr);

protected:
    void refresh() override;

private:
    void chooseProgram();

    QPointer<LotwSigner> m_signer;
    ServiceStrip* m_strip;
    QLabel* m_program;
    QPushButton* m_choose;
    QPushButton* m_open;
    QPushButton* m_again;
    ServiceStrip* m_website;
    SignInForm* m_form;
    ServiceSwitch* m_send;
    QPushButton* m_retry;
    QPushButton* m_check;
    QLabel* m_checked;
    QLabel* m_said;
    QWidget* m_leftLine;
    QLabel* m_left;
    QPushButton* m_leftAgain;
    LocationTable* m_places;
};

} // namespace NereusSDR
