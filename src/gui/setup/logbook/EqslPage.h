// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

class NEREUS_GUI_EXPORT EqslPage final : public ServicePage {
    Q_OBJECT
public:
    explicit EqslPage(RadioModel* model, QWidget* parent = nullptr);

protected:
    void refresh() override;

private:
    ServiceStrip* m_strip;
    SignInForm* m_form;
    ServiceSwitch* m_send;
    QPushButton* m_retry;
    QPushButton* m_check;
    QLabel* m_checked;
    QLabel* m_said;
    LocationTable* m_places;
};

} // namespace NereusSDR
