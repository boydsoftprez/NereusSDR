// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

namespace NereusSDR {

class WsjtxLogging;

// Every outside service of the logbook in one list, with how it is.
class NEREUS_GUI_EXPORT LogbookOverviewPage final : public ServicePage {
    Q_OBJECT
public:
    explicit LogbookOverviewPage(RadioModel* model, QWidget* parent = nullptr);

    // How the services behind one page of Setup are, taken together, by the
    // page's label. Asked for every one with a page of its own.
    static ServiceStrip::Look lookOf(const QVector<QJsonObject>& states);

protected:
    void refresh() override;

private:
    struct Row {
        QString page;
        QStringList services;
        QLabel* dot;
        QLabel* state;
        QPushButton* open;
    };
    QVector<QJsonObject> statesOf(const Row& row) const;
    void testAll();

    QPointer<WsjtxLogging> m_wsjtx;
    QLabel* m_summary;
    QPushButton* m_testAll;
    QVector<Row> m_rows;
    int m_testing{0};
    QHash<QString, QString> m_said; // What the last test of a service came to.
};

} // namespace NereusSDR
