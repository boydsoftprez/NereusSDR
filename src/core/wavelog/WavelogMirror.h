// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog service of the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogLinks.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QDateTime>
#include <QDeadlineTimer>
#include <QObject>
#include <QStringList>

#include <functional>
#include <optional>

namespace NereusSDR {

class LogbookStore;
class WavelogUploads;

// Wavelog as a service of the station log. With a version 2 key it keeps the
// account in step with the log: new contacts, corrections and deletions. What
// Wavelog changed meanwhile is never overwritten. That contact is listed and
// waits. A version 1 key can only add, and WavelogUploads does that. It also
// keeps the one timer, so there is never more than one request at a time.
class NEREUS_CORE_EXPORT WavelogMirror final : public QObject, public LogService {
    Q_OBJECT
public:
    explicit WavelogMirror(WavelogUploads* uploads);

    QString id() const override { return QStringLiteral("wavelog"); }
    void work() override;
    // WavelogUploads::request says what it takes.
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // The key in use is one of version 2.
    bool inUse() const;
    // The account of the key, once Wavelog has said. It is the `place` of
    // WavelogLinks.
    QString place() const { return m_place; }
    // What a key of version 1 cannot do, for the operator.
    QString version1Note() const;

private:
    friend class WavelogUploads;
    // One look at the log.
    struct View {
        ServiceQueue::Look look;
        bool compared{false};
        std::optional<WavelogLinks::Link> link; // Of the next contact.
    };
    static std::optional<View> view(ServiceQueue& queue, const QString& place, const ServiceQueue::Takes& takes,
                                    const QDateTime& now);
    ServiceQueue::Takes takes() const;
    void step(const QString& target, const View& view);
    // Ask about the key again before the next contact.
    void forget();
    void forgetKey();
    void cancel() { m_client.cancel(); }

    using Contact = ServiceQueue::Contact;
    using Answer = WavelogV2Client::Answer;
    using Write = std::function<bool(WavelogLinks&, ServiceQueue&)>;
    void ready();
    bool can(const char* permission) const;
    QStringList lacking() const;
    void askToken(const QString& target);
    void add(const QString& target, const Contact& contact);
    void added(const QString& target, const Contact& contact, const Answer& answer);
    void find(const QString& target, const Contact& contact, const WavelogLinks::Tried& tried,
              const std::optional<QString>& refusedAs);
    void compare(const QString& target, const Contact& contact, const WavelogLinks::Link& link);
    void remove(const QString& target, const Contact& contact, qint64 number);
    void change(const QString& target, const Contact& contact, qint64 number, const WavelogFields::Values& fields);
    void noLongerThere(const QString& target, const Contact& contact);
    // Writes that `contact` is about to be sent, and only then runs `send`.
    void trying(const QString& target, const Contact& contact, std::function<void()> send);
    // `sent` when `answer` is to something that was to change Wavelog.
    void fail(const QString& target, const Contact& contact, const Answer& answer, bool sent);
    void note(const QString& target, Write write, std::function<void()> after = {}, const QString& taken = {});
    void refuse(const QString& target, const Contact& contact, const QString& reason, bool notThere);
    void learnAge();

    WavelogUploads& m_uploads;
    WavelogV2Client m_client;
    WavelogV2Client m_age; // Asks only whether there is a version 2.
    QString m_place;
    QStringList m_scopes;
    QDeadlineTimer m_known; // For how long what the key may do counts as known.
    bool m_tooOld{false};   // It takes no corrections and deletions.
    bool m_ageAsked{false};
    bool m_hasNoVersion2{false};
};

} // namespace NereusSDR
