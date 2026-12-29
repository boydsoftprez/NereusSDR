// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original recording disk list.
// Modification history (NereusSDR):
// 2026-12-26  J.J. Boyd / KG4VCF; the disks as last answered, asked for on
//             a thread of its own. AI tooling: Anthropic Claude Code.

#include "RecordingDiskWatch.h"

#include <QDeadlineTimer>
#include <QMetaObject>
#include <QThread>

#include <mutex>
#include <utility>

namespace NereusSDR {

namespace {
// An ordinary answer takes a few milliseconds; closing waits this long for
// one on its way, then leaves the thread to end by itself.
constexpr unsigned long kCloseWaitMs = 200;
}  // namespace

// Shared with the asking thread, which may outlive the watch.
struct RecordingDiskWatch::State {
    std::mutex mutex;
    RecordingDiskWatch* watch = nullptr;   // null once the watch is gone
    Probe probe;
    bool running = false;
    bool wantDisks = false;
    bool wantFolder = false;
    QString folder;

    // To the watch's thread; false when the watch is gone.
    template <typename Fn>
    bool post(Fn&& fn)
    {
        const std::lock_guard<std::mutex> lock(mutex);
        return watch != nullptr
            && QMetaObject::invokeMethod(watch, std::forward<Fn>(fn), Qt::QueuedConnection);
    }
};

RecordingDiskWatch::RecordingDiskWatch(QObject* parent)
    : QObject(parent)
    , m_state(std::make_shared<State>())
{
    m_state->watch = this;
    m_state->probe = Probe{[] { return RecordingDisks::ownDisk(); },
                           [] { return RecordingDisks::volumes(); },
                           [](const QString& folder) { return RecordingDisks::freeBytesAt(folder); }};
}

RecordingDiskWatch::~RecordingDiskWatch()
{
    {
        const std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->watch = nullptr;
    }
    if (m_thread == nullptr) {
        return;
    }
    // Before the wait: a finish after it still deletes the thread object.
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    if (m_thread->wait(QDeadlineTimer(kCloseWaitMs))) {
        delete m_thread;
    }
    m_thread = nullptr;
}

void RecordingDiskWatch::setProbeForTest(Probe probe)
{
    const std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->probe = std::move(probe);
    m_volumesNow = nullptr;
}

void RecordingDiskWatch::setVolumesForTest(std::function<QList<RecordingVolume>()> volumes)
{
    m_volumesNow = std::move(volumes);
    m_volumes.clear();
    m_complete = false;
    m_asked = false;
}

void RecordingDiskWatch::setFolder(const QString& folder)
{
    if (folder == m_folder) {
        return;
    }
    m_folder = folder;
    m_folderFreeBytes.reset();
}

void RecordingDiskWatch::refresh()
{
    m_asked = true;
    if (m_volumesNow) {
        takeVolumes(m_volumesNow());
        ask(false);
        return;
    }
    ask(true);
}

void RecordingDiskWatch::refreshFolder()
{
    ask(false);
}

void RecordingDiskWatch::ask(bool disks)
{
    if (!disks && m_folder.isEmpty()) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->wantDisks = m_state->wantDisks || disks;
        m_state->wantFolder = !m_folder.isEmpty();
        m_state->folder = m_folder;
        if (m_state->running) {
            return;   // it takes this up when its answer is in
        }
        m_state->running = true;
    }
    if (m_thread != nullptr) {
        // Past its last look at the state: only its end is left.
        m_thread->wait();
        delete m_thread;
    }
    // Qt's own kind of thread, not std::thread: see LogSink::start().
    m_thread = QThread::create([state = m_state] { work(state); });
    m_thread->setObjectName(QStringLiteral("NereusDisks"));
    m_thread->start(QThread::LowPriority);
}

void RecordingDiskWatch::work(const std::shared_ptr<State>& state)
{
    for (;;) {
        bool disks = false;
        bool wantFolder = false;
        QString folder;
        Probe probe;
        RecordingDiskWatch* watch = nullptr;
        {
            const std::lock_guard<std::mutex> lock(state->mutex);
            if (state->watch == nullptr || (!state->wantDisks && !state->wantFolder)) {
                state->running = false;
                return;
            }
            disks = std::exchange(state->wantDisks, false);
            wantFolder = std::exchange(state->wantFolder, false);
            folder = state->folder;
            probe = state->probe;
            watch = state->watch;   // used only through post(), which checks it
        }
        if (disks) {
            if (const std::optional<RecordingVolume> own = probe.ownDisk()) {
                state->post([watch, own = *own] { watch->takeOwnDisk(own); });
            }
        }
        if (wantFolder) {
            const qint64 freeBytes = probe.freeBytes(folder);
            state->post([watch, folder, freeBytes] { watch->takeFolder(folder, freeBytes); });
        }
        if (disks) {
            const QList<RecordingVolume> volumes = probe.volumes();
            state->post([watch, volumes] { watch->takeVolumes(volumes); });
        }
    }
}

void RecordingDiskWatch::takeOwnDisk(const RecordingVolume& own)
{
    // Only while nothing better is known: a whole list is not cut short.
    if (m_complete) {
        return;
    }
    m_volumes = {own};
    emit answered(true);
}

void RecordingDiskWatch::takeVolumes(const QList<RecordingVolume>& volumes)
{
    m_volumes = volumes;
    m_complete = true;
    ++m_answers;
    emit answered(true);
}

void RecordingDiskWatch::takeFolder(const QString& folder, qint64 freeBytes)
{
    if (folder != m_folder) {
        return;   // the folder changed since it was asked
    }
    m_folderFreeBytes = freeBytes;
    emit answered(false);
}

}  // namespace NereusSDR
