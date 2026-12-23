// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

// Where spots come from and go to: the DX cluster, SOTAwatch and POTA, with the
// lists of summits and parks. The Core does all of it.
class NEREUS_GUI_EXPORT SpotsPage final : public ServicePage {
    Q_OBJECT
public:
    explicit SpotsPage(RadioModel* model, QWidget* parent = nullptr);

protected:
    void refresh() override;

private:
    void connectCluster();
    void useSummits();
    QString listWords(const QString& service, const QString& one, const QString& many) const;

    ServiceStrip* m_cluster;
    QLineEdit* m_host;
    QLineEdit* m_port;
    QLineEdit* m_call;
    QPushButton* m_connect;
    QPushButton* m_disconnect;
    ServiceSwitch* m_automatic;
    QLabel* m_said;
    QLabel* m_summits;
    QPushButton* m_choose;
    QLabel* m_summitsSaid;
    QLabel* m_parks;
};

} // namespace NereusSDR
