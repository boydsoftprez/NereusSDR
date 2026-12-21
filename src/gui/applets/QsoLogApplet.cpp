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

#include "QsoLogApplet.h"
#include "core/wavelog/WavelogUploads.h"
#include "gui/StyleConstants.h"
#include "models/Band.h"
#include "core/AdifParser.h"
#include "core/AppSettings.h"
#include "core/DxccColorProvider.h"

#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>
#include <QFileInfo>
#include <QTimeZone>

#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

namespace NereusSDR {

namespace {
QString contactBand(qint64 hz)
{
    const Band band = bandFromFrequency(hz);
    return band == Band::GEN || band == Band::WWV ? QString() : bandLabel(band);
}

QString describeSlice(const QString& role, const WavelogSlice& slice)
{
    QString frequency = QString::number(slice.hz);
    for (int i = frequency.size() - 3; i > 0; i -= 3) { frequency.insert(i, '.'); }
    return QStringLiteral("%1 %2   %3   %4  %5")
        .arg(role, QString(slice.letter), frequency, contactBand(slice.hz), slice.mode);
}
} // namespace

QsoLogApplet::QsoLogApplet(RadioModel* model, WavelogSync::Reader reader,
                           QString path, QWidget* parent)
    : AppletWidget(model, parent), m_read(std::move(reader)), m_path(std::move(path))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    // The container supplies the title bar.
    m_clock = new QLabel(this);
    m_clock->setAlignment(Qt::AlignRight);
    auto* form = new QGridLayout;
    layout->addLayout(form);
    form->setContentsMargins(6, 5, 6, 6);
    form->setSpacing(4);
    form->setColumnStretch(0, 1);
    form->setColumnStretch(1, 1);
    m_tx = new QLabel(this);
    m_tx->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(Style::kAccent));
    m_rx = new QLabel(this);
    auto* top = new QHBoxLayout;
    top->addWidget(m_tx);
    top->addWidget(m_clock);
    form->addLayout(top, 0, 0, 1, 2);
    form->addWidget(m_rx, 1, 0, 1, 2);
    const auto field = [this, form](int row, int col, int span, const QString& label,
                                    const QString& id) {
        auto* edit = new QLineEdit(this);
        edit->setObjectName(id);
        edit->setAccessibleName(label);
        edit->setStyleSheet(WorkspacePreview::lookQss(Style::kLineEditStyle, edit));
        edit->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        auto* caption = new QLabel(label, this);
        caption->setBuddy(edit);
        form->addWidget(caption, row, col, 1, span);
        form->addWidget(edit, row + 1, col, 1, span);
        return edit;
    };
    m_call = field(2, 0, 1, tr("Callsign"), "call");
    m_grid = field(2, 1, 1, tr("Grid"), "grid");
    m_history = new QLabel(this);
    m_history->setObjectName("workedHistory");
    m_history->setTextFormat(Qt::PlainText);
    m_history->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("color: %1;").arg(Style::kGreenText), m_history));
    m_history->setWordWrap(true);
    m_history->hide();
    form->addWidget(m_history, 4, 0, 1, 2);
    m_sent = field(5, 0, 1, tr("RST sent"), "sent");
    m_received = field(5, 1, 1, tr("RST received"), "received");
    m_name = field(7, 0, 2, tr("Name"), "name");
    m_comment = field(9, 0, 2, tr("Comment"), "comment");
    // From Longpath RotorLogbookPanel.cpp:656 [@f1d5df64]
    m_sent->setText(QStringLiteral("59"));
    m_received->setText(QStringLiteral("59"));
    auto* actions = new QHBoxLayout;
    form->addLayout(actions, 11, 0, 1, 2);
    m_save = styledButton(tr("Log QSO"));
    m_save->setObjectName("save");
    m_save->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral(
        "QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }"
        "QPushButton:disabled { color: %4; }")
        .arg(Style::kBlueBg, Style::kBlueText, Style::kBlueBorder, Style::kDisabledText), m_save));
    QPushButton* clear = styledButton(tr("Clear"));
    QPushButton* book = styledButton(tr("Logbook"));
    for (QPushButton* button : {m_save, clear, book}) {
        button->setCheckable(false);
        actions->addWidget(button);
    }
    m_status = new QLabel(this);
    m_status->setObjectName("status");
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    form->addWidget(m_status, 12, 0, 1, 2);
    connect(book, &QPushButton::clicked, this, &QsoLogApplet::openLogbook);
    connect(clear, &QPushButton::clicked, this, &QsoLogApplet::clearStation);
    connect(m_save, &QPushButton::clicked, this, &QsoLogApplet::save);
    connect(m_call, &QLineEdit::textChanged, this, [this] {
        displayHistory();
        m_showResult = false;
        syncFromModel();
    });
    connect(&m_timer, &QTimer::timeout, this, &QsoLogApplet::syncFromModel);
    syncFromModel();
}

