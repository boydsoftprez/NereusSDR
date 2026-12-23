// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of summits.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/PlaceList.h"

#include <QTimer>

namespace NereusSDR {

// The summits of Summits on the Air, from the file that the operator downloads
// and picks in Setup. Nothing here connects to anything: the program does not
// allow it without its permission.
class NEREUS_CORE_EXPORT SummitList final : public PlaceList {
    Q_OBJECT
public:
    static constexpr qint64 kMostFileBytes = 64LL * 1024 * 1024;
    static constexpr int kPartBytes = 120 * 1024; // Of a list that is sent in parts, as base64.
    static constexpr qsizetype kMostPackedBytes = 16LL * 1024 * 1024;

    explicit SummitList(LogbookService* logbook, QObject* parent = nullptr);

    // The first summit in a text such as the comment of a spot, as "W1/AM-001".
    static QString summitIn(const QString& text);
    static const PlaceTable::Format& format();
    // Why "SOTAwatch spots" in Setup is off and cannot be turned on.
    static QString spotsReason();

    // The operator's file as it goes to the Core: only what is used of it, and
    // compressed. Empty with why in `problem` when it is damaged or too large.
    // It reads the whole file, so not on the main thread.
    static QByteArray packed(const QString& path, QString* problem);

protected:
    // {"do":"put","id":"<uuid>","part":0,"parts":3,"data":"<base64>"} takes
    // packed() in parts, in their order. The last one answers {"count"}, or why
    // the list was not taken. The old one is in use until then.
    bool other(const QJsonObject& request, const LogDevice& device,
               const std::function<void(QJsonObject)>& answer) override;
    QJsonObject noPlaces() override;

private:
    QString m_putId;
    QByteArray m_put;
    int m_nextPart{0};
    QTimer m_forget; // What came of a list that nobody finished.
};

} // namespace NereusSDR
