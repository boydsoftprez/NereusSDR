// =================================================================
// src/gui/plugins/PluginWindows.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The open plugin windows, one per
// slice at most: opens a slice's plugin window, and closes it when the
// operator closes it, when the slice's plugin is about to change (the view
// is detached while the plugin is alive), or when the plugin changed
// underneath (a rebuilt channel: the plugin detached its own view as it
// went). Saves the plugin's state when its window closes.
//
// Plan Task 10. Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 10). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include <QObject>
#include <QPointer>

#include <map>
#include <memory>

namespace NereusSDR {

class AudioPlugin;
class PluginEditorWindow;
class RadioModel;
class SliceModel;

class PluginWindows : public QObject {
    Q_OBJECT

public:
    explicit PluginWindows(RadioModel* model, QObject* parent = nullptr);
    ~PluginWindows() override;

    // The windows for a model, made on first use, owned by the model.
    static PluginWindows* forModel(RadioModel* model);

    // Why the slice's plugin window cannot open, or empty.
    QString cannotOpenReason(const SliceModel* slice) const;
    // Opens (or raises) the slice's plugin window. False when it cannot.
    bool open(SliceModel* slice);
    void close(SliceModel* slice);
    bool isOpen(const SliceModel* slice) const;

private:
    struct Open {
        QPointer<SliceModel> slice;
        AudioPlugin* plugin{nullptr};   // valid until pluginAboutToChange
        std::unique_ptr<PluginEditorWindow> window;
    };

    void closeEntry(const SliceModel* slice, bool pluginAlive);

    QPointer<RadioModel> m_model;
    std::map<const SliceModel*, Open> m_open;
};

} // namespace NereusSDR
