#pragma once

// =================================================================
// src/gui/containers/ContainerSettingsDialog.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-15 - WD5Y overlay: m_anchorWidthCheck, the width anchor for a
//                 container in a Top or Bottom strip (the same switch as the
//                 container menu). J.J. Boyd (KG4VCF), AI-assisted via
//                 DeepSeek.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 - PR 677 review fix wave (I1, I2, settings M7): paste keeps
//                 what Thetis keeps and the target's reading and layer;
//                 the clipboard carries picked colours, fade and update
//                 interval. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - selectDraftWebImage: Show next in the live editor searches
//                 every draft container. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - canPasteSettings, pasteItemSettings and pasteTypeId:
//                 copied settings paste between compatible bar meters
//                 (Thetis setup.cs canPasteSettings). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - m_noControlsCheck. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-02 — Effective contextual draft properties and portable settings by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Draft-only edits and inert cached previews by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-10-26 - applyDraftFromButton(): OK and Apply say why in a
//                 message box when a new or duplicated container in the
//                 draft cannot be saved. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include <QDialog>
#include <optional>
#include <QPair>
#include <QUuid>
#include <QVector>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <memory>
#include "ContainerDocument.h"

class QListWidget;
class QStackedWidget;
class QSplitter;
class QFormLayout;
class QVBoxLayout;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QCheckBox;
class QLineEdit;
class QPushButton;
class QLabel;

namespace NereusSDR {

class ContainerWidget;
class ContainerManager;
class MeterWidget;
class MeterItem;
class BarItem;
class NeedleItem;
class TextItem;
class ScaleItem;
class SolidColourItem;
class LEDItem;
class ContainerEditSession;
class ContainerPreviewWidget;
class ContentPropertyEditor;

class ContainerSettingsDialog : public QDialog {
    Q_OBJECT

public:
    // When a ContainerManager is supplied, the dialog shows a
    // container-switch dropdown at the top listing every container
    // via manager->allContainers(). Passing nullptr preserves the
    // legacy single-container behavior for callers that have not
    // been updated yet.
    explicit ContainerSettingsDialog(ContainerWidget* container,
                                     QWidget* parent = nullptr,
                                     ContainerManager* manager = nullptr);
    ~ContainerSettingsDialog() override;
    ContainerEditSession* editSession() const { return m_editSession.get(); }
    CommitResult applyDraft();
    void fitOnFirstApply(const QString& id) { m_newCanvasPanelId = id; }
    void selectDraftContainer(const QString& id);
    // Show next: selects the draft web image whose 4-char ID is fourChar,
    // in the current container first, then in any other. False if none.
    bool selectDraftWebImage(const QString& fourChar);
    bool selectDraftEntry(const QString& entryId);
    void refreshDraftView();
    void reject() override;
    bool importPortableContainer(const QByteArray& bytes);
    bool importPortableEntries(const QString& text);
    QByteArray exportPortableContainer();
    QString exportPortableEntries();
    static QWidget* buildTypeSpecificEditor(MeterItem* item, QWidget* parent);

    // Compute the next y-position for an item being appended to a
    // vertically-stacked layout. Items spanning more than 70% of the
    // container vertically are treated as background / overlay-style
    // items (ANANMM's full-container needles, ImageItem backgrounds,
    // etc.) and excluded from the stack calculation — otherwise an
    // ANANMM container would clamp every newly-added item to y=0.9
    // and pile them on top of each other. Public + static so the
    // tst_container_persistence suite can exercise it without
    // instantiating the dialog.
    static float nextStackYPos(const QVector<MeterItem*>& items);

    // Copy / Paste settings. Settings paste onto an item of the same type,
    // or between the bar meters that share one settings record (every bar
    // flavor except the custom bar); every other type pastes only onto
    // its own type.
    static bool canPasteSettings(const QString& fromTypeId, const QString& toTypeId);
    // Pastes settings copied (serialize()) from an item of fromTypeId onto
    // target. The target keeps its reading, layer and units, and what
    // Thetis keeps per type (a button grid's buttons, a bar's sub marker
    // when the source has none); a paste between two bar types also keeps
    // its title and scale. The target's picked colours become
    // copiedUserColours (the source's MeterItem::userColourFields()).
    // Returns false, leaving the target unchanged, when the types are not
    // compatible.
    static bool pasteItemSettings(const QString& copiedSerialized, const QString& fromTypeId, MeterItem& target,
                                  const QStringList& copiedUserColours = {});
    // The type a copy or paste names: the bar and composite faces' typeId,
    // otherwise the serialized record's type tag.
    static QString pasteTypeId(const MeterItem& item);

private slots:
    void onItemSelectionChanged();
    void onAddItem();
    void onRemoveItem();
    void onMoveItemUp();
    void onMoveItemDown();
    void onLoadPreset();
    void onExport();
    void onImport();

private:
    void buildLayout();
    // Thetis 3-column layout: Available | In-use | Properties.
    void buildAvailablePanel(QWidget* parent);   // left
    void buildInUsePanel(QWidget* parent);       // center
    void buildPropertiesPanel(QWidget* parent);  // right
    void buildContainerPropertiesSection(QVBoxLayout* parentLayout);
    void buildButtonBar();

