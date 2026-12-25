// =================================================================
// src/gui/setup/ActionSearchCombo.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.
//
// A combo box whose list opens with a search field over it, for the long
// action lists of the MIDI, knobs and front panel pages. Everything else is
// a QComboBox: items, data, disabled items and activated(int).
//
// Modification history (NereusSDR):
//   2026-12-23 - Created. Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                Code.
// =================================================================
#pragma once

#include "gui/NereusGuiExport.h"

#include <QComboBox>
#include <QPointer>
#include <QString>

class QFrame;
class QLineEdit;
class QListWidget;

namespace NereusSDR {

class NEREUS_GUI_EXPORT ActionSearchCombo : public QComboBox {
    Q_OBJECT

public:
    explicit ActionSearchCombo(QWidget* parent = nullptr);

    void showPopup() override;
    void hidePopup() override;

    // Whether every word of `query` is in the item's group and name, in any
    // order, spaces and case aside ("80m" finds "Band 80 m").
    static bool matches(const QString& query, const QString& group, const QString& name);

    QLineEdit* searchFieldForTest() const { return m_search; }
    QListWidget* listForTest() const { return m_list; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildPopup();
    void filter(const QString& query);
    void choose(int index);

    QPointer<QFrame> m_popup;
    QLineEdit* m_search{nullptr};
    QListWidget* m_list{nullptr};
};

} // namespace NereusSDR
