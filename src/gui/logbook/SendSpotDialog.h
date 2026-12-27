// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of spots.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QDialog>
#include <QPointer>
#include <QString>

#include <functional>

class QGridLayout;
class QJsonObject;
class QLabel;
class QLineEdit;
class QPushButton;
class QUrl;
class QVBoxLayout;

namespace NereusSDR {

class LogbookAccess;
class PlaceNames;
class SpotSourceHost;

// Tells others about a station. It shows the line that goes to the DX cluster
// just as it goes, and sends it when Send spot is pressed and at no other time:
// Enter does not. For POTA and SOTAwatch it copies the details and opens the
// program's own page, where the operator enters them.
class NEREUS_GUI_EXPORT SendSpotDialog final : public QDialog {
    Q_OBJECT
public:
    struct Station {
        QString call;
        qint64 hz{0};
        QString mode;
        QString reference; // Parks, with commas between them, or a summit.
    };
    struct Ways {
        LogbookAccess* logbook{nullptr}; // To the program that has the cluster.
        SpotSourceHost* sources{nullptr};
        PlaceNames* places{nullptr};
        std::function<void()> openSpotHub;
        // Of what became of a spot when the dialog is closed already.
        std::function<void(const QString& words, bool sent)> tell;
        std::function<bool(const QUrl&)> openPage; // The browser without one.
    };
    // None of them is owned, and each may be null or go first.
    SendSpotDialog(const Ways& ways, const Station& station, QWidget* parent);

private:
    QLineEdit* addField(QGridLayout* grid, int row, int column, int span, const QString& name, const QString& title,
                        const QString& text);
    QPushButton* addPlace(QVBoxLayout* column, const QString& name, const QString& title, const QString& does,
                          const QString& button);
    qint64 hz() const;
    QString line() const;
    // Why Send spot is off. Empty when it is on.
    QString problem() const;
    // Why the cluster cannot take one now.
    QString clusterProblem() const;
    void refresh();
    void send();
    void sent(const QString& call, const QString& line, const QJsonObject& reply);
    void openPage(const QString& kind);
    void say(const QString& words, bool good);

    QPointer<LogbookAccess> m_logbook;
    QPointer<SpotSourceHost> m_sources;
    QPointer<PlaceNames> m_places;
    const Ways m_ways;
    QLineEdit* m_call;
    QLineEdit* m_mhz;
    QLineEdit* m_mode;
    QLineEdit* m_reference;
    QLineEdit* m_comment;
    QLabel* m_count;
    QLabel* m_named;
    QLabel* m_line;
    QLabel* m_status;
    QPushButton* m_send;
    QPushButton* m_hub;
    QPushButton* m_pota;
    QPushButton* m_sota;
    bool m_sending{false};
    bool m_notOffered{false};
    QString m_sentLine;
    QString m_said;
    bool m_good{false};
};

} // namespace NereusSDR
