// =================================================================
// src/gui/widgets/RotorLogbookPanel.cpp  (Longpath)
// =================================================================
//
// Longpath-original — see RotorLogbookPanel.h.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-07 — Created in C++20/Qt6 for NereusSDR, AI-assisted via
//                 Anthropic Claude (Cowork), operator Martin Fischer.
//   2026-11-17 — Jedes geloggte QSO geht an ALLE eingerichteten Dienste
//                 (QRZ, Wavelog, lokaler Logger) ueber QsoUploadQueue;
//                 die Statuszeile nennt den Dienst, der Vermerk gilt dem
//                 genauen QSO statt dem zuletzt geloggten. Martin
//                 Fischer, KI-gestuetzt ueber Anthropic Claude Code.
//   2026-10-21 — Eine Sonde bleibt offline: ein isolierter Lauf startet
//                 rotctld nicht von selbst. Martin Fischer,
//                 KI-gestuetzt ueber Anthropic Claude.
//   2026-11-11 — Rotordialog: GS-232 am Netzserver oeffnet im Netzmodus
//                 mit Host/Port vorbelegt; host:port in der Schnittstelle
//                 gilt als Netzziel. Martin Fischer, KI-gestuetzt ueber
//                 Anthropic Claude.
//   2026-11-26 — Breit gezogen (breiter als hoch) stehen Rufzeichen,
//                 Karte, Peilung und Log in einer Spalte rechts vom Kompass
//                 statt zu verschwinden (Entwurf A). Martin Fischer,
//                 KI-gestuetzt ueber Anthropic Claude Code.
//   2026-08-10 — workSpot() entry point for "Turn rotor to <call>" from
//                 the Spot Hub. Enter in the callsign field now only
//                 looks the station up (it used to also start the
//                 rotator — moving the mast is not what Enter means).
//                 The QRZ locator is shown on the station card instead
//                 of only being written silently into the DX field.
//                 AI-assisted via Anthropic Claude (Cowork), operator
//                 Martin Fischer.
//   2026-09-16 — First live run against a microHAM ARCO on the LAN
//                 (GS-232A over TCP), three defects found in one go:
//                 the setup dialog's Connect used the port combo's
//                 stale currentData() instead of the address on screen
//                 and then saved that wrong value back; a rotctld whose
//                 controller link died (the ARCO drops a silent session
//                 after ~20 s) is now restarted on the reply watchdog
//                 instead of being reconnected to forever; rotctld
//                 exiting on its own is now reported. AI-assisted via
//                 Anthropic Claude (Claude Code), operator Martin Fischer.
//   2026-12-13 — Rotor settings: "Let other programs on this computer turn
//                 the rotor" und Port (PstRotatorListener, aus NereusSDR
//                 PR #846). KI-gestuetzt ueber Anthropic Claude.
// =================================================================

// --- From WorkedBefore.cpp ---
// =================================================================
// src/core/WorkedBefore.cpp  (Longpath)
// =================================================================
//
// Longpath-original — see WorkedBefore.h.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-07 — Created in C++20/Qt6 for NereusSDR, AI-assisted via
//                 Anthropic Claude (Cowork), operator Martin Fischer.
// =================================================================

// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Longpath source: src/core/WorkedBefore.cpp [@f1d5df64]
// Ported from Longpath source: src/gui/widgets/RotorLogbookPanel.cpp [@f1d5df64]
// Modification history (NereusSDR):
//   2026-12-20 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   Adapt the contact entry workflow to the TX slice and SQLite sidebar.
//   2026-12-20 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   Incremental exact-call history from SQLite and NereusSDR DXCC colors.
//   2026-12-22 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   A view of the contact in progress. The log is read on its own thread.
//   2026-12-23 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   Says how far a large change to the log is. The countries of the contacts
//   are worked out on the log's thread.

#include "QsoLogApplet.h"
#include "core/AdifParser.h"
#include "core/AppSettings.h"
#include "core/DxccColorProvider.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "core/recordings/RecordingNames.h"
#include "core/wavelog/WavelogUploads.h"
#include "gui/logbook/LogWorkBar.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/panels/ContactEntry.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

namespace {
constexpr int kLastLogged = 5;
}