    // Populate the Available list with every item type the user can
    // insert into the in-use list. Commit 15 will categorize these
    // into RX / TX / Special sections.
    void populateAvailableList();
    void onAddFromAvailable();   // "Add >" button click

    static MeterItem* createItemFromSerialized(const QString& data);
    void refreshItemList();
    static QString typeTagDisplayName(const QString& tag);

    void addNewItem(const QString& typeTag, bool styleOverlay = false, bool textBox = false);
    static MeterItem* createDefaultItem(const QString& typeTag);
    void loadPresetByName(const QString& name);
    // Phase E — Thetis-parity "Add to Container" stacking flow.
    // Called from onAddFromAvailable for PRESET_* list entries.
    // Builds the named bar row preset and rescales its 0..1 items
    // into the next stack slot so rows pile up vertically instead
    // of overlapping.
    void appendPresetRow(const QString& presetName);

    void populateItemList();
    void updatePreview();
    void applyToContainer();
    // OK and Apply with a draft: applyDraft(), and when that is refused and
    // the draft adds a container (New, Duplicate), a message box says why.
    CommitResult applyDraftFromButton();

    // Find the MeterWidget inside the container's content hierarchy.
    // Handles both direct MeterWidget content and MeterWidget nested
    // inside AppletPanelWidget as a header widget.
    MeterWidget* findMeterWidget() const;

    // Phase 3G-6 block 4 dispatch — instantiates the per-item
    // BaseItemEditor subclass for the selected item's type tag.


    QPointer<ContainerWidget> m_container;
    QPointer<ContainerManager> m_manager;
    QString m_newCanvasPanelId;
    std::unique_ptr<ContainerEditSession> m_editSession;
    ContainerPreviewWidget* m_preview=nullptr;
    QLabel* m_transactionStatus=nullptr;
    QLabel* m_draftStatus=nullptr;
    // Persistent move instructions for the WaveNode/HF-Auto helper containers;
    // shown when the selected container is helper-linked or free-canvas.
    QLabel* m_moveNote=nullptr;
    void updateDraftStatus();
    QString m_selectedId;
    ContentPropertyEditor* m_contentEditor=nullptr;
    QComboBox* m_meterFaceCombo=nullptr;
    QComboBox *m_headerCombo=nullptr, *m_layoutCombo=nullptr, *m_placementCombo=nullptr, *m_anchorCombo=nullptr;
    QComboBox* m_waveNodeMeters=nullptr;
    QPushButton* m_waveNodeSwrTest=nullptr;
    QLabel* m_waveNodeSwrTestStatus=nullptr;
    QCheckBox* m_waveNodeExciterTxProtect=nullptr;
    QCheckBox* m_waveNodeExciterTuneBypass=nullptr;
    void refreshWaveNodeSwrTest();
    QComboBox *m_groupCombo=nullptr, *m_groupParentCombo=nullptr;
    QComboBox *m_edgeCombo=nullptr;
    QCheckBox *m_allowAmpViewCheck=nullptr;
    QCheckBox *m_groupFillCheck=nullptr;
    // Set by "Restore legacy canvas": forces that layout in the next apply,
    // because UI changes are re-read and could otherwise overwrite it.
    std::optional<ContentLayout> m_layoutOverride;
    bool insertImported(const DocumentResult& result, bool replaceContainer);
    bool m_loadingDraft=false;
    void saveCurrentDraft();
    void loadCurrentDraft();
    void refreshDraftDropdown();
    QVector<MeterItem*> m_workingItems;

    // Snapshot/revert (commit 14). Captured on dialog open and on
    // every container-switch via dropdown. Cancel restores the
    // currently-selected container to its snapshot; OK / Close /
    // Apply discards the snapshot and the in-progress edits stick.
    QString m_containerSnapshot;
    QString m_itemsSnapshot;
    // Phase 3G-7: MMIO bindings are not part of the text snapshot (block 5
    // kept them in-memory only). Capture them in parallel by item index so
    // Cancel restores them when revertFromSnapshot reloads from text.
    QVector<QPair<QUuid, QString>> m_mmioSnapshot;
    bool    m_snapshotTaken{false};

    void takeSnapshot();
    void revertFromSnapshot();

    // Block 7 commit 2: container-switch handler. Auto-commits the
    // current container's edits, then re-binds the dialog to the
    // new container, repopulates the in-use list, and takes a
    // fresh snapshot.
    void onContainerDropdownChanged(int index);