void QsoLogApplet::showEvent(QShowEvent* event)
{
    AppletWidget::showEvent(event);
    syncFromModel();
    m_timer.start(1000);
}

void QsoLogApplet::hideEvent(QHideEvent* event)
{
    m_timer.stop();
    AppletWidget::hideEvent(event);
}

void QsoLogApplet::syncFromModel()
{
    m_clock->setText(QDateTime::currentDateTimeUtc().toString("HH:mm:ss 'UTC'"));
    const auto radio = m_read();
    const bool ready = radio && radio->tx.hz > 0;
    m_tx->setText(ready ? describeSlice("TX", radio->tx) : tr("TX unavailable"));
    m_rx->setText(radio && radio->rx ? describeSlice("RX", *radio->rx) : tr("RX unavailable"));
    m_save->setEnabled(!m_path.isEmpty() && ready && !m_call->text().trimmed().isEmpty());
    if (m_path.isEmpty()) {
        m_status->setText(tr("Pair with the Core to use its logbook."));
        return;
    }
    if (!m_showResult) {
        m_status->setText(ready ? tr("Ready to log locally") : tr("Connect a radio and select TX."));
    }
}

void QsoLogApplet::clearStation()
{
    // From Longpath RotorLogbookPanel.cpp:3079 [@f1d5df64]
    // Clear only what belongs to the contact just made. The locators
    // and the reports stay — the next station is usually worked with
    // the same defaults, and retyping "59" every time is friction.
    // Clear the DX locator too, and forget that it was hand-entered.
    // Carrying the last station's grid into the next contact is how a
    // whole run of contest QSOs ends up logged from one square.
    m_call->clear();
    m_grid->clear();
    m_name->clear();
    m_comment->clear();
    m_showResult = false;
    syncFromModel();
    m_call->setFocus();
}

void QsoLogApplet::startHistory(DxccColorProvider* provider)
{
    m_dxcc = provider;
    if (provider) {
        provider->ensureCtyDatLoaded();
        provider->colorWorked = QColor();
    }
    connect(this, &QsoLogApplet::contactSaved, this, &QsoLogApplet::refreshHistory, Qt::UniqueConnection);
    refreshHistory();
}

void QsoLogApplet::refreshHistory()
{
    if (m_loading) { m_pendingRefresh = true; return; }
    m_loading = true;
    struct Batch {
        QVector<LogbookStore::HistoryRow> rows;
        QVector<QsoRecord> records;
        bool ok = true;
    };
    auto* watcher = new QFutureWatcher<Batch>(this);
    connect(watcher, &QFutureWatcher<Batch>::finished, this, [this, watcher] {
        Batch batch = watcher->future().takeResult();
        watcher->deleteLater();
        m_loading = false;
        m_historyReady = batch.ok;
        if (batch.ok) {
            // From Longpath WorkedBefore.cpp:73-86 [@f1d5df64]
            for (const auto& row : std::as_const(batch.rows)) {
                m_lastId = row.id;
                if (row.call.isEmpty()) { continue; }
                Summary& summary = m_worked[row.call];
                if (++summary.count == 1 || row.utc >= summary.utc) {
                    summary.utc = row.utc;
                    summary.band = row.band;
                    summary.mode = row.mode;
                }
            }
            if (m_dxcc) {
                m_dxcc->appendLocalContacts(std::move(batch.records));
                m_dxcc->setEnabled(AppSettings::instance().value(
                    DxccColorProvider::kLocalColorsKey, "False").toString() == "True");
            }
        }
        displayHistory();
        if (std::exchange(m_pendingRefresh, false)) { refreshHistory(); }
    });
    auto promise = std::make_shared<QPromise<Batch>>();
    promise->start();
    watcher->setFuture(promise->future());
    QThreadPool::globalInstance()->start([promise, path = m_path, last = m_lastId] {
        Batch batch;
        LogbookStore store;
        if (QFileInfo::exists(path)) {
            batch.ok = store.open(path) && store.historySince(last, batch.rows);
        }
        for (auto& row : batch.rows) {
            if (!row.adif.isEmpty()) {
                const auto records = AdifParser::parse(row.adif);
                if (!records.isEmpty()) { row.band = records.first().band; }
                row.adif.clear();
            }
            if (!row.band.isEmpty() && !row.mode.isEmpty()) {
                batch.records.append(QsoRecord{row.call, row.band, AdifParser::normaliseMode(row.mode, {}), {}});
            }
        }
        promise->addResult(std::move(batch));
        promise->finish();
    });
}

