// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original recording disk list.
// Modification history (NereusSDR):
// 2026-12-26  J.J. Boyd / KG4VCF; the disks as last answered, asked for on
//             a thread of its own. AI tooling: Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"
#include "core/recordings/RecordingDisks.h"

#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <optional>

class QThread;

namespace NereusSDR {

// What is known of the disks, without waiting for one.
//
// The system can take seconds to answer for a network drive that is gone,
// and on a Core the owner's thread also takes the key-up of a radio on the
// air. So refresh() only asks, and returns at once; the answer comes back
// to the owner's thread as answered(). Until then the getters keep the
// answer before it.
class NEREUS_CORE_EXPORT RecordingDiskWatch final : public QObject {
    Q_OBJECT

public:
    // What is asked, on the asking thread. ownDisk comes first, so the
    // Core's own disk is known even while another drive holds up the list.
    struct Probe {
        std::function<std::optional<RecordingVolume>()> ownDisk;
        std::function<QList<RecordingVolume>()> volumes;
        std::function<qint64(const QString&)> freeBytes;
    };

    explicit RecordingDiskWatch(QObject* parent = nullptr);
    // Does not wait for a drive that does not answer.
    ~RecordingDiskWatch() override;

    // The disks as last answered. Before the first whole answer: none, or
    // the Core's own disk alone.
    const QList<RecordingVolume>& volumes() const { return m_volumes; }
    // The whole list has been answered at least once.
    bool complete() const { return m_complete; }
    // refresh() has been called.
    bool asked() const { return m_asked; }
    // Grows with each whole answer.
    quint64 answers() const { return m_answers; }

    // The folder whose free space is asked for as well.
    void setFolder(const QString& folder);
    // Free bytes there as last answered; -1 where the system has none to
    // give, no value before the first answer for this folder.
    std::optional<qint64> folderFreeBytes() const { return m_folderFreeBytes; }

    // Ask for the disks and the folder's free space.
    void refresh();
    // Ask for the folder's free space alone.
    void refreshFolder();

    void setProbeForTest(Probe probe);
    // The disks from `volumes`, answered inside refresh().
    void setVolumesForTest(std::function<QList<RecordingVolume>()> volumes);

signals:
    // An answer is in: about the disks, or the folder's free space alone.
    void answered(bool disks);

private:
    struct State;

    static void work(const std::shared_ptr<State>& state);
    void ask(bool disks);
    void takeOwnDisk(const RecordingVolume& own);
    void takeVolumes(const QList<RecordingVolume>& volumes);
    void takeFolder(const QString& folder, qint64 freeBytes);

    std::shared_ptr<State> m_state;
    QThread* m_thread = nullptr;
    std::function<QList<RecordingVolume>()> m_volumesNow;   // a test's
    QList<RecordingVolume> m_volumes;
    bool m_complete = false;
    bool m_asked = false;
    quint64 m_answers = 0;
    QString m_folder;
    std::optional<qint64> m_folderFreeBytes;
};

}  // namespace NereusSDR
