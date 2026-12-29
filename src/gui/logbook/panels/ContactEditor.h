// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original editor for logged contacts.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QDialog>
#include <QMap>
#include <QPointer>
#include <QUuid>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>

class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace NereusSDR {

class LogbookAccess;
class LogChanger;

// Changes one contact, or many at once. Where they differ a field says
// "(different)", and only what the operator changes is saved, as one step that
// one Undo takes back.
class NEREUS_GUI_EXPORT ContactEditor final : public QDialog {
    Q_OBJECT
public:
    // Without a `now` it goes by this computer's clock.
    ContactEditor(LogbookAccess* logbook, QWidget* parent, std::function<QDateTime()> now = {});
    ~ContactEditor() override;

    using QDialog::open;
    void open(QVector<QUuid> contacts);

    // By ADIF name, with "TIME" for the date and time together.
    QWidget* field(const QString& name) const { return m_fields.value(name).widget; }
    QString problemAt(const QString& name) const; // Beside the field. Empty when there is none.
    bool isLoading() const { return m_loading; }
    // Checks what was typed against every contact, on the log's own thread, and
    // then saves it.
    void save();
    // While contacts are being saved this stops it, and says how many were.
    void reject() override;

signals:
    // What was saved, in words, and the group for Undo.
    void saved(const QString& words, const QUuid& group);

private:
    struct Field {
        QWidget* widget{nullptr};
        QLineEdit* edit{nullptr}; // One of these two.
        QComboBox* list{nullptr};
        QPushButton* clear{nullptr}; // For contacts that differ.
        QLabel* problem{nullptr};
        QString common; // What all of them have.
        bool different{false};
        bool changed{false};
    };
    void addField(QGridLayout* grid, int row, int column, const QString& name, const QString& title, const QStringList& choices = {});
    struct Reading;
    struct Checking;
    void show(const Reading& read);
    void fillPlaces(const Reading& read);
    void change(const Checking& checked);
    void drop(); // What the log is still reading for this.
    void put(Field& field, const QString& value, bool changed);
    void edited(const QString& name);
    QString valueIn(const QString& name) const; // As the operator has it now.
    // What the changed fields say, by ADIF name. False, with the problem
    // shown, when one of them cannot be read.
    bool readFields(QMap<QString, QString>& out);
    void setProblem(const QString& name, const QString& words);
    void askHistory(const QUuid& contact);
    void say(const QString& words); // What stands in the way.
    void showProblems();
    void setBusy(bool busy);
    void fit();

    const QPointer<LogbookAccess> m_logbook;
    const std::function<QDateTime()> m_now;
    LogChanger* m_changer;
    QMap<QString, Field> m_fields;
    QVector<QJsonObject> m_places;
    // With the revision each had when it was opened, so that what someone else
    // changes meanwhile is noticed.
    QVector<std::pair<QUuid, qint64>> m_contacts;
    int m_opened{0}; // Which opening an answer is for.
    bool m_stopping{false};
    int m_saving{0}; // The opening whose contacts are being saved. 0 for none.
    bool m_loading{false};
    std::shared_ptr<std::atomic<bool>> m_dropped;

    QString m_explains; // What stands under the title.
    QLabel* m_title;
    QLabel* m_words;
    QLabel* m_message;
    QWidget* m_historyBox;
    QPlainTextEdit* m_history;
    QPushButton* m_save;
};

} // namespace NereusSDR
