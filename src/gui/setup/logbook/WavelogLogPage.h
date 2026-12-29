// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#pragma once
#include "ServicePage.h"

class QCheckBox;

namespace NereusSDR {

class WavelogSync;

// Wavelog: the address and key, what the key may do, how both logs keep in
// step, where each location goes, and the first look at both logs. The key is
// the Core's. Only the radio's frequency and mode go to Wavelog from this
// computer, which then needs the key too.
class NEREUS_GUI_EXPORT WavelogLogPage final : public ServicePage {
    Q_OBJECT
public:
    // `sync` sends this window's radio to Wavelog. Null without it.
    WavelogLogPage(RadioModel* model, WavelogSync* sync, QWidget* parent = nullptr);

    // Looks at both logs, as the button does, when that is possible. It reads
    // them only. Nothing is matched before the operator has seen the counts.
    void startFirstLook();

protected:
    void refresh() override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void buildConnection();
    void buildSync();
    void buildLocations();
    void buildFirstLook();
    void buildRadio();

    void trySignIn(const QJsonObject& entered);
    void keep(const QJsonObject& whole);
    void failed(const QJsonObject& answer);
    void test(bool byOperator);
    void takeStations(const QJsonObject& answer);
    void askLocations();
    void lookNow();
    void showLook(const QJsonObject& look);
    void match();
    void showRadio();
    void switchRadio(bool on);
    // Why the parts that need a key of version 2 cannot be used, or nothing.
    QString placesBlocked() const; // Why the table of locations cannot be used now.
    QString lookBlocked() const;

    QPointer<WavelogSync> m_sync;
    ServiceStrip* m_strip;
    SignInForm* m_form;
    QWidget* m_stationLine;
    QComboBox* m_station;
    QVector<QPair<QString, QLabel*>> m_permissions;
    QLabel* m_help;

    ServiceSwitch* m_both;
    QLabel* m_checked;
    QPushButton* m_check;
    QPushButton* m_retry;
    QPushButton* m_questions;
    QLabel* m_said;

    LocationTable* m_places;
    QLabel* m_placesSaid;
    QLabel* m_placesHelp;

    QWidget* m_lookBox;
    QPushButton* m_look;
    QLabel* m_lookSaid;
    QLabel* m_counts;
    QCheckBox* m_bringIn;
    QCheckBox* m_send;
    QPushButton* m_match;

    ServiceSwitch* m_radio;
    QLineEdit* m_radioName;
    QPushButton* m_radioOnce;
    QPushButton* m_radioForget;
    QLabel* m_radioStatus;

    QWidget* m_weakerLine;
    QJsonObject m_weaker;  // A key that can do less, until the operator has said whether to use it.
    QJsonObject m_entered; // With a station still to be chosen.
    QJsonObject m_forHere; // What the Core took, in case this computer is to use it too. Gone when the page is.
    QJsonObject m_locations;
    bool m_tested{false};
    bool m_locationsAsked{false};
    bool m_checking{false};
    bool m_looking{false};
    bool m_lookSoon{false};
    bool m_seen{false};     // The counts are on the page.
    bool m_matching{false};
    QString m_why;          // As lookBlocked() was last,
    QString m_placesWhy;    // and placesBlocked().
    QString m_seenFor;      // The address and station they are about.
};

} // namespace NereusSDR