QsoLogApplet::QsoLogApplet(RadioModel* model, ContactInProgress* contact, QWidget* parent)
    : AppletWidget(model, parent), m_contact(contact)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    // The container supplies the title bar.
    auto* inside = new QWidget(this);
    layout->addWidget(inside);
    auto* column = new QVBoxLayout(inside);
    column->setContentsMargins(6, 5, 6, 6);
    column->setSpacing(6);
    auto* top = new QHBoxLayout;
    m_tx = makeLabel(QStringLiteral("tx"), 12, Style::kAccent, inside, true);
    m_tx->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_tx->setWordWrap(true); // A long mode goes below the frequency.
    m_clock = makeLabel(QStringLiteral("clock"), 12, Style::kTextSecondary, inside, false, true);
    top->addWidget(m_tx, 1);
    top->addWidget(m_clock, 0, Qt::AlignTop);
    column->addLayout(top);
    m_entry = new ContactEntry(contact, tr("Log QSO"), inside);
    column->addWidget(m_entry);
    QPushButton* const spot = makeButton(QStringLiteral("spot"), tr("Spot…"), m_entry);
    spot->setToolTip(tr("Tell others that this callsign is on the air"));
    connect(spot, &QPushButton::clicked, this, &QsoLogApplet::openSpot);
    m_entry->buttons()->addWidget(spot);
    QPushButton* const book = makeButton(QStringLiteral("openLogbook"), tr("Logbook"), m_entry);
    m_entry->buttons()->addWidget(book);
    connect(book, &QPushButton::clicked, this, &QsoLogApplet::openLogbook);
    m_lastTitle = makeLabel(QStringLiteral("lastTitle"), 12, Style::kTextSecondary, inside);
    m_lastTitle->setText(tr("Last logged"));
    column->addWidget(m_lastTitle);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(7);
    grid->setVerticalSpacing(2);
    grid->setColumnStretch(3, 1);
    for (int row = 0; row < kLastLogged; ++row) {
        const char* const tones[] = {Style::kAccent, Style::kGreenText, Style::kTextPrimary, Style::kTextSecondary, Style::kTextSecondary};
        for (int part = 0; part < 5; ++part) {
            QLabel* const cell = makeLabel(QStringLiteral("last_%1_%2").arg(row).arg(part), 12, tones[part], inside, part == 0);
            if (part == 3) { cell->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); }
            grid->addWidget(cell, row, part);
            m_last.append(cell);
        }
    }
    column->addLayout(grid);

    connect(contact, &ContactInProgress::changed, this, &QsoLogApplet::refresh);
    connect(contact, &ContactInProgress::logged, this, &QsoLogApplet::saved);
    connect(&m_timer, &QTimer::timeout, this, &QsoLogApplet::syncFromModel);
    showLast({});
    syncFromModel();
}

void QsoLogApplet::showEvent(QShowEvent* event)
{
    AppletWidget::showEvent(event);
    syncFromModel();
    readLast();
    m_timer.start(1000);
}

void QsoLogApplet::hideEvent(QHideEvent* event)
{
    m_timer.stop();
    AppletWidget::hideEvent(event);
}

void QsoLogApplet::syncFromModel()
{
    m_contact->readRadio();
    refresh();
}

