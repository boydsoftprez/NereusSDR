// NereusSDR-original: the native HF-Auto panel.
// See HfAutoApplet.h.

#include "HfAutoApplet.h"

#include "gui/HelperApps.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterWidget.h"

#include <QContextMenuEvent>
#include <QEvent>
#include <QMenu>
#include <QShowEvent>
#include <QVBoxLayout>

namespace NereusSDR {

HfAutoApplet::HfAutoApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
    , m_registry(new ContainerContentRegistry(this))
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    // The container already places the HfAutoControls strip for this helper.
    // The applet owns only the readout face below it.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rebuild();
}

void HfAutoApplet::setFace(const QVector<ContentEntry>& contents)
{
    m_face = contents;
    rebuild();
}

void HfAutoApplet::rebuild()
{
    if (m_canvas) {
        m_layout->removeWidget(m_canvas);
        delete m_canvas;
        m_canvas = nullptr;
    }
    m_canvas = new MeterWidget(this);
    m_canvas->setObjectName(QStringLiteral("hfAutoNativeCanvas"));
    m_canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_canvas->setMinimumHeight(160);
    m_canvas->installEventFilter(this);
    // The helper face keeps its original panel colour; only the legacy
    // container reflow was removed.
    m_canvas->setBackgroundTransparent(true);
    if (!m_backgroundColour.isEmpty()) {
        m_canvas->setAutoFillBackground(true);
        m_canvas->setStyleSheet(
            QStringLiteral("background-color: %1;").arg(m_backgroundColour));
    }
    m_canvas->setLegacyEditEnabled(m_editing);
    connect(m_canvas, &MeterWidget::legacyGeometryEdited, this,
            [this](const QString& id, const QRectF& rect, const QString& record) {
        for (ContentEntry& entry : m_face) {
            if (entry.id != id) { continue; }
            entry.canvasRect = rect;
            entry.config[QStringLiteral("legacyRecord")] = record;
            emit faceChanged(m_face);
            break;
        }
    });
    m_layout->addWidget(m_canvas);

    for (const ContentEntry& entry : m_face) {
        if (!entry.visible) { continue; }
        if (MeterItem* item = m_registry->createMeterItem(entry, m_canvas)) {
            item->setProperty("containerEntryId", entry.id);
            m_canvas->addItem(item);
        }
    }

    setMinimumSize(380, 180);
    m_canvas->show();
    emit canvasChanged(m_canvas);
}

void HfAutoApplet::setBackgroundColor(const QString& colour)
{
    m_backgroundColour = colour;
    if (!m_canvas) { return; }
    if (colour.isEmpty()) {
        m_canvas->setStyleSheet(QString());
        m_canvas->setAutoFillBackground(false);
    } else {
        m_canvas->setAutoFillBackground(true);
        m_canvas->setStyleSheet(QStringLiteral("background-color: %1;").arg(colour));
    }
}

void HfAutoApplet::setItemEditEnabled(bool enabled)
{
    m_editing = enabled;
    if (m_canvas) { m_canvas->setLegacyEditEnabled(enabled); }
}

bool HfAutoApplet::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_canvas && event->type() == QEvent::ContextMenu) {
        showContextMenu(static_cast<QContextMenuEvent*>(event));
        return true;
    }
    return AppletWidget::eventFilter(watched, event);
}

void HfAutoApplet::contextMenuEvent(QContextMenuEvent* event)
{
    showContextMenu(event);
    event->accept();
}

void HfAutoApplet::showEvent(QShowEvent* event)
{
    AppletWidget::showEvent(event);
    if (m_helperStarted) { return; }
    m_helperStarted = true;
    // The MMIO helper still supplies QxG4.* and drives the tuner; its own
    // window is redundant. It starts minimized (its config/--minimized).
    QString error;
    HelperApps::instance().start(HelperApps::Helper::HfAuto, &error);
}

void HfAutoApplet::showContextMenu(QContextMenuEvent* event)
{
    if (m_canvas) { m_canvas->setLegacyEditEnabled(m_editing); }
    QMenu menu(this);
    QAction* arrange = menu.addAction(m_editing ? tr("Finish arranging")
                                                : tr("Arrange items"));
    connect(arrange, &QAction::triggered, this,
            [this] { setItemEditEnabled(!m_editing); });
    menu.exec(event->globalPos());
    event->accept();
}

} // namespace NereusSDR
