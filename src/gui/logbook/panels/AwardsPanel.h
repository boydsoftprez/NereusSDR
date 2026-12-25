// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Awards panel of the station logbook.
#pragma once

#include "core/logbook/Awards.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QPointer>
#include <QTimer>
#include <QVector>

#include <atomic>
#include <memory>

class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace NereusSDR {

class LogbookAccess;

// What was worked and confirmed for each award, by band and mode, and what is
// still needed. Every number opens its contacts in the Log panel. The counting
// is done on the log's own thread.
class NEREUS_GUI_EXPORT AwardsPanel final : public LogbookPanel {
    Q_OBJECT
public:
    explicit AwardsPanel(LogbookAccess* logbook, QWidget* parent = nullptr);
    ~AwardsPanel() override;

    QString id() const override { return QStringLiteral("awards"); }
    QString title() const override;
    QSize usableMinimum() const override { return {320, 200}; }

    void showAward(Award award);
    void showFilter(const AwardFilter& filter);
    void showOnlyNeeded(bool on);
    Award award() const { return m_award; }
    const AwardFilter& filter() const { return m_filter; }
    // What is on screen. It follows a choice when the log has answered.
    const AwardResult& result() const { return m_result; }
    // The keys on the wall, in its order.
    QStringList shownEntries() const;
    // As a click on one of them.
    void openEntry(const QString& key);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    class Card;
    class BandLine;
    class Wall;

    void arrange();
    void read();      // The award that is chosen.
    void readCards(); // All of them, for the cards.
    void readAgain();
    void showResult();
    void showCards();
    void fillBands();
    void openContacts(const QStringList& entries, bool confirmed, const AwardFilter& filter);
    void openIndex(int row);
    QString whereInWords() const; // " on 20m, CW", or nothing.

    const QPointer<LogbookAccess> m_logbook;
    Award m_award{Award::Dxcc};
    AwardFilter m_filter;
    bool m_onlyNeeded{false};
    AwardResult m_result;
    QVector<AwardResult> m_all; // One for each award, without a filter.
    int m_asked{0};
    int m_cardsAsked{0};
    std::shared_ptr<std::atomic<bool>> m_cardsDropped; // Set when nobody waits for it any more.
    bool m_stale{true}; // Read again when it is next on screen.
    QTimer m_changedTimer;
    QStringList m_bands;

    QScrollArea* m_cardArea;
    QVector<Card*> m_cards;
    QLabel* m_heading;
    QComboBox* m_awardChoice; // In place of the cards where there is little room.
    QComboBox* m_bandChoice;
    QComboBox* m_modeChoice;
    QPushButton* m_neededButton;
    QPushButton* m_worked;
    QPushButton* m_confirmed;
    QLabel* m_note;
    QWidget* m_bandBox;
    QGridLayout* m_bandGrid;
    QVector<BandLine*> m_bandLines;
    Wall* m_wall;
    QLabel* m_message;
};

} // namespace NereusSDR
