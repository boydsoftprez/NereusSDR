#pragma once
// no-port-check: NereusSDR-original content catalog and lossless meter adapter.
// Modification history (NereusSDR):
//   2026-12-05 - Button colours for container items (ButtonColours): TX
//                 Keying, VOX and Chain and Roundtable controls take the RX
//                 Filter item's five colour choices. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-30 - begin/endRuntimeChanges hold runtimeChanged for one
//                 workspace rebuild at startup. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-30 - PR 822 review fix round: RuntimeChangeBatch, a scoped
//                 guard for that pair. J.J. Boyd (KG4VCF), AI-assisted via
//                 Claude Code / Opus 5.5.
//   2026-11-06 - A type can name a new entry's free canvas size
//                 (setNewEntryCanvasSize). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (I5): withNewItemIdentity gives a
//                 copied LED or web image a guid of its own. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - ContentGroup: the heading a descriptor is listed under in
//                 the Available list; groupTitle names it. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: ContentConfigNotifier, through
//                 which a per-instance widget's own controls change its
//                 entry's config. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: a widget type declares its
//                 editable properties (ContentProperty) for the Container
//                 Settings property editor. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: widget factories take a render
//                 mode, and createPreview passes the effective context and
//                 ContentRenderMode::Preview. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-20 - Integer and Color property kinds for Frequency (Custom).
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-25 - Order property kind: the order of a TX section row's
//                 parts. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - isAvailable / unavailableReason for an entry, judged on the
//                 type its content resolves to (a BarPreset entry is the bar
//                 its flavor names). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-05 - Corrections for review findings. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include "ContainerDocument.h"
#include <QObject>
#include <QMetaType>
#include <QPointer>
#include <QHash>
#include <QSet>
#include <QJsonValue>
#include <QVector>
#include <QWidget>
#include <functional>
namespace NereusSDR {
class MeterItem;
enum class ContentRenderMode { Live, Preview, Validation };
// Workspace preview: one choice of a declared property.
struct ContentPropertyChoice {
    QString label;
    QJsonValue value;           // Null: the key is removed from the config.
    bool enabled = true;
    QString disabledReason;
};
// Workspace preview: an editable property a per-instance widget type
// declares, the counterpart of a MeterItem's editableFields() for content
// that has no MeterItem. ContentPropertyEditor builds its controls from
// these and writes the value to the entry's config under `key`; the edit
// goes to the draft like every other property. A Reading is a choice of
// reading binding and sits with the other bindings.
struct ContentProperty {
    // Order: a reorderable list. Each choice is one item: its label, and
    // as its value an object {"id": <item id>, "line": <shared line, or
    // -1>}; items on one shared line move together. The value is the array
    // of item ids, and the default (built) order is not written.
    enum class Kind { Reading, Choice, Toggle, Text, Integer, Color, Order };
    QString key, label;
    Kind kind = Kind::Choice;
    QVector<ContentPropertyChoice> choices;
    // The value shown when the config has no `key`.
    QJsonValue defaultValue;
    // When set, the value shown when the config has no `key`, from the
    // rest of the config (a default that depends on another key).
    std::function<QJsonValue(const QJsonObject& config)> effectiveDefault;
    QString placeholder;        // Text: shown while the text is empty.
    // Integer: the spin box range and the suffix after the number.
    int minimum = 0;
    int maximum = 1000000;
    QString suffix;
};
// Workspace preview: a per-instance widget whose own controls change its
// entry's config (the SIGNAL STRENGTH dial's right-click menu) gives itself
// a direct child of this class and emits configEdited with the entry's
// whole new config. ContainerContentHost commits it to the workspace
// document (ContainerArrangeController::setEntryConfig). The factory also
// sets the widget's kAppliedConfigProperty to that config: the widget
// already shows it, so the host keeps the widget instead of rebuilding it.
class ContentConfigNotifier : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static constexpr const char* kAppliedConfigProperty = "containerAppliedConfig";
signals:
    void configEdited(const QJsonObject& config);
};
// The heading a type is listed under in Container Settings' Available
// list, in the order the headings are shown.
enum class ContentGroup { ReadyMadeMeters, BuildingBlocks, Buttons, Panels, PanelSections, LongpathInstruments };
struct ContentDescriptor {
    QString typeId, title;
    bool singleton = false, available = false;
    QString unavailableReason;
    ContentGroup group = ContentGroup::ReadyMadeMeters;
};
class ContainerContentRegistry : public QObject {
    Q_OBJECT
public:
    explicit ContainerContentRegistry(QObject* parent = nullptr);
    ~ContainerContentRegistry() override;
    void attachSingleton(const QString& typeId, QWidget* liveWidget);
    QWidget* singletonView(const QString& typeId) const;
    QSize singletonCanvasMinimum(const QString& typeId) const;
    QSize singletonCanvasSizeHint(const QString& typeId) const;
    void setAvailable(const QString& typeId, bool available, const QString& reason = {});
    // Coalesce runtimeChanged() while many entries change at once (startup
    // population, Reset Default Layout): listeners rebuild content on each
    // emission, and one rebuild per change made a multi-applet window spend
    // seconds in work it repeated and threw away. The batch emits once, when
    // the last scope ends.
    void beginBatch();
    void endBatch();
    class Batch {
    public:
        explicit Batch(ContainerContentRegistry* registry) : m_registry(registry)
        {
            if (m_registry) { m_registry->beginBatch(); }
        }
        ~Batch() { if (m_registry) { m_registry->endBatch(); } }
        Batch(const Batch&) = delete;
        Batch& operator=(const Batch&) = delete;
    private:
        ContainerContentRegistry* m_registry;
    };
    bool isAvailable(const QString& typeId) const;
    QString unavailableReason(const QString& typeId) const;
    // As above, for an entry: judged on the type its content resolves to. A
    // BarPreset entry is the bar its flavor names (AdcMax: meter.adcMax).
    bool isAvailable(const ContentEntry& entry) const;
    QString unavailableReason(const ContentEntry& entry) const;
    void parkSingleton(QWidget* widget);
    void returnBorrowedView(QWidget* widget);
    void setSingletonPlacements(const QHash<QString, QString>& placements);
    bool claimSingleton(const QString& typeId, const QString& entryId);
    quint64 generation() const { return m_generation; }
    static QString appletTypeForVisibilityId(const QString& id);
    /// The Main Panel's first-launch order and first-launch shown or hidden
    /// state, shared by the first launch and Reset Default Layout.
    static void placeFirstLaunchApplet(QVector<ContentEntry>& contents, const ContentEntry& entry);
    static ContentEntry firstLaunchEntry(ContentEntry entry);
    // The heading text for a group ("Ready-made meters", ...).
    static QString groupTitle(ContentGroup group);
    QVector<ContentDescriptor> descriptors() const;
    ContentEntry makeEntry(const QString& typeId) const;
    QString validateEntry(const ContentEntry& entry) const;
    MeterItem* createMeterItem(const ContentEntry& entry, QObject* parent,
                              ContentRenderMode mode = ContentRenderMode::Live) const;
    QWidget* createPreview(const ContentEntry& entry, QWidget* parent) const;
    // As above, for an entry shown under `context`, the effective source
    // context (ContainerContentHost::effectiveContext) the live host uses.
    QWidget* createPreview(const ContentEntry& entry, QWidget* parent, const QJsonObject& context) const;
    ContentEntry captureMeterItem(const MeterItem& item, const ContentEntry& prior = {}) const;
    // A copy of `entry` for a duplicate: an LED or a web image gets a new
    // guid, so its 4-char ID is its own and gates and background chains on
    // the original keep following the original. Other entries come back
    // unchanged.
    ContentEntry withNewItemIdentity(const ContentEntry& entry) const;

