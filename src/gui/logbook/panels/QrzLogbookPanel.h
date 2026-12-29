// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original QRZ logbook panel of the station logbook.
#pragma once

#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QJsonObject>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <functional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class LogbookAccess;
class PanelTable;
class UndoBar;

// The operator's logbook at QRZ beside the log here: whether contacts are sent
// there, and what one has and the other has not. The Core asks QRZ. Nothing
// changes before the operator says what to bring in.
class NEREUS_GUI_EXPORT QrzLogbookPanel final : public LogbookPanel {
    Q_OBJECT
public:
    explicit QrzLogbookPanel(LogbookAccess* logbook, QWidget* parent = nullptr);
    ~QrzLogbookPanel() override;

    QString id() const override { return QStringLiteral("qrzLogbook"); }
    QString title() const override;
    QSize usableMinimum() const override { return {330, 300}; } // All its words and buttons.

    // A line of the list.
    struct Row {
        enum class Kind { Heading, There, Confirmations, Different, Refused, Changed, Here } kind{Kind::Heading};
        Kind of{Kind::There}; // What a heading is above.
        qint64 row{-1};       // Its place in the Core's list.
        QUuid uid;
        QString call, details, more;
        QString field, here, there; // Of one that is different.
    };
    // What will be brought in when the operator says so.
    int picked() const;

signals:
    void setupWanted();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    class Rows;
    class Painter;
    struct List {
        QVector<Row> rows;
        qint64 total{0};
        bool complete{false};
    };
    void read();
    void readLists();
    void readList(const QString& name, qint64 after);
    void refresh();
    void fitWords();
    void showRows();
    void fitRows();
    QString wordsNow() const;
    void tick(const Row& row, bool on);
    bool isTicked(const Row& row) const;
    QWidget* choice(const Row& row, QWidget* parent);
    void ask(const QString& what, QJsonObject more, std::function<void(const QJsonObject&)> done);
    void act(const QString& what, const QJsonObject& more = {});
    void send(bool on);
    void bringIn();
    void sayResult();
    void say(const QString& words);
    void sendOn(qint64 after);

    const QPointer<LogbookAccess> m_logbook;
    QTimer m_settle, m_watch;
    bool m_stale{true};
    quint64 m_asked{0};
    QJsonObject m_state;
    QString m_problem;     // Why there is no answer from the Core.
    int m_older{-1};       // While it asks where to start from.
    bool m_waiting{false}; // For the Core to do what was pressed.

    QString m_compare; // The comparison that the lists are of.
    QMap<QString, List> m_lists;
    qint64 m_changedTotal{-1};
    QSet<qint64> m_left;             // Only at QRZ, and not wanted.
    bool m_confirmations{true};
    QMap<qint64, QSet<QString>> m_use; // What QRZ says is right.
    QString m_told; // The group that was told of last.
    QUuid m_group;  // What Undo takes back.
    QVector<QUuid> m_added;

    QWidget* m_above; // The words and their buttons.
    QLabel* m_words;
    QLabel* m_sending;
    QWidget* m_buttons;
    QPushButton* m_get;
    QPushButton* m_setup;
    QPushButton* m_accept;
    QPushButton* m_retry;
    QPushButton* m_send;
    QPushButton* m_today;
    QPushButton* m_all;
    QPushButton* m_notYet;
    Rows* m_rows;
    PanelTable* m_table;
    QWidget* m_below;
    QPushButton* m_bring;
    QPushButton* m_notNow;
    QLabel* m_picked;
    QPushButton* m_sendOn;
    UndoBar* m_message;
};

} // namespace NereusSDR
