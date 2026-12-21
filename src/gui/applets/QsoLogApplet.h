// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sidebar widget interface.
#pragma once

#include "gui/applets/AppletWidget.h"
#include "core/wavelog/WavelogSync.h"
#include "core/LogbookStore.h"

class QLineEdit;

namespace NereusSDR {

class DxccColorProvider;

class NEREUS_GUI_EXPORT QsoLogApplet final : public AppletWidget {
    Q_OBJECT
public:
    QsoLogApplet(RadioModel* model, WavelogSync::Reader reader,
                 QString path = LogbookStore::defaultPath(), QWidget* parent = nullptr);
    QString appletId() const override { return QStringLiteral("qso_log"); }
    QString appletTitle() const override { return tr("QSO Log"); }
    void syncFromModel() override;
    void startHistory(DxccColorProvider* provider);
    void refreshHistory();
    QString logbookPath() const { return m_path; }
    void setUploads(WavelogUploads* uploads);

signals:
    void openLogbook();
    void contactSaved();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Summary {
        int count = 0;
        qint64 utc = 0;
        QString band;
        QString mode;
    };
    void displayHistory();
    QLabel* m_history;
    DxccColorProvider* m_dxcc = nullptr;
    QHash<QString, Summary> m_worked;
    qint64 m_lastId = 0;
    bool m_loading = false;
    bool m_pendingRefresh = false;
    bool m_historyReady = false;
    WavelogUploads* m_uploads = nullptr;
    qint64 m_lastQueued = 0;
    void clearStation();
    void save();
    WavelogSync::Reader m_read;
    const QString m_path;
    QTimer m_timer;
    QLabel* m_clock;
    QLabel* m_tx;
    QLabel* m_rx;
    QLabel* m_status;
    bool m_showResult = false;
    QPushButton* m_save;
    QLineEdit* m_call;
    QLineEdit* m_grid;
    QLineEdit* m_sent;
    QLineEdit* m_received;
    QLineEdit* m_name;
    QLineEdit* m_comment;
};

} // namespace NereusSDR
