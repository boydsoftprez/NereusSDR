// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Confirmations panel of the station logbook.
#pragma once

#include "core/logbook/Confirmations.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/CardPicture.h"
#include "gui/logbook/LogbookPanel.h"

#include <QPointer>
#include <QTimer>

#include <atomic>
#include <memory>
#include <optional>

class QLabel;
class QPushButton;
class QStackedWidget;

namespace NereusSDR {

class LogbookAccess;
class LogChanger;
class PanelTable;
class UndoBar;

// Whom to ask for a card, a picture of the operator's own, and the
// confirmations that fit no contact. Nothing is sent from here: asking marks
// the card as requested in the log.
class NEREUS_GUI_EXPORT ConfirmationsPanel final : public LogbookPanel {
    Q_OBJECT
public:
    explicit ConfirmationsPanel(LogbookAccess* logbook, QWidget* parent = nullptr);
    ~ConfirmationsPanel() override;

    QString id() const override { return QStringLiteral("confirmations"); }
    QString title() const override;
    QSize usableMinimum() const override { return {330, 240}; }
    void showChosen(const QVector<QUuid>& contacts) override;

    const QVector<CardToAsk>& cards() const { return m_cards; }
    const QImage& picture() const { return m_picture; }
    // One that LoTW, eQSL or QRZ gave and that fits no contact, or several.
    struct Unmatched {
        qint64 id{0};
        QString from, call, details;
        bool several{false};
        int withStation{0}; // Contacts in the log with that callsign.
    };
    const QVector<Unmatched>& unmatched() const { return m_unmatched; }

protected:
    void showEvent(QShowEvent* event) override;

private:
    class Rows;
    class RowPainter;
    class Preview;
    class UnmatchedRows;
    QWidget* makeAskPage();
    QWidget* makeCardPage();
    QWidget* makeUnmatchedPage();
    void readUnmatched();
    void showUnmatched();
    void hideUnmatched(const Unmatched& one, bool hidden);
    void showPage(int page);
    void read();
    void showCards();
    void showPicture();
    void ask(const QVector<CardToAsk>& cards);
    void copyAddresses();
    void savePicture();

    const QPointer<LogbookAccess> m_logbook;
    LogChanger* m_changer;
    QTimer m_timer;
    bool m_stale{true};
    bool m_known{false};
    quint64 m_asked{0}; // The latest reading.
    std::shared_ptr<std::atomic<bool>> m_dropped; // Set when nobody waits for it any more.
    QString m_problem;
    QVector<CardToAsk> m_cards;
    int m_needed{0}; // More countries for DXCC.
    QUuid m_chosen;
    std::optional<LogContact> m_contact; // On the card.
    CardPicture::Design m_design{CardPicture::Design::NightSky};
    QImage m_picture;

    // The list is the Core's, so it is asked for and not read from a copy.
    QVector<Unmatched> m_unmatched;
    int m_unmatchedTotal{0};
    bool m_unmatchedKnown{false};
    QString m_unmatchedProblem;
    quint64 m_unmatchedAsked{0};
    UnmatchedRows* m_unmatchedRows{nullptr};
    PanelTable* m_unmatchedTable{nullptr};
    QLabel* m_unmatchedWords{nullptr};

    QPushButton* m_askTab;
    QPushButton* m_cardTab;
    QPushButton* m_unmatchedTab;
    QPushButton* m_askAll;
    QStackedWidget* m_pages;
    QLabel* m_words{nullptr};
    QPushButton* m_copy{nullptr};
    PanelTable* m_table{nullptr};
    Rows* m_rows{nullptr};
    Preview* m_preview{nullptr};
    QPushButton* m_save{nullptr};
    QLabel* m_cardWords{nullptr};
    UndoBar* m_message;
};

} // namespace NereusSDR
