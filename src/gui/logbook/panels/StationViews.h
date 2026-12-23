// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "core/QrzBeam.h"
#include "gui/NereusGuiExport.h"

#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>
#include <optional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class ContactInProgress;
class RotorCommandSink;

// Parts of the panels that show the contact in progress.

// What a contact would be, as lamps that are lit or dark. Each has a tool tip
// with the reason, and its words are in the accessible name.
class NEREUS_GUI_EXPORT StationLamps final : public QWidget {
public:
    StationLamps(ContactInProgress* contact, QWidget* parent);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    // As high as it has to be at its width, so that a scroll area around it
    // does not keep room for lines that are not there.
    QSize sizeHint() const override { return {240, m_height}; }
    QSize minimumSizeHint() const override { return {80, 0}; }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    class Lamp;
    struct Fit;
    static constexpr int kGap = 3;
    Fit fitTo(int width) const;
    void refresh();
    ContactInProgress* const m_contact;
    QVector<Lamp*> m_lamps;
    int m_height{0};
};

// The photo, no larger than its box. Hidden while there is none.
class NEREUS_GUI_EXPORT StationPhoto final : public QWidget {
public:
    StationPhoto(ContactInProgress* contact, const QSize& box, QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void refresh();
    ContactInProgress* const m_contact;
    QByteArray m_bytes;
    QPixmap m_picture;
};

// "Turn beam 47°", with how far it is, or why it cannot turn.
class NEREUS_GUI_EXPORT BeamButton final : public QWidget {
public:
    // With `beside` next to the button, the words go below the two.
    BeamButton(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent, QWidget* beside = nullptr);
    // From this station's grid square to theirs. None when either is not known.
    static std::optional<QrzBeam::Aim> aimAt(const ContactInProgress& contact);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void refresh();
    void turn();
    ContactInProgress* const m_contact;
    RotorCommandSink* const m_rotor; // Null without one.
    QPushButton* m_button;
    QLabel* m_words;
    QString m_refused; // What the rotor said to the last turn.
    QTimer m_timer;    // A rotor comes and goes by itself.
};

// Bands down, phone, CW and data across, for the station's country.
class NEREUS_GUI_EXPORT WorkedTable final : public QWidget {
public:
    WorkedTable(ContactInProgress* contact, QWidget* parent);

private:
    void refresh();
    ContactInProgress* const m_contact;
    QLabel* m_title;
    QWidget* m_grid{nullptr};
    QStringList m_shown;
};

// The contacts with the station so far, newest first, each with a button that
// fills what it lacks.
class NEREUS_GUI_EXPORT EarlierContacts final : public QWidget {
public:
    static constexpr int kMostRows = 20;
    // `showAll` opens them in the Log panel.
    EarlierContacts(ContactInProgress* contact, std::function<void()> showAll, QWidget* parent, const QString& title = {});

private:
    void refresh();
    void say(const QString& words);
    ContactInProgress* const m_contact;
    const QString m_heading;
    QLabel* m_title;
    QPushButton* m_all;
    QLabel* m_status;
    QPushButton* m_undo;
    QWidget* m_rows{nullptr};
    QStringList m_shown;
};

} // namespace NereusSDR
