// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contact entry.
#pragma once
#include "core/GreatCircle.h"
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/SpotRanking.h"
#include "models/logbook/LogbookAccess.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <optional>

namespace NereusSDR {

class ActivationInProgress;
class StationPlaces;
class PlaceNames;
struct WavelogRadio;
class ContestInProgress;

// What the transmit slice is on, with the mode as ADIF names it.
struct NEREUS_CORE_EXPORT RadioNow {
    qint64 hz{0}; // Transmitted on, with XIT.
    QString band, mode, submode, slice;
    double watts{0}; // 0 when not known.
    bool known{false};
    qint64 rxHz{0}; // Where it listens, when that is somewhere else. 0 when not.
    double lowHz{0}, highHz{0}; // The edges of its slice's filter, on the air. Equal when not known.
    QString comment; // The mode's own name where ADIF has none for it. Fills an empty COMMENT.
    bool operator==(const RadioNow&) const = default;
    static RadioNow from(const std::optional<WavelogRadio>& radio);
};

// The one contact being entered. Every panel and window that shows an entry
// form or the station in it shows this one.
//
// Its details are what the operator typed, then what the last contacts with the
// station have, then what QRZ says. The log is read and written on its own
// thread, and nothing here waits for it or for QRZ: log() saves what is known.
class NEREUS_CORE_EXPORT ContactInProgress : public QObject {
    Q_OBJECT
public:
    enum class Origin { Empty, Typed, Log, Qrz, Radio, Spot };
    // How long the callsign has to rest before QRZ is asked about it.
    static constexpr int kLookupMs = 500;
    static constexpr int kRadioMs = 250;

    explicit ContactInProgress(QObject* parent = nullptr, std::function<QDateTime()> now = {});
    void setLogbook(LogbookAccess* logbook); // Not owned.
    LogbookAccess* logbook() const { return m_logbook; }

    void setCall(const QString& call);
    QString call() const { return m_call; }
    // An empty value stays empty: the operator took it out. BAND and MODE are
    // what was picked. They count without a radio, and MODE also where the
    // radio only says that it is data. Both stay after the contact is logged.
    // Where the radio does name its mode, another MODE is for this contact
    // only: it goes when the contact is logged or cleared, and when the radio
    // changes its mode.
    void type(const QString& adifName, const QString& value);
    // Another station, picked from a spot. What was typed about the one before
    // it is kept for goBack(), until that is used or the form is cleared.
    void replaceWith(const QString& call);
    std::optional<QString> replaced() const; // Its callsign, which may be empty.
    void goBack();
    QString value(const QString& adifName) const;
    Origin origin(const QString& adifName) const;

    void setRadio(const RadioNow& radio);
    RadioNow radio() const { return m_radio; }
    // Where a spot says that this station is: POTA_REF, with commas between
    // several parks, and SOTA_REF. It goes with the callsign.
    void setSpotted(const QString& park, const QString& summit);
    // What the parks and summits are called, for everything that shows them.
    PlaceNames* places() const { return m_places; }
    // The park or summit this computer is at. While there is one, every contact
    // is logged with it.
    ActivationInProgress* activation() const { return m_activation; }

    // Read now and then, and once more at the moment of logging.
    void setRadioReader(std::function<RadioNow()> reader);
    void readRadio(); // Now.
    // The band is for the operator to pick, or the mode.
    bool picksBand() const { return !m_radio.known; }
    bool picksMode() const;

    // An id in the log's station locations. Written on every contact.
    void setLocation(const QString& id);
    QJsonObject location() const { return m_location; } // As the log has it. Empty for none.
    // The places to choose from, for whoever shows this contact. Not owned.
    void setStationPlaces(StationPlaces* places);
    StationPlaces* stationPlaces() const;
    // With `from`, only its contacts since then make a dupe.
    void setContest(const QString& id, const QDateTime& from = {});
    // While one runs, a contact needs the exchange, as SRX_STRING, and is
    // logged with it, with what was sent and with its number.
    ContestInProgress* contest() const { return m_contestRun; }

    WorkedStatus worked() const { return m_worked; }
    // Why the contact cannot be logged now. Empty when it can.
    QString problem() const;
    // What is wrong with the log itself, also when it still takes contacts.
    QString notice() const;
    void log();
    bool isSaving() const { return m_saving; }
    void clear();

    // ---- what the log has ----
    bool isLogKnown() const { return m_logKnown; } // For this callsign.
    const QVector<LogContact>& earlier() const { return m_earlier; } // Newest first.
    const QVector<WorkedOn>& workedOn() const { return m_workedOn; } // The country.
    QString sentence() const; // "Your first 20m contact with them."
    // The names of the details that contact lacks and that are known here.
    QStringList blanksOf(const LogContact& contact) const;
    // Fills them, as one change that undoFill() reverses.
    void fill(const LogContact& contact, std::function<void(ApplyResult)> done = {});
    bool canUndoFill() const { return !m_filled.isNull(); }
    void undoFill(std::function<void(ApplyResult)> done = {});

