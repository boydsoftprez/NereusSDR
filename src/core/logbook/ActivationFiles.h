// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original files for Parks on the Air and Summits on
// the Air.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/Activations.h"

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QVector>

class QIODevice;

namespace NereusSDR {

// What there is to upload.
struct ActivationFiles {
    struct File {
        QString name;
        QByteArray bytes;
        int contacts{0};
        bool operator==(const File&) const = default;
    };
    QVector<File> files;
    int leftOut{0};  // Contacts that the program would not take.
    QString problem; // Why there are no files. For the operator.
};

namespace LogFiles {

// A log for one park, as docs.pota.app/docs/activator_reference/
// ADIF_for_POTA_reference.html asks for it. `call` is for contacts that do not
// say which callsign was used. A contact with a station in several parks has a
// record for each. Contacts without a band or a mode are left out, and so are
// those of other parks. `written` counts the contacts in it. False when the
// device takes no more.
NEREUS_CORE_EXPORT bool writePota(QIODevice& device, const QVector<LogContact>& contacts, const QString& park,
                                  const QString& call, int* written = nullptr);
// "KG4VCF@US-0001-20261220.adi", as docs.pota.app/docs/activator_reference/
// submitting_logs.html names it, with the UTC day the activation began.
NEREUS_CORE_EXPORT QString potaFileName(const QString& call, const QString& park, const QDate& day);

// Version 2 of SOTA's upload file. With `summit` it is an activator's, and has
// the contacts from there. Without one it is a chaser's, and has the contacts
// with a summit that were not made from one.
NEREUS_CORE_EXPORT bool writeSotaCsv(QIODevice& device, const QVector<LogContact>& contacts, const QString& summit,
                                     const QString& call, int* written = nullptr);
// The band as that file has it, "14MHz". Empty for one it does not know.
NEREUS_CORE_EXPORT QString sotaBand(const QString& band);

// All the files of an activation: for POTA one for each park and callsign, for
// SOTA a single one.
NEREUS_CORE_EXPORT ActivationFiles activationFiles(const Activation& activation, const QVector<LogContact>& contacts,
                                                   const QString& call);
NEREUS_CORE_EXPORT ActivationFiles chaserFile(const QVector<LogContact>& contacts, const QString& call, const QDate& today);

} // namespace LogFiles
} // namespace NereusSDR