void QsoLogApplet::refresh()
{
    setWords(m_clock, QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm:ss")) + QStringLiteral(" UTC"));
    const RadioNow radio = m_contact->radio();
    const QString tuned = QStringList{tr("TX %1").arg(radio.slice).trimmed(), recordingFrequencyText(radio.hz), radio.band}.join(u' ');
    // The mode stays in one piece.
    const QString mode = ContactFields::modeWords(radio.mode, radio.submode).replace(u' ', QChar::Nbsp);
    setWords(m_tx, !radio.known ? tr("TX unavailable") : QString(tuned.simplified() + u' ' + mode).trimmed());
}

void QsoLogApplet::saved()
{
    m_lastCall = m_entry->savedCall();
    if (m_uploads && !m_uploads->destination().isEmpty()) {
        m_entry->say(m_entry->savedWords() + tr(". Waiting for Wavelog."));
    }
    emit contactSaved();
}

// ---- what the log has -----------------------------------------------------

void QsoLogApplet::startHistory(DxccColorProvider* provider)
{
    m_dxcc = provider;
    if (provider) {
        provider->loadCtyDatSoon();
        provider->colorWorked = QColor();
    }
    if (LogbookAccess* const log = m_contact->logbook()) {
        connect(log, &LogbookAccess::changed, this, &QsoLogApplet::refreshHistory, Qt::UniqueConnection);
        if (!m_work) {
            m_work = new LogWorkBar(log, this);
            static_cast<QVBoxLayout*>(layout())->insertWidget(0, m_work);
        }
    }
    refreshHistory();
}

// Only what is new since the last time, a few contacts at a time.
void QsoLogApplet::refreshHistory()
{
    if (isVisible()) { readLast(); }
    LogbookAccess* const access = m_contact->logbook();
    LogbookWorker* const log = access ? access->log() : nullptr;
    if (!log) { return; }
    if (m_loading) {
        m_pendingRefresh = true;
        return;
    }
    m_loading = true;
    struct Read {
        qint64 last;
        DxccWorkedStatus worked;
        bool ok{true};
    };
    auto read = std::make_shared<Read>();
    read->last = m_lastId;
    log->inBatches(this, [read](LogbookStore& store) {
        QVector<LogbookStore::HistoryRow> rows;
        QVector<QsoRecord> records;
        read->ok = store.historySince(read->last, rows, LogbookStore::kBatch);
        for (LogbookStore::HistoryRow& row : rows) {
            read->last = row.id;
            if (!row.adif.isEmpty()) {
                const auto parsed = AdifParser::parse(row.adif);
                if (!parsed.isEmpty()) { row.band = parsed.first().band; }
            }
            if (!row.call.isEmpty() && !row.band.isEmpty() && !row.mode.isEmpty()) {
                records.append(QsoRecord{row.call, row.band, AdifParser::normaliseMode(row.mode, {}), {}});
            }
        }
        DxccColorProvider::resolveLocal(records, read->worked);
        return read->ok && rows.size() == LogbookStore::kBatch;
    }, [this, read] {
        m_loading = false;
        m_lastId = read->last;
        if (m_dxcc) {
            m_dxcc->appendLocalContacts(read->worked);
            m_dxcc->setEnabled(AppSettings::instance().value(
                DxccColorProvider::kLocalColorsKey, m_dxcc->qsoCount() > 0 ? "True" : "False").toString() == "True");
        }
        if (std::exchange(m_pendingRefresh, false)) { refreshHistory(); }
    });
}

void QsoLogApplet::readLast()
{
    LogbookAccess* const access = m_contact->logbook();
    LogbookWorker* const log = access ? access->log() : nullptr;
    if (!log || m_readingLast) { return; }
    m_readingLast = true;
    log->ask<QVector<LogContact>>(this, [](LogbookStore& store) { return store.page({}, {}, 0, kLastLogged).rows; },
                                  [this](const QVector<LogContact>& rows) {
        m_readingLast = false;
        showLast(rows);
    });
}

void QsoLogApplet::showLast(const QVector<LogContact>& rows)
{
    m_lastTitle->setVisible(!rows.isEmpty());
    for (int row = 0; row < kLastLogged; ++row) {
        QStringList parts(5);
        if (row < rows.size()) {
            const LogEntry& entry = rows[row].entry;
            parts = {entry.call, entry.band, ContactFields::modeName(entry.mode, entry.submode), entry.name.simplified(),
                     QLocale().toString(entry.timeOn.toUTC().date(), QStringLiteral("d MMM"))};
        }
        for (int part = 0; part < 5; ++part) {
            setWords(m_last[row * 5 + part], parts[part]);
            m_last[row * 5 + part]->setVisible(row < rows.size());
        }
    }
}

void QsoLogApplet::setUploads(WavelogUploads* uploads)
{
    if (m_uploads) { disconnect(m_uploads, nullptr, this, nullptr); }
    m_uploads = uploads;
    connect(uploads, &WavelogUploads::confirmed, this, [this](qint64, const QString& call) {
        if (!m_lastCall.isEmpty() && call.compare(m_lastCall, Qt::CaseInsensitive) == 0 && m_contact->call().isEmpty()) {
            m_entry->say(m_entry->savedWords() + tr(", and in Wavelog."));
            m_lastCall.clear();
        }
    });
}

} // namespace NereusSDR
