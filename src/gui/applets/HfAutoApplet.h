// NereusSDR-original: the native HF-Auto panel.
//
// Same contract as WaveNodeApplet: the imported Thetis .dat face is owned by
// this applet's own MeterWidget, with the native HF-Auto control strip above
// it. The enclosing container is an ordinary Nereus container.

#pragma once

#include "AppletWidget.h"
#include "gui/containers/ContainerDocument.h"

#include <QVector>

class QContextMenuEvent;
class QEvent;
class QShowEvent;
class QVBoxLayout;

namespace NereusSDR {

class ContainerContentRegistry;
class MeterWidget;

class HfAutoApplet : public AppletWidget {
    Q_OBJECT
public:
    explicit HfAutoApplet(RadioModel* model, QWidget* parent = nullptr);
    ~HfAutoApplet() override = default;

    QString appletId() const override { return QStringLiteral("hfauto"); }
    QString appletTitle() const override { return QStringLiteral("HF-Auto"); }
    void syncFromModel() override {}

    void setFace(const QVector<ContentEntry>& contents);
    // Keep the helper's own panel colour behind the readout face.
    void setBackgroundColor(const QString& colour);
    // Same arrange mode as the WaveNode panel.
    void setItemEditEnabled(bool enabled);
    QSize sizeHint() const override { return QSize(620, 240); }
    QSize minimumSizeHint() const override { return QSize(380, 180); }
    MeterWidget* canvas() const { return m_canvas; }

signals:
    void canvasChanged(MeterWidget* canvas);
    void faceChanged(const QVector<ContentEntry>& face);

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void rebuild();
    void showContextMenu(QContextMenuEvent* event);

    QVBoxLayout* m_layout{nullptr};
    MeterWidget* m_canvas{nullptr};
    ContainerContentRegistry* m_registry{nullptr};
    QVector<ContentEntry> m_face;
    QString m_backgroundColour;
    bool m_editing{false};
    bool m_helperStarted{false};
};

} // namespace NereusSDR
