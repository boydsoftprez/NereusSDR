// =================================================================
// src/gui/applets/WaveNodeItemsDialog.h  (NereusSDR)
// =================================================================
// WD5Y overlay: the WaveNode items window. Add an item from a catalog of
// item types (text, text box, numeric reading, round meter, button, spacer,
// background panel) - optionally bound to one of the WaveNode (Zjjg)
// MMIO values listed with live readings - edit text / text boxes / panels,
// and delete items that are already on the WaveNode face.
//
// Modification history (NereusSDR):
//   2026-12-16 - WD5Y overlay: created for adding and deleting WaveNode face
//                 items with the item catalog and Zjjg MMIO variable list.
//                 J.J. Boyd (KG4VCF), AI-assisted via DeepSeek.
//   2026-12-19 - Add Text box item, edit selected text / text box / panel
//                 (text, font size, colours, box on/off) and double-click
//                 editing in the items list. J.J. Boyd (KG4VCF), AI-assisted
//                 via DeepSeek.
// =================================================================
#pragma once

#include "gui/containers/ContainerDocument.h"

#include <QDialog>
#include <QString>
#include <QVector>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTreeWidget;

namespace NereusSDR {

class WaveNodeApplet;

class WaveNodeItemsDialog : public QDialog {
public:
    explicit WaveNodeItemsDialog(WaveNodeApplet* applet, QWidget* parent = nullptr);

private:
    enum class Kind {
        TextRow,
        TextBox,
        Reading,
        RoundMeter,
        Button,
        Spacer,
        Background,
    };
    struct CatalogItem {
        Kind kind;
        QString title;
        QString description;
    };

    void buildUi(const QVector<CatalogItem>& catalog);
    void populateButtons();
    void populateMmio();
    void refreshCurrent(const QString& selectId = QString());
    void updateDetails();
    void onAdd();
    void onEdit();
    void onDelete();

    QString selectedVariable() const;
    ContentEntry buildEntry(Kind kind, const QString& variable, QString* error) const;

    WaveNodeApplet* m_applet{nullptr};
    QVector<CatalogItem> m_catalogItems;
    QString m_guid;

    QListWidget* m_catalog{nullptr};
    QComboBox* m_buttonChoice{nullptr};
    QLabel* m_itemNote{nullptr};
    QLabel* m_bindingNote{nullptr};
    QPushButton* m_addButton{nullptr};

    QTreeWidget* m_mmio{nullptr};
    QLabel* m_mmioStatus{nullptr};

    QListWidget* m_current{nullptr};
    QPushButton* m_editButton{nullptr};
    QPushButton* m_deleteButton{nullptr};
    QPushButton* m_closeButton{nullptr};
};

} // namespace NereusSDR
