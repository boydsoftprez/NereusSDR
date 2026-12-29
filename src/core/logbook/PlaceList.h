// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original lists of parks and summits.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"

#include <QByteArray>
#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QThreadPool>
#include <QVector>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class LogbookService;

// The parks or the summits of one file, small enough to keep and quick to find
// one in. Made once and then only read, on any thread.
class NEREUS_CORE_EXPORT PlaceTable {
public:
    struct Place {
        QString reference, name, grid;
        double latitude{0}, longitude{0};
        bool placed{false}; // The file says where it is.
    };
    // What a file's columns are called, and how its references look.
    struct Format {
        const char* reference;
        const char* name;
        const char* latitude;
        const char* longitude;
        const char* grid;
        const char* active;   // "0" for one that no longer counts. May be null.
        const char* entity;   // ADIF's number for its DXCC entity. May be null: the reference tells.
        const char* pattern;  // Of a whole reference.
    };
    // Null with why in `problem` when the file is damaged or something else. A
    // line before the one with the names of the columns is passed over.
    static std::shared_ptr<const PlaceTable> read(const QByteArray& csv, const Format& format, QString* problem);

    // The same file with only what is used of it. Empty with why, as above.
    static QByteArray reduced(const QByteArray& csv, const Format& format, QString* problem);

    int size() const { return static_cast<int>(m_rows.size()); }
    std::optional<Place> find(const QString& reference) const;

    // [reference, name, latitude, longitude] for what counts in a country, in
    // the order of the references, from the one after `after`. `next` is empty
    // on the last page, and what to ask with for the next one otherwise.
    struct Page {
        QJsonArray places;
        QString next;
    };
    Page page(int entity, const QString& after, qsizetype mostBytes) const;
    static QJsonArray toJson(const Place& place);

    // ADIF's number for the DXCC entity of a prefix such as "K" or "W4", or 0.
    static int entityOf(const QString& prefix);
    // The number for an entity by its main prefix in cty.dat, or 0.
    static int entityNumber(const QString& mainPrefix);

private:
    struct Row {
        quint32 at{0};
        quint16 entity{0};
        bool active{true};
    };
    QByteArrayView field(const Row& row, int index) const;
    Place placeAt(const Row& row) const;
    QByteArray m_text; // "reference\tname\tlatitude\tlongitude\tgrid\n" for each row.
    QVector<Row> m_rows; // By reference.
};

// A list that the program which owns the log keeps beside it, for that program
// and the devices paired with it. Nothing is read before it is asked for.
class NEREUS_CORE_EXPORT PlaceList : public QObject, public LogService {
    Q_OBJECT
public:
    // Of what one answer holds, well under what one message of the link takes.
    static constexpr qsizetype kPageBytes = 128 * 1024;
    static constexpr int kMostReferences = 100;

    ~PlaceList() override;
    QString id() const override { return m_id; }
    void work() override {}
    // {"do":"places","country":"K","after":"<reference>"} answers
    // {"ok":true,"places":[[reference,name,latitude,longitude],...],"next":"<reference>"},
    // the whole country in pages, so that a device never says where it is.
    // {"do":"places","references":["US-0001"]} answers those that are listed.
    // {"do":"state"} answers {"state":"on|off","problem","waiting":0,"count"}.
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

protected:
    PlaceList(LogbookService* logbook, const QString& id, const QString& file, const PlaceTable::Format& format,
              qint64 mostBytes, QObject* parent);

    // `then` runs once the list on disk has been read, or was not there.
    void whenRead(std::function<void()> then);
    const PlaceTable* table() const { return m_table.get(); }
    // Takes a new list and keeps it on disk. `done` gets why not, and then the
    // old one stays.
    // `unpack` makes it, empty when it is damaged, on the thread that reads it.
    void take(std::function<QByteArray()> unpack, std::function<void(QString problem)> done);
    void take(const QByteArray& csv, std::function<void(QString problem)> done);
    // Why there are no places. Called for each question that needs them.
    virtual QJsonObject noPlaces() = 0;
    virtual void wanted() {} // Before each answer.
    virtual bool other(const QJsonObject&, const LogDevice&, const std::function<void(QJsonObject)>&) { return false; }

    const QString m_file;

private:
    void answerPlaces(const QJsonObject& request, const std::function<void(QJsonObject)>& answer);

    const QPointer<LogbookService> m_logbook;
    const QString m_id;
    const PlaceTable::Format m_format;
    const qint64 m_mostBytes;
    std::shared_ptr<const PlaceTable> m_table;
    QString m_problem;
    enum class Read { No, Now, Done } m_read{Read::No};
    QVector<std::function<void()>> m_waiting;
    QThreadPool m_pool; // Last: it ends first, and its work uses the rest.
};

} // namespace NereusSDR