    // ---- alerts ----
    void setAlerts(const QVector<AlertRule>& rules);
    // What the operator was told of last and has not dismissed.
    void setAlertNotice(const QString& words);
    // Which alert this station is, or with an empty form that notice.
    QString alert() const;

    // ---- what QRZ has ----
    enum class Lookup { None, Waiting, Found, NotFound, Failed };
    Lookup lookup() const { return m_lookup; }
    // The answer came from the Core, which also has the photo.
    bool isFromCore() const { return m_fromCore; }
    QString lookupProblem() const { return m_lookupProblem; } // For the operator.
    // As QrzLookupService answers it. Empty until something is found.
    QJsonObject record() const { return m_record; }
    QByteArray photo() const { return m_photo; }
    void lookUpNow();
    // Whether anything on screen shows what QRZ has. While nothing does, QRZ is
    // not asked, and the question waits.
    void setLookupShown(std::function<bool()> shown) { m_lookupShown = std::move(shown); }
    // For what the Core does not answer, which is every callsign without a Core
    // that is signed in. It answers with answerLookup(), or returns false when
    // it cannot ask either. `asked` is set when the operator asked by hand.
    using Fallback = std::function<bool(const QString& call, bool asked)>;
    void setFallback(Fallback fallback) { m_fallback = std::move(fallback); }
    void answerLookup(const QString& call, bool found, const QJsonObject& record, const QString& problem);
    void setPhoto(const QString& call, const QByteArray& image);

    // Where the station is: by the grid that was typed, by QRZ, by the grid it
    // had last, or by its country. None when nothing tells.
    std::optional<GeoPosition> position() const;

signals:
    void changed();
    void cleared(); // The form was emptied, also when it was empty.
    void logged(const QUuid& uid);
    void notLogged(const QString& reason);

private:
    struct Question {
        QString call, band, group, contest, state;
        QDateTime from;
        bool operator==(const Question&) const = default;
    };
    struct Answer {
        WorkedStatus worked;
        QVector<LogContact> earlier;
        QVector<WorkedOn> on;
        bool ok{false};
    };
    QString band() const { return m_radio.known ? m_radio.band : m_band; }
    // MODE and SUBMODE. What was picked without a radio, or in DIGU, stays as it
    // was named until it is saved.
    QPair<QString, QString> modeNow() const;
    QString group() const;
    // What fills an empty COMMENT, while the contact is in the radio's mode.
    QString modeComment() const { return m_otherMode.isEmpty() ? m_radio.comment : QString(); }
    LogEntry entryNow() const;
    void save(const ChangeSet& set);
    void askLog();
    void forgetStation();
    void ask(const QString& call, bool byHand);
    void askPhoto(const QString& call);

    const std::function<QDateTime()> m_now;
    QPointer<LogbookAccess> m_logbook;
    QPointer<StationPlaces> m_stationPlaces;
    std::function<RadioNow()> m_reader;
    std::function<bool()> m_lookupShown;
    Fallback m_fallback;
    PlaceNames* const m_places;
    ActivationInProgress* const m_activation;
    QTimer m_radioTimer;
    QTimer m_lookupTimer;

    QString m_call;
    QHash<QString, QString> m_typed;
    QHash<QString, QString> m_fromSpot;
    struct Replaced {
        QString call;
        QHash<QString, QString> typed, fromSpot;
        QString otherMode;
    };
    std::optional<Replaced> m_replaced;
    QString m_band, m_mode; // As picked.
    QString m_otherMode; // Picked instead of the one the radio names.
    RadioNow m_radio;
    QString m_locationId, m_contest;
    QDateTime m_contestFrom;
    ContestInProgress* const m_contestRun;
    QJsonObject m_location;

    WorkedStatus m_worked;
    QVector<LogContact> m_earlier;
    QVector<WorkedOn> m_workedOn;
    QHash<QString, QString> m_fromLog;
    bool m_logKnown{false};
    bool m_asking{false};
    bool m_askAgain{false};
    std::optional<Question> m_answered;

    Lookup m_lookup{Lookup::None};
    bool m_fromCore{false};
    QString m_lookupProblem;
    QJsonObject m_record;
    QHash<QString, QString> m_fromQrz;
    QByteArray m_photo;
    int m_turn{0}; // Counts the callsigns, so that a late answer is known.

    bool m_saving{false};
    QUuid m_filled;
    QVector<AlertRule> m_alerts;
    QString m_alertNotice;
};

} // namespace NereusSDR
