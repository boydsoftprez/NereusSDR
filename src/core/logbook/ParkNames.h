// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of parks.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/PlaceList.h"
#include "core/logbook/ServiceHttp.h"

#include <QDateTime>
#include <QUrl>

#include <optional>

namespace NereusSDR {

// The parks of Parks on the Air: what they are called and where they are. The
// list is fetched whole, by the program that owns the log and only when a park
// has to be named, and it is kept. No request says which park, or where anyone
// is.
class NEREUS_CORE_EXPORT ParkNames final : public PlaceList {
    Q_OBJECT
public:
    static constexpr int kDays = 30;     // Between two whole files, whatever was in them.
    static constexpr int kRetryDays = 1; // After no answer.

    ParkNames(LogbookService* logbook, std::function<QDateTime()> now, QObject* parent = nullptr);

    // The parks in a text such as the comment of a spot, as "US-0001,US-0002".
    static QString parksIn(const QString& text);
    static const PlaceTable::Format& format();

    void setAddressForTest(const QUrl& address) { m_address = address; }

protected:
    QJsonObject noPlaces() override;
    void wanted() override;

private:
    struct Asked {
        QDateTime whole, failed;
    };
    const Asked& asked();
    void remember();

    const std::function<QDateTime()> m_now;
    const QString m_notes; // The file with the two times.
    QUrl m_address;
    std::optional<Asked> m_asked;
    ServiceHttp m_http;
    bool m_fetching{false};
};

} // namespace NereusSDR