    // Block 7 commit 2: in-memory copy/paste clipboard, keyed by
    // pasteTypeId. Paste is only enabled when canPasteSettings allows
    // the clipboard type onto the currently-selected item's type —
    // Thetis behavior.
    QString m_clipboardSerialized;
    QString m_clipboardTypeTag;
    // Kept beside the record (the entry context holds them): the source's
    // picked colours, its fade when set, and its update interval.
    QStringList m_clipboardUserColours;
    bool m_clipboardHasFade{false};
    bool m_clipboardFadeRx{false};
    bool m_clipboardFadeTx{false};
    int m_clipboardUpdateIntervalMs{0};
    void copyClipboardExtras(const MeterItem& item);
    void pasteClipboardExtras(MeterItem& item) const;
    void onCopyItemSettings();
    void onPasteItemSettings();
    void updateCopyPasteButtonState();
    // Workspace draft: the selected object (false when none) and, when it
    // is a meter item, a copy of it built from its record.
    bool selectedDraftEntry(ContentEntry& entry) const;
    std::unique_ptr<MeterItem> draftMeterItem(const ContentEntry& entry) const;
    QPushButton* m_btnCopySettings{nullptr};
    QPushButton* m_btnPasteSettings{nullptr};

    // Container-switch dropdown (block 3 commit 13). Read-only until
    // commit 14 wires auto-commit + snapshot on switch.
    QComboBox* m_containerDropdown{nullptr};

    QSplitter* m_splitter{nullptr};

    // Thetis 3-column layout
    // Left panel: Available item types (catalog).
    QListWidget* m_availableList{nullptr};
    QPushButton* m_btnAddFromAvailable{nullptr};

    // Center panel: In-use items in the container (the old m_itemList).
    QListWidget* m_itemList{nullptr};
    QPushButton* m_btnAdd{nullptr};       // kept for legacy popup Add path
    QPushButton* m_btnRemove{nullptr};
    QPushButton* m_btnMoveUp{nullptr};
    QPushButton* m_btnMoveDown{nullptr};

    // Right panel: properties stack
    QStackedWidget* m_propertyStack{nullptr};
    QWidget* m_emptyPage{nullptr};

    // Currently-installed BaseItemEditor wrapper (a QScrollArea
    // containing the per-item editor). Replaced on every selection
    // change in onItemSelectionChanged.
    QWidget* m_currentTypeEditor{nullptr};

    // Phase 3G-6 block 3 commit 11: m_previewWidget deleted. The Thetis
    // 3-column rewrite lands a Properties column in its place.

    // Container properties
    QLineEdit* m_titleEdit{nullptr};
    QPushButton* m_bgColorBtn{nullptr};
    QCheckBox* m_borderCheck{nullptr};
    QPushButton* m_borderColorBtn{nullptr};   // draftColor: "" is the default
    void showBorderColour(const QString& name);
    QComboBox* m_rxSourceCombo{nullptr};
    QCheckBox* m_showOnRxCheck{nullptr};
    QCheckBox* m_showOnTxCheck{nullptr};
    // Phase 3G-6 block 3 commit 17: additional container-level
    // controls for full Thetis parity on the property bar.
    QCheckBox*   m_lockCheck{nullptr};
    QCheckBox*   m_lockItemsCheck{nullptr};
    // Minimum size is set from the pallet's current size, on the axis its
    // orientation guards: a vertical pallet keeps a minimum WIDTH, a
    // horizontal pallet a minimum HEIGHT. Reset clears it and lets the
    // pallet go free so a new minimum can be chosen.
    QLabel*      m_minAxisLabel{nullptr};
    QLabel*      m_minValueLabel{nullptr};
    bool         m_minAxisHorizontal{true};
    QCheckBox*   m_hideTitleCheck{nullptr};   // inverse of titleBarVisible
    QCheckBox*   m_minimisesCheck{nullptr};
    QCheckBox* m_fitDock = nullptr;
    QCheckBox* m_tabbedApplets = nullptr;
    QCheckBox*   m_autoHeightCheck{nullptr};
    QCheckBox*   m_fillHeightCheck{nullptr};
    // WD5Y overlay: the width anchor for a Top/Bottom strip pallet.
    QCheckBox*   m_anchorWidthCheck{nullptr};
    QCheckBox*   m_hidesWhenRxNotUsedCheck{nullptr};
    QCheckBox*   m_noControlsCheck{nullptr};
    QCheckBox*   m_highlightCheck{nullptr};
    QPushButton* m_btnDuplicate{nullptr};
    QPushButton* m_btnDelete{nullptr};

    // Bottom buttons
    QPushButton* m_btnPreset{nullptr};
    QPushButton* m_btnImport{nullptr};
    QPushButton* m_btnExport{nullptr};
    // Phase 3G-6 block 3 commits 18+19: footer additions.
    QPushButton* m_btnSave{nullptr};     // serialize container+items to file
    QPushButton* m_btnLoad{nullptr};     // deserialize container+items from file
    QPushButton* m_btnMmio{nullptr};     // opens the Meter Data Sources (MMIO) window (block 5)
    QPushButton* m_btnOk{nullptr};
    QPushButton* m_btnCancel{nullptr};
    QPushButton* m_btnApply{nullptr};

    void onSaveToFile();
    void onLoadFromFile();
    void onOpenMmioDialog();
};

} // namespace NereusSDR
