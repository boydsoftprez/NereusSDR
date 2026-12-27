// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "gui/NereusGuiExport.h"
#include "gui/SetupPage.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QVector>

#include <functional>

class QCheckBox;
class QGridLayout;
class QHBoxLayout;

namespace NereusSDR {

class LogbookAccess;
class ServiceStates;

// How a service is, for the operator: a line in color, a bold title and words.
class NEREUS_GUI_EXPORT ServiceStrip final : public QWidget {
    Q_OBJECT
public:
    enum class Look { Working, Waiting, Broken, Busy, Off };
    ServiceStrip(const QString& name, QWidget* parent);
    void tell(Look look, const QString& title, const QString& words);
    static QColor colour(Look look);

private:
    QLabel* m_title;
    QLabel* m_words;
};

// The sign-in of one service. A key or password that is kept is never here: its
// field reads "Saved", with a button to enter another.
class NEREUS_GUI_EXPORT SignInForm final : public QWidget {
    Q_OBJECT
public:
    struct Field {
        QString name; // As the request has it.
        QString label;
        QString hint;
        bool secret{false};
    };
    SignInForm(const QString& service, const QVector<Field>& fields, QWidget* parent);

    void setSignedIn(bool signedIn);
    // Why nothing can be entered, or nothing.
    void setBlocked(const QString& why);
    void setBusy(bool busy);
    void say(const QString& words, bool isProblem);
    // What the "Saved" of a field that is no secret says instead.
    void setKept(const QString& field, const QString& words);
    bool isEntering() const { return !m_signedIn || m_replacing; }
    QJsonObject typed() const;
    // Forgets what was typed, and shows what is kept again.
    void done();
    // Forgets the key or password that was typed, and nothing else.
    void clearSecret();

signals:
    // `entered` is empty for the sign-in in use.
    void testWanted(const QJsonObject& entered);
    void signOutWanted();
    // The operator typed something, or gave up.
    void edited();

private:
    struct Row {
        Field field;
        QLineEdit* edit;
        QLabel* saved;
    };
    void refresh();
    void press();

    QVector<Row> m_rows;
    QPushButton* m_replace;
    QPushButton* m_test;
    QPushButton* m_cancel;
    QPushButton* m_signOut;
    QLabel* m_said;
    QString m_blocked;
    bool m_signedIn{false};
    bool m_replacing{false};
    bool m_busy{false};
};

// A switch for one thing a service does by itself.
class NEREUS_GUI_EXPORT ServiceSwitch final : public QWidget {
    Q_OBJECT
public:
    ServiceSwitch(const QString& name, const QString& words, const QString& more, QWidget* parent);
    void set(bool on);
    bool isOn() const;
    void setMore(const QString& words);
    // With the reason beside it.
    void setBlocked(const QString& why);

signals:
    void pressed(bool on);

private:
    QCheckBox* m_box;
    QLabel* m_more;
    QString m_words;
};

// Where the contacts of each of the operator's locations go.
class NEREUS_GUI_EXPORT LocationTable final : public QWidget {
    Q_OBJECT
public:
    struct Row {
        QString id;
        QString name;
        QString detail; // In dim letters after the name.
        QVariant value;
        QString note;
        bool operator==(const Row&) const = default;
    };
    struct Choice {
        QString words;
        QVariant value;
        bool operator==(const Choice&) const = default;
    };
    LocationTable(const QString& name, const QString& goesTo, QWidget* parent);
    // Without choices each row has a field to type in.
    void fill(const QVector<Row>& rows, const QVector<Choice>& choices);

signals:
    void chosen(const QString& id, const QVariant& value);

private:
    static QString wordsFor(const Row& row);

    QGridLayout* m_grid;
    QString m_goesTo;
    QVector<Row> m_rows;
    QVector<Choice> m_choices;
    QVector<QLabel*> m_names; // Of m_rows.
    bool m_shown{false};
};

// A page of Setup about the logbook's services: its sections, each with where
// it runs, and how its services are, asked while the page is on the screen.
class NEREUS_GUI_EXPORT ServicePage : public SetupPage {
    Q_OBJECT
public:
    // The Core is another computer or program for a remote window. A desktop
    // with a radio of its own is its own Core.
    static QString runsOnCore(bool remote);
    static QString runsHere(bool remote);
    // "this computer", as the rest of Setup says.
    static QString thisMachine();

signals:
    // The operator wants to see this page of Setup, or this panel of the logbook.
    void pageWanted(const QString& label);
    void panelWanted(const QString& id);

protected:
    ServicePage(const QString& title, RadioModel* model, const QStringList& services, QWidget* parent);

    // Shows everything again. Called when anything about a service changes.
    virtual void refresh() = 0;

    bool isRemote() const;
    LogbookAccess* logbook() const;
    ServiceStates* states() const { return m_states; }
    QJsonObject stateOf(const QString& service) const;
    // Why nothing about the Core's services can be changed now, or nothing.
    QString coreBlocked() const;
    // The same for one service, or for keeping a sign-in for it.
    QString blocked(const QString& service) const;
    QString signInBlocked(const QString& service) const;
    // Asks again by itself while the service is still doing something else.
    void ask(const QString& service, const QString& what, QJsonObject more, std::function<void(const QJsonObject&)> done,
             int tries = 0);
    // The reason in an answer, for the operator.
    static QString reasonIn(const QJsonObject& answer);
    // Asks how the services are again.
    void askAgain();

    QVBoxLayout* section(const QString& title, const QString& runs = {});
    QLabel* words(QVBoxLayout* column, const QString& name, const QString& text = {}, bool dim = true);
    ServiceStrip* strip(QVBoxLayout* column, const QString& service);
    QPushButton* button(QHBoxLayout* row, const QString& name, const QString& words, bool main = false);
    static void disable(QPushButton* button, const QString& why);
    // Shows a service's state on its strip.
    void showStrip(ServiceStrip* strip, const QString& service, const QString& working, const QString& does);

    // A form that tests, keeps and forgets the sign-in of `service`.
    SignInForm* signInForm(QVBoxLayout* column, const QString& service, const QVector<SignInForm::Field>& fields);
    void showForm(SignInForm* form, const QString& service);

    // A switch for sending contacts by itself. The first time the operator says
    // whether older contacts go too.
    ServiceSwitch* sendSwitch(QVBoxLayout* column, const QString& service, const QString& words, const QString& more);

    // "1 contact" and "12 contacts".
    static QString contacts(qint64 count);
    // "Today at 14:05" on this computer's clock. Empty when it was never.
    static QString when(const QString& iso);

    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    ServiceStates* m_states;
    QLabel* m_notice;
    void showBefore();
    struct Before {
        QWidget* line;
        QLabel* words;
    };
    QHash<QString, Before> m_before; // Contacts that stay here, by service.
    QHash<QString, QString> m_testing; // What a form that is busy does.
};

} // namespace NereusSDR