    // Per-instance QWidget content (workspace preview: the Longpath
    // instruments). Unlike attachSingleton, the host creates one widget per
    // entry through the factory. The factory receives the entry with its
    // context replaced by the effective source context (container default
    // merged with the entry, see ContainerContentHost::effectiveContext),
    // and the parent the widget goes into. A factory returns nullptr when
    // it cannot build the entry; the host then shows its explanation row.
    // In ContentRenderMode::Preview the widget is inert: it registers no
    // reading consumer, follows no slice and runs no timer, and shows the
    // cached readings for its context.
    using WidgetFactory = std::function<QWidget*(const ContentEntry& entry, QWidget* parent,
                                                 ContentRenderMode mode)>;
    // `properties`: the type's editable properties (workspace preview).
    // The group comes from the typeId's prefix: "tx." and "rx." are panel
    // sections, "longpath." Longpath instruments, "sMeter." ready-made
    // meters; any other prefix keeps the descriptor's own group.
    void registerWidgetFactory(const QString& typeId, const ContentDescriptor& descriptor, WidgetFactory factory,
                               const QVector<ContentProperty>& properties = {});
    // Hold runtimeChanged until the matching end. Startup attaches every
    // applet and registers every widget factory; each change otherwise
    // rebuilds the whole workspace.
    void beginRuntimeChanges();
    void endRuntimeChanges();
    // Holds runtimeChanged for its own scope (beginRuntimeChanges, then
    // endRuntimeChanges when it goes), so no return between the two can
    // leave the registry silent. Nested batches send one signal, at the end
    // of the outermost, and none when nothing changed.
    class RuntimeChangeBatch {
    public:
        explicit RuntimeChangeBatch(ContainerContentRegistry& registry) : m_registry(registry)
        {
            m_registry.beginRuntimeChanges();
        }
        ~RuntimeChangeBatch() { m_registry.endRuntimeChanges(); }
        RuntimeChangeBatch(const RuntimeChangeBatch&) = delete;
        RuntimeChangeBatch& operator=(const RuntimeChangeBatch&) = delete;
    private:
        ContainerContentRegistry& m_registry;
    };
    // The properties a widget type declared; empty for every other type.
    QVector<ContentProperty> declaredProperties(const QString& typeId) const;
    /// Properties for a type with no widget factory (a singleton applet such
    /// as Roundtable controls), shown in its item settings like a factory
    /// type's. A factory's own list is used first.
    void declareProperties(const QString& typeId, const QVector<ContentProperty>& properties);
    /// Whether an item of this type takes ButtonColours from its config.
    void setButtonColoured(const QString& typeId);
    bool isButtonColoured(const QString& typeId) const { return m_buttonColoured.contains(typeId); }
    // A widget type whose default free canvas size isn't the usual one. The
    // settings dialog saves a rect when it adds an entry, and asks here for
    // its size. An invalid size means the usual one, as for every other type.
    void setNewEntryCanvasSize(const QString& typeId, std::function<QSize(const ContentEntry&)> size);
    QSize newEntryCanvasSize(const ContentEntry& entry) const;
    void unregisterWidgetFactory(const QString& typeId);
    bool hasWidgetFactory(const QString& typeId) const;
    QWidget* createWidget(const ContentEntry& entry, QWidget* parent,
                          ContentRenderMode mode = ContentRenderMode::Live) const;
signals:
    void runtimeChanged();
private:
    struct NativeSizes { QSize minimum, maximum, hint, editMinimum; };
    QHash<QWidget*,NativeSizes> m_nativeSizes;
    void restoreNativeConstraints(QWidget*);
    QHash<QString, QPointer<QWidget>> m_singletons;
    QHash<QWidget*, QPointer<QWidget>> m_originalParents;
    QHash<QString, QWidget*> m_attachedIdentities;
    QHash<QString, QMetaObject::Connection> m_destroyConnections;
    QHash<QString, QString> m_placements;
    QHash<QString, QString> m_unavailable;
    struct WidgetFactoryRecord { ContentDescriptor descriptor; WidgetFactory factory; QVector<ContentProperty> properties; std::function<QSize(const ContentEntry&)> newEntryCanvasSize; };
    QHash<QString, WidgetFactoryRecord> m_widgetFactories;
    QHash<QString, QVector<ContentProperty>> m_declaredProperties;
    QSet<QString> m_buttonColoured;
    QStringList m_widgetFactoryOrder;
    QWidget* m_parking = nullptr;
    quint64 m_generation = 0;
    int m_runtimeDeferral = 0;
    bool m_runtimeChangePending = false;
    void notifyRuntimeChanged();
};
} // namespace NereusSDR
Q_DECLARE_METATYPE(NereusSDR::ContentEntry)
