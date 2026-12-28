// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

// The QRZ lookups, and the operator's own logbook at QRZ.
class NEREUS_GUI_EXPORT QrzPage final : public ServicePage {
    Q_OBJECT
public:
    explicit QrzPage(RadioModel* model, QWidget* parent = nullptr);

protected:
    void refresh() override;

private:
    ServiceStrip* m_lookups;
    SignInForm* m_user;
    ServiceStrip* m_logbook;
    SignInForm* m_key;
    QWidget* m_other;
    QLabel* m_otherWords;
    QPushButton* m_accept;
    ServiceSwitch* m_send;
    ServiceSwitch* m_nightly;
    QPushButton* m_retry;
    QPushButton* m_check;
    QPushButton* m_compare;
    QLabel* m_checked;
    QLabel* m_said;
};

} // namespace NereusSDR
