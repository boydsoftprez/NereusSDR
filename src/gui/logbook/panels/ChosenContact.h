// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QDateTime>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUuid>
#include <QVector>
#include <QWidget>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QLabel;
class QPushButton;

namespace NereusSDR {

class BeamButton;
class BeamMap;
class ContactActions;
class ContactInProgress;
class LogbookAccess;
class RotorCommandSink;
namespace RotorLink { class RotorModel; }

// The contacts chosen in the log: everything about one, or what several have in
// all, with the buttons that change them. The station is looked up as the one
// being entered is, but by itself, so that neither touches the other.
class NEREUS_GUI_EXPORT ChosenContact final : public QWidget {
    Q_OBJECT
public:
    ChosenContact(LogbookAccess* logbook, ContactActions* actions, RotorCommandSink* rotor,
                  const RotorLink::RotorModel* beam, QWidget* parent);
    void showContacts(const QVector<QUuid>& contacts);
    // Where `contact` is and where the beam points.
    static void aim(BeamMap* map, const ContactInProgress& contact, const RotorLink::RotorModel* rotor);

signals:
    void contactsWanted(const NereusSDR::LogFilter& filter);
    void mapWanted(const QVector<QUuid>& contacts);

protected:
    void showEvent(QShowEvent* event) override;

private:
    struct One {
        std::optional<LogContact> contact;
        QString first; // As LogFilter::first names it.
        QString problem;
    };
    struct Many {
        qsizetype at{0};
        int found{0}, deleted{0}, confirmed{0};
        QSet<QString> calls, countries;
        QDateTime from, to;
    };
    void read();
    void showOne(const One& one);
    void showMany(const Many& many);
    void refreshStation();
    void put(const char* name, const QString& words);
    void setButtons(int count, bool deleted);

    const QPointer<LogbookAccess> m_logbook;
    const QPointer<const RotorLink::RotorModel> m_rotor;
    ContactInProgress* m_station; // Only to look it up. Never logged.
    QVector<QUuid> m_contacts;
    std::optional<LogContact> m_contact; // When it is one.
    QString m_first;
    int m_turn{0};
    std::shared_ptr<std::atomic<bool>> m_dropped; // Set when nobody waits for it any more.
    QTimer m_again{this};

    QLabel* m_call;
    QLabel* m_name;
    QLabel* m_country;
    QLabel* m_place;
    QLabel* m_verdict;
    QPushButton* m_edit;
    QPushButton* m_delete;
    QPushButton* m_restore;
    QPushButton* m_onMap;
    BeamButton* m_beam;
    QWidget* m_details;
    QHash<QString, QPair<QLabel*, QLabel*>> m_rows;
    BeamMap* m_map;
    QWidget* m_log; // What the log has with the station.
};

} // namespace NereusSDR