void QsoLogApplet::displayHistory()
{
    const QString call = m_call->text().trimmed().toUpper();
    m_history->setVisible(!call.isEmpty());
    if (call.isEmpty()) { m_history->clear(); return; }
    if (!m_historyReady) {
        m_history->setText(m_loading ? tr("Checking local logbook…") : tr("History unavailable"));
        return;
    }
    const Summary summary = m_worked.value(call);
    if (!summary.count) {
        m_history->setText(tr("No prior QSO in local logbook"));
        return;
    }
    const QDateTime last = QDateTime::fromSecsSinceEpoch(summary.utc, QTimeZone::utc());
    const QString count = summary.count == 1 ? tr("Worked once") : tr("Worked %1 times").arg(summary.count);
    const QString details = (summary.band + " " + summary.mode).trimmed();
    m_history->setText(tr("%1 · Last %2 UTC\nLast QSO  %3 · %4 UTC")
        .arg(count, last.toString("dd MMM yyyy"), details.isEmpty() ? tr("No band or mode") : details,
             last.toString("HH:mm")));
}

void QsoLogApplet::setUploads(WavelogUploads* uploads)
{
    m_uploads = uploads;
    connect(uploads, &WavelogUploads::confirmed, this, [this](qint64 id, const QString& call) {
        if (id == m_lastQueued && m_showResult && m_call->text().isEmpty()) {
            m_status->setText(tr("%1 saved locally and in Wavelog").arg(call));
        }
    });
}

void QsoLogApplet::save()
{
    // From Longpath RotorLogbookPanel.cpp:2929 [@f1d5df64]
    const auto radio = m_read();
    if (!radio || radio->tx.hz <= 0) { syncFromModel(); return; }
    LogEntry e;
    e.call = m_call->text().trimmed().toUpper();
    if (!e.isValid()) { return; }
    e.timeOn = QDateTime::currentDateTimeUtc();
    e.freqMHz = radio->tx.hz / 1e6;
    e.band = contactBand(radio->tx.hz);
    e.gridSquare = m_grid->text().trimmed().toUpper();
    e.name = m_name->text().trimmed();
    e.comment = m_comment->text().trimmed();
    e.rstSent = m_sent->text().trimmed();
    e.rstRcvd = m_received->text().trimmed();
    // From Longpath RotorLogbookPanel.cpp:2949 [@f1d5df64]
    // ADIF has no LSB/USB mode — those are submodes of SSB, and a
    // record with MODE=LSB is rejected or silently rewritten.
    const QString& m = radio->tx.mode;
    if (m == "LSB" || m == "USB") {
        e.mode = "SSB";
        e.submode = m;
    } else if (m == "CWL" || m == "CWU") {
        e.mode = "CW";
    } else {
        e.mode = m;
    }

    m_showResult = true;
    LogbookStore store;
    if (!store.open(m_path)) { m_status->setText(store.error()); return; }
    using Result = LogbookStore::SaveResult;
    const QString destination = m_uploads ? m_uploads->destination() : QString();
    qint64 id = 0;
    Result result = store.saveContact(e, false, destination, &id);
    // From Longpath RotorLogbookPanel.cpp:3009 [@f1d5df64]
    // Ask, do not refuse. Working the same station twice on one band
    // and mode inside a couple of minutes is unusual but legitimate —
    // a botched exchange repeated, a contest dupe logged deliberately.
    // The same rule the importer uses, so one idea of "the same QSO"
    // rather than two that disagree.
    if (result == Result::Similar) {
        if (QMessageBox::question(this, tr("Possible duplicate"),
                tr("%1 is already logged near this time. Log it again?").arg(e.call),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            m_status->setText(tr("Canceled. Contact unchanged."));
            return;
        }
        result = store.saveContact(e, true, destination, &id);
    }
    if (result != Result::Saved) {
        m_status->setText(result == Result::Identical ? tr("Already logged.") : store.error());
        return;
    }
    clearStation();
    m_showResult = true;
    m_status->setText(e.band.isEmpty() ? tr("Saved %1 locally").arg(e.call)
                                      : tr("Saved %1 on %2 locally").arg(e.call, e.band));
    if (LogbookStore::isReplica(m_path)) {
        m_status->setText(tr("Saved %1 · Queued for Core").arg(e.call));
    }
    m_lastQueued = destination.isEmpty() ? 0 : id;
    if (m_lastQueued) {
        m_status->setText(tr("Saved %1 locally · Upload queued").arg(e.call));
        m_uploads->wake();
    }
    emit contactSaved();
}

} // namespace NereusSDR
