// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog settings.
#include "WavelogPage.h"

#include "core/AppSettings.h"
#include "core/LogbookSync.h"
#include "gui/StyleConstants.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include <QComboBox>
#include "core/wavelog/WavelogCredentials.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QJsonObject>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace NereusSDR {

WavelogPage::WavelogPage(WavelogSync* sync, QWidget* parent)
    : SetupPage(QStringLiteral("Wavelog"), parent)
{
    Style::applyDarkPageStyle(this);
    auto* enable = new QCheckBox(tr("Send live radio updates to Wavelog"), this);
    addContent(enable);
    QGroupBox* server = addSection(tr("Wavelog connection"));
    auto* form = new QFormLayout;
    static_cast<QVBoxLayout*>(server->layout())->addLayout(form);
    auto* url = new QLineEdit(server);
    url->setObjectName(QStringLiteral("wavelogServer"));
    url->setPlaceholderText(QStringLiteral("https://log.example.org"));
    auto* key = new QLineEdit(server);
    key->setObjectName(QStringLiteral("wavelogKey"));
    key->setEchoMode(QLineEdit::Password);
    key->setPlaceholderText(tr("v1 (Legacy) Read/Write API key"));
    auto* remember = new QCheckBox(tr("Remember API key on this computer"), server);
    remember->setObjectName(QStringLiteral("wavelogRememberKey"));
    auto* name = new QLineEdit(server);
    auto* test = new QPushButton(tr("Send test update"), server);
    test->setAutoDefault(false);
    form->addRow(tr("Server URL"), url);
    form->addRow(tr("API key"), key);
    form->addRow(QString(), remember);
    form->addRow(tr("Radio name"), name);
    form->addRow(test);
    auto* note = new QLabel(tr("A remembered key lets live updates resume at startup if left enabled. "
                               "A test sends the current radio settings once."), server);
    note->setWordWrap(true);
    addToSection(note);
    auto* warning = new QLabel(server);
    warning->setWordWrap(true);
    warning->hide();
    addToSection(warning);
    addSection(tr("Last radio update"));
    auto* status = new QLabel(this);
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    addToSection(status);
    if (!sync) {
        setEnabled(false);
        return;
    }

    WavelogUploads* uploads = sync->uploads();
    QGroupBox* section = addSection(tr("QSO uploads"));
    auto* automatic = new QCheckBox(tr("Automatically upload new contacts from QSO Log"), section);
    automatic->setObjectName("wavelogAutoUpload");
    addToSection(automatic);
    auto* station = new QComboBox(section);
    station->setObjectName("wavelogStation");
    station->setStyleSheet(QStringLiteral("QComboBox:disabled { color: %1; }").arg(Style::kTextPrimary));
    station->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* load = new QPushButton(tr("Load stations"), section);
    load->setAutoDefault(false);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Station profile"), section));
    row->addWidget(station, 1);
    row->addWidget(load);
    static_cast<QVBoxLayout*>(section->layout())->addLayout(row);
    auto* explanation = new QLabel(tr("Existing contacts and ADIF imports stay local. "
                                     "Turn uploads off to change station or connection."), section);
    explanation->setWordWrap(true);
    const bool remote = sync->remoteClient();
    LogbookSync* replica = remote && sync->parent()
        ? sync->parent()->findChild<LogbookSync*>() : nullptr;
    auto* save = new QPushButton(tr("Save to Core and enable uploads"), section);
    save->setObjectName("wavelogSaveToCore");
    save->setAutoDefault(false);
    save->setVisible(remote);
    save->setEnabled(false);
    if (remote) {
        section->setTitle(tr("Core QSO uploads"));
        automatic->setText(tr("Automatically upload new contacts from all paired clients"));
        explanation->setTextFormat(Qt::PlainText);
        row->addWidget(save);
    }
    addToSection(explanation);
    auto* queueStatus = new QLabel(section);
    queueStatus->setTextFormat(Qt::PlainText);
    queueStatus->setWordWrap(true);
    auto* retry = new QPushButton(tr("Retry now"), section);
    retry->setAutoDefault(false);
    auto* queueRow = new QHBoxLayout;
    queueRow->addWidget(queueStatus, 1);
    queueRow->addWidget(retry);
    static_cast<QVBoxLayout*>(section->layout())->addLayout(queueRow);
    auto* result = new QLabel(section);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    result->hide();
    addToSection(result);

    const AppSettings& settings = AppSettings::instance();
    url->setText(sync->key().isEmpty() ? settings.value("Wavelog/Server").toString() : sync->server());
    name->setText(settings.value("Wavelog/RadioName", "NereusSDR").toString());
    key->setText(sync->key());
    remember->setChecked(WavelogCredentials::remembered());
    if (remember->isChecked() && sync->key().isEmpty()) {
        warning->setText(tr("Could not load the saved key for this server. Enter it again or unlock your credential store."));
        warning->show();
    }
    const auto refresh = [=] {
        const QSignalBlocker block(enable);
        enable->setChecked(sync->enabled());
        url->setReadOnly(sync->enabled() || uploads->enabled());
        key->setReadOnly(sync->enabled() || uploads->enabled());
        name->setReadOnly(sync->enabled());
        status->setText(sync->status() + "\n" + sync->lastUpdate());
    };
    connect(sync, &WavelogSync::statusChanged, this, refresh);
    const auto showCore = [=] {
        if (!remote) { return; }
        const QSignalBlocker block(automatic);
        const bool available = replica && replica->canConfigureUploads();
        const bool on = replica && replica->uploadsEnabled();
        automatic->setChecked(on);
        automatic->setEnabled(available && replica->savedStation() > 0);
        retry->setEnabled(available && on);
        load->setEnabled(available && !uploads->busy());
        save->setEnabled(available && !uploads->busy() && station->currentData().toInt() > 0);
        queueStatus->setText(replica && !replica->uploadStatus().isEmpty()
            ? replica->uploadStatus() : tr("Waiting for the Core to report upload status."));
        explanation->setText(available
            ? tr("To change the Core destination, load stations with the URL and key above, "
                 "choose a station, then save. This replaces the Core’s saved key. "
                 "ADIF imports are never uploaded.")
            : tr("Core configuration requires a paired connection and credential storage on the Core."));
    };
    const auto updateQueue = [=] {
        const QSignalBlocker block(automatic);
        const QSignalBlocker choices(station);
        automatic->setChecked(uploads->enabled());
        automatic->setEnabled(uploads->station() > 0 && (uploads->enabled() || !uploads->busy()));
        station->clear();
        station->addItem(tr("Choose a station"), 0);
        const auto& stations = uploads->stations();
        for (auto it = stations.cbegin(); it != stations.cend(); ++it) {
            station->addItem(it.value(), it.key());
        }
        station->setCurrentIndex(station->findData(uploads->station()));
        station->setEnabled(!uploads->enabled() && !uploads->busy() && !stations.isEmpty());
        load->setEnabled(!uploads->enabled() && !uploads->busy());
        retry->setEnabled(uploads->enabled() && !uploads->busy());
        queueStatus->setText(uploads->status());
        station->setToolTip(station->currentText());
        showCore();
        refresh();
    };
    connect(uploads, &WavelogUploads::changed, this, updateQueue);
    updateQueue();
    const auto persist = [=] {
        AppSettings& s = AppSettings::instance();
        if (sync->validServer()) {
            s.setValue("Wavelog/Server", sync->server());
        } else {
            s.remove("Wavelog/Server");
        }
        s.setValue("Wavelog/RadioName", sync->name());
        if (remember->isChecked() && !sync->key().isEmpty() && sync->validServer()) {
            const bool saved = WavelogCredentials::save(*sync);
            warning->setText(tr("Could not save the key. Check your system credential store."));
            warning->setVisible(!saved);
        } else {
            s.remove("Wavelog/Enabled");
        }
    };
    const auto apply = [=](bool enabled) {
        sync->configure(url->text(), name->text(), key->text(), enabled);
        persist();
        refresh();
    };
    connect(load, &QPushButton::clicked, this, [=] {
        if (remote) {
            uploads->reset();
            if (!sync->enabled()) { sync->configure(url->text(), name->text(), key->text(), false); }
        } else if (!sync->enabled()) {
            apply(sync->wanted());
        }
        uploads->loadStations();
    });
    connect(station, &QComboBox::currentIndexChanged, this, [=] {
        if (remote) {
            showCore();
        } else {
            uploads->select(station->currentData().toInt(), false);
        }
    });
    const auto submit = [=](const QJsonObject& request) {
        const bool sent = replica && replica->configureUploads(request);
        showCore();
        result->setText(sent ? tr("Waiting for the Core…") : tr("Could not reach the Core."));
        result->show();
    };
    if (remote) {
        if (replica) {
            connect(replica, &LogbookSync::uploadStatusChanged, this, showCore);
            connect(replica, &LogbookSync::configurationFinished, this, [=](bool ok) {
                showCore();
                result->setText(ok ? tr("Core accepted the request.")
                                   : tr("Change unconfirmed. Check the Core status and try again."));
                result->show();
            });
        }
        connect(uploads, &WavelogUploads::changed, this, [=] {
            result->setVisible(uploads->status() != tr("Uploads off"));
            result->setText(uploads->status());
        });
        connect(save, &QPushButton::clicked, this, [=] {
            const int id = station->currentData().toInt();
            if (!uploads->stations().contains(id) || sync->server() != url->text().trimmed()
                || sync->key() != key->text().trimmed()) { return; }
            submit({{"action", "set"}, {"server", sync->server()}, {"key", sync->key()}, {"station", id}});
        });
        connect(retry, &QPushButton::clicked, this, [=] { submit({{"action", "retry"}}); });
    } else {
        connect(retry, &QPushButton::clicked, uploads, &WavelogUploads::retry);
    }
    connect(automatic, &QCheckBox::toggled, this, [=](bool checked) {
        if (remote) {
            submit({{"action", "enabled"}, {"enabled", checked}});
            return;
        }
        uploads->select(station->currentData().toInt(), checked);
        AppSettings& s = AppSettings::instance();
        s.setValue("Wavelog/UploadServer", sync->server());
        s.setValue("Wavelog/StationId", uploads->station());
        s.setValue("Wavelog/StationLabel", station->currentText());
        s.setValue("Wavelog/Uploads", uploads->enabled() ? "True" : "False");
    });
    connect(key, &QLineEdit::textEdited, this, [=] {
        uploads->reset();
        uploads->signInReplaced();
        AppSettings::instance().remove("Wavelog/Uploads");
    });
    connect(remember, &QCheckBox::toggled, this, [=](bool checked) {
        if (!checked) {
            const bool removed = WavelogCredentials::forget();
            warning->setText(tr("Could not remove the saved key. Unlock your credential store and try again."));
            warning->setVisible(!removed);
            if (!removed) {
                const QSignalBlocker block(remember);
                remember->setChecked(true);
            }
        } else if (sync->enabled()) {
            persist();
        } else {
            apply(sync->wanted());
        }
    });
    // Changing the destination must never carry a saved key to another server.
    connect(url, &QLineEdit::textEdited, this, [=] {
        key->clear();
        AppSettings::instance().remove("Wavelog/Uploads");
        if (WavelogCredentials::remembered()) { remember->setChecked(false); }
        sync->configure(url->text(), name->text(), {}, false);
    });
    connect(key, &QLineEdit::editingFinished, this, [=] {
        if (remember->isChecked() && !sync->enabled() && key->isModified()) {
            key->setModified(false);
            if (key->text().trimmed().isEmpty()) { remember->setChecked(false); }
            apply(sync->wanted()); // A new key resumes what a refused one stopped.
        }
    });
    connect(enable, &QCheckBox::toggled, this, apply);
    connect(test, &QPushButton::clicked, this, [=] {
        if (!sync->enabled()) { apply(sync->wanted()); }
        sync->sendTest();
    });
    refresh();
}

} // namespace NereusSDR
