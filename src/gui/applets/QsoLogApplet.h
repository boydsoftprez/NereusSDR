// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sidebar widget interface.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/applets/AppletWidget.h"

#include <QPointer>
#include <QTimer>

class QLabel;

namespace NereusSDR {

class ContactEntry;
class LogWorkBar;
class ContactInProgress;
class DxccColorProvider;
class WavelogUploads;

// The contact in progress and the last ones logged, in the main window.
class NEREUS_GUI_EXPORT QsoLogApplet final : public AppletWidget {
    Q_OBJECT
public:
    QsoLogApplet(RadioModel* model, ContactInProgress* contact, QWidget* parent = nullptr);
    QString appletId() const override { return QStringLiteral("qso_log"); }
    QString appletTitle() const override { return tr("QSO Log"); }
    void syncFromModel() override;
    // Colors spots by what is in the log, from now on.
    void startHistory(DxccColorProvider* provider);
    void refreshHistory();
    void setUploads(WavelogUploads* uploads);

signals:
    void openLogbook();
    void openSpot(); // The dialog that sends one.
    void contactSaved();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void refresh();
    void saved();
    void readLast();
    void showLast(const QVector<LogContact>& rows);

    ContactInProgress* const m_contact;
    DxccColorProvider* m_dxcc = nullptr;
    qint64 m_lastId = 0;
    bool m_loading = false;
    bool m_pendingRefresh = false;
    bool m_readingLast = false;
    QPointer<WavelogUploads> m_uploads;
    QString m_lastCall; // Not in Wavelog yet, as far as known.
    QTimer m_timer;
    QLabel* m_tx;
    QLabel* m_clock;
    ContactEntry* m_entry;
    LogWorkBar* m_work{nullptr};
    QLabel* m_lastTitle;
    QVector<QLabel*> m_last;
};

} // namespace NereusSDR
