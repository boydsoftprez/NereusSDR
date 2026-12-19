//   2026-12-16 - WD5Y overlay: add / delete WaveNode face items. faceEntries,
//                 addFaceEntry and removeFaceEntry let the WaveNode items
//                 window add catalog items (text row, reading, round meter,
//                 button, spacer, background panel) bound to Zjjg MMIO values
//                 and delete existing items; the face stores readoutsDismissed
//                 so a deleted readout is not re-added on rebuild. J.J. Boyd
//                 (KG4VCF), AI-assisted via DeepSeek.
//   2026-12-15 - WD5Y overlay: Arrange item cleanup and names in the Select
//                 item menu; the face text rows opt into per-item fit.
//                 J.J. Boyd (KG4VCF), AI-assisted via DeepSeek.
// NereusSDR-original: the native WaveNode panel.
//
// The WaveNode face used to be an imported Thetis .dat canvas inside a helper
// container. That canvas reflowed its items whenever the container was
// rebuilt, which moved the meters and overlapped the readouts. This applet
// owns the same face in one native MeterWidget: the item rects are fixed and
// only the two meter items change between the Classic cross-needle face and
// the Modern round dial. The surrounding container is an ordinary Nereus
// container, so docking, resizing, right-click menus and settings behave like
// every other pallet.

#pragma once

#include "AppletWidget.h"
#include "gui/containers/ContainerDocument.h"

#include <QVector>

class QContextMenuEvent;
class QEvent;
class QVBoxLayout;

namespace NereusSDR {

class ContainerContentRegistry;
class MeterWidget;

class WaveNodeApplet : public AppletWidget {
    Q_OBJECT
public:
    explicit WaveNodeApplet(RadioModel* model, QWidget* parent = nullptr);
    ~WaveNodeApplet() override = default;

    QString appletId() const override { return QStringLiteral("wavenode"); }
    QString appletTitle() const override { return QStringLiteral("WaveNode"); }
    void syncFromModel() override {}

    // The face layout captured from the helper container (positions, faces,
    // bindings). Rebuilding starts from this copy, so style/unit changes
    // never accumulate or move an item.
    void setFace(const QVector<ContentEntry>& contents);

    void setPanelStyle(const QString& style);
    void setTempUnit(const QString& unit);
    // Mirrors the container's "Lock items" switch: off lets the face items be
    // dragged, exactly like a legacy container's canvas.
    void setItemEditEnabled(bool enabled);
    QString panelStyle() const { return m_style; }
    QString tempUnit() const { return m_unit; }

    // WD5Y overlay: the items on the WaveNode face, and adding / deleting
    // them from the items window. The face entries keep the operator's
    // placement in the workspace (faceChanged).
    QVector<ContentEntry> faceEntries() const;
    bool addFaceEntry(ContentEntry entry);
    bool removeFaceEntry(const QString& id);
    // WD5Y overlay: replace one face item (after editing its text/box) and
    // open the text/box editor for an existing text, text box or panel item.
    bool updateFaceEntry(const ContentEntry& entry);
    bool editFaceEntryText(const QString& id, QWidget* parent = nullptr);
    void showItemsDialog(QWidget* anchor = nullptr);
    bool isEditing() const { return m_editing; }

    // Both faces use the same presentation size, so switching meters never
    // changes the container/window size.
    QSize sizeHint() const override { return QSize(900, 320); }
    QSize minimumSizeHint() const override { return QSize(560, 240); }

    MeterWidget* canvas() const { return m_canvas; }

signals:
    // A rebuilt canvas needs the meter poller, exactly like a container's
    // legacy canvas does.
    void canvasChanged(MeterWidget* canvas);
    // An arranged item changed its saved geometry; the container stores the
    // new face so a restart keeps the operator's placement.
    void faceChanged(const QVector<ContentEntry>& face);

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuild();
    void ensureReadoutItems();
    void showContextMenu(QContextMenuEvent* event);
    bool editTextEntry(ContentEntry& entry, QWidget* parent = nullptr);
    // WD5Y overlay: hidden preference entry inside the face (no drawing item).
    static bool isFacePrefsEntry(const ContentEntry& entry);
    bool readoutsDismissed() const;
    void markReadoutsDismissed();

    QVBoxLayout* m_layout{nullptr};
    MeterWidget* m_canvas{nullptr};
    ContainerContentRegistry* m_registry{nullptr};
    QVector<ContentEntry> m_face;
    QString m_style;
    QString m_unit;
    bool m_editing{false};
};

} // namespace NereusSDR
