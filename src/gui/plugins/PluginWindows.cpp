// =================================================================
// src/gui/plugins/PluginWindows.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginWindows.h.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 10). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginWindows.h"

#include "core/plugins/AudioPlugin.h"
#include "gui/plugins/PluginEditorWindow.h"
#include "models/RadioModel.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

#include <QCoreApplication>
#include <QTimer>

namespace NereusSDR {

PluginWindows::PluginWindows(RadioModel* model, QObject* parent)
    : QObject(parent), m_model(model)
{
    if (model == nullptr || model->rxPlugins() == nullptr) {
        return;
    }
    RxPluginController* plugins = model->rxPlugins();
    connect(plugins, &RxPluginController::pluginAboutToChange, this,
            [this](SliceModel* slice) { closeEntry(slice, true); });
    connect(plugins, &RxPluginController::pluginChanged, this,
            [this](SliceModel* slice) { closeEntry(slice, false); });
    // Close every window while every plugin is still alive: at teardown
    // the controller and this object are siblings under the model, in no
    // promised order.
    if (QCoreApplication::instance() != nullptr) {
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() {
            while (!m_open.empty()) {
                closeEntry(m_open.begin()->first, true);
            }
        });
    }
}

PluginWindows::~PluginWindows()
{
    while (!m_open.empty()) {
        closeEntry(m_open.begin()->first, true);
    }
}

PluginWindows* PluginWindows::forModel(RadioModel* model)
{
    if (model == nullptr) {
        return nullptr;
    }
    if (auto* existing = model->findChild<PluginWindows*>(QString(), Qt::FindDirectChildrenOnly)) {
        return existing;
    }
    return new PluginWindows(model, model);   // Qt parent: the model
}

QString PluginWindows::cannotOpenReason(const SliceModel* slice) const
{
    if (!m_model || m_model->rxPlugins() == nullptr) {
        return tr("No plugin is loaded.");
    }
    const QString reason = m_model->rxPlugins()->cannotRunReason();
    if (!reason.isEmpty()) {
        return reason;
    }
    AudioPlugin* plugin = m_model->rxPlugins()->plugin(slice);
    if (plugin == nullptr) {
        return tr("No plugin is loaded.");
    }
    const QString platform = PluginEditorWindow::unavailableReason();
    if (!platform.isEmpty()) {
        return platform;
    }
    if (!plugin->hasEditor()) {
        return tr("This plugin has no window of its own; its controls are here.");
    }
    return {};
}

bool PluginWindows::isOpen(const SliceModel* slice) const
{
    return m_open.count(slice) != 0;
}

bool PluginWindows::open(SliceModel* slice)
{
    if (slice == nullptr) {
        return false;
    }
    if (auto it = m_open.find(slice); it != m_open.end()) {
        it->second.window->raise();
        return true;
    }
    if (!cannotOpenReason(slice).isEmpty()) {
        return false;
    }
    AudioPlugin* plugin = m_model->rxPlugins()->plugin(slice);
    const QString title = tr("Slice %1: %2")
                              .arg(QChar(QLatin1Char('A').unicode() + slice->sliceIndex()))
                              .arg(plugin->descriptor().name);
    // Closing comes back through the event loop, so the window is not
    // destroyed inside its own close handling.
    QPointer<SliceModel> guard(slice);
    auto window = PluginEditorWindow::create(title, plugin->editorSize(), [this, guard]() {
        QTimer::singleShot(0, this, [this, guard]() {
            if (guard) { close(guard.data()); }
        });
    });
    if (!window) {
        return false;
    }
    PluginEditorWindow* raw = window.get();
    if (!plugin->attachEditor(raw->nativeParent(),
                              [raw](QSize size) { raw->resizeContent(size); })) {
        return false;
    }
    const QSize size = plugin->editorSize();
    if (size.isValid() && !size.isEmpty()) {
        raw->resizeContent(size);
    }
    raw->show();
    Open entry;
    entry.slice = slice;
    entry.plugin = plugin;
    entry.window = std::move(window);
    m_open.emplace(slice, std::move(entry));
    connect(slice, &QObject::destroyed, this, [this, slice]() { closeEntry(slice, false); });
    return true;
}

void PluginWindows::close(SliceModel* slice)
{
    closeEntry(slice, true);
    if (m_model && m_model->rxPlugins() != nullptr && slice != nullptr) {
        m_model->rxPlugins()->captureState(slice);
    }
}

void PluginWindows::closeEntry(const SliceModel* slice, bool pluginAlive)
{
    auto it = m_open.find(slice);
    if (it == m_open.end()) {
        return;
    }
    if (pluginAlive && it->second.plugin != nullptr && m_model && m_model->rxPlugins() != nullptr
        && m_model->rxPlugins()->plugin(slice) == it->second.plugin) {
        it->second.plugin->detachEditor();
    }
    m_open.erase(it);   // destroys the window
}

} // namespace NereusSDR
