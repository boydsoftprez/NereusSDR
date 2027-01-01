// no-port-check: NereusSDR-original content catalog and lossless meter adapter.
// Modification history (NereusSDR):
//   2026-12-28 - The logbook's panels start off (firstLaunchEntry).
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - "Text" and "Text box", two ready-made text overlays; the
//                 reading item is now listed as "Text readout". Idea by Joe
//                 Torrey (WD5Y). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-05 - Button colours for container items (ButtonColours): TX
//                 Keying, VOX and Chain and Roundtable controls take the RX
//                 Filter item's five colour choices. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-05 - Container zoom: a Place Free container's applets zoom
//                 with it (WidgetZoom), set by the Arrange corner grip and
//                 saved per container (config "zoom"). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-30 - The QRZ lookup applet (applet:qrz), hidden until a lookup
//                 or the panels list asks for it. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-25 - The Roundtable controls applet (applet:roundtable_controls),
//                 placed under Roundtable. Brian Sutton (W4KZO), AI-assisted
//                 via xAI Grok.
//   2026-11-30 - Every runtimeChanged goes through notifyRuntimeChanged,
//                 which begin/endRuntimeChanges hold for one signal at the
//                 end of a batch. Brian Sutton (W4KZO), AI-assisted via xAI
//                 Grok.
//   2026-11-30 - PR 822 review fix round: covered by a test of nested
//                 batches (tst_container_content_host). J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code / Opus 5.5.
//   2026-11-06 - A factory widget can report its own free canvas hint and
//                 minimum, and a type can name a new entry's rect size
//                 (setNewEntryCanvasSize). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-01 - Original PureSignal-style bar proposal by Brian Sutton
//                 (PR #731). Adapted as an existing bar face option on
//                 2026-11-03 by J.J. Boyd (KG4VCF), with OpenAI Codex.
//   2026-10-26 - PR 677 review fix wave (I6): the colours an item's user
//                 picked are saved under the userColours context key, only
//                 when there is one.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - PR 677 review fix wave (I5): a composite's properties
//                 are its savedConfiguration (a Signal history face keeps
//                 trace 2 under trace2Channel). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - A BarPreset entry is judged on the bar its flavor names:
//                 a stored ADC maximum bar (BarPreset, flavor AdcMax) is
//                 unavailable with its reason and is never built live. One
//                 flavor-to-type helper (BarPresetItem::typeIdForFlavor).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - meter.adcMax stays available here (its bar veils itself
//                 with its reason), so the entry check builds a stored ADC
//                 maximum bar as that veiled bar; the check still holds for
//                 any bar type marked unavailable. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (I5, I9): withNewItemIdentity; a new
//                 frequency instrument's second line is the transmit slice
//                 ("tx"). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Picker names: every type's title is in plain words (bar
//                 titles from a readable-name map, full maker and model
//                 names for the amp, tuner and RF2K-S panels, applet titles
//                 as their windows read) and each descriptor names its
//                 heading (ContentGroup); widget types take theirs from the
//                 typeId prefix. No typeId changed. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - createMeterItem: an LED made in Preview or Validation mode
//                 never publishes its result for a text overlay's LED gate.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - createMeterItem: an LED made in Preview or Validation mode
//                 never asks to stop transmitting (No TX). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Power bar, Reverse power bar and SWR bar descriptors
//                 (meter.pwr, meter.reversePwr, meter.swr). meter.adcMax is
//                 created like its siblings, so a container shows its bar's
//                 unavailable veil and one reason. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - createMeterItem: a rotator made in Preview or Validation
//                 mode never turns or stops the rotor, even if a rotor is
//                 attached to it later. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Context key mmioVariables: an array of {guid, variable}
//                 for data source variables 2 and up (index 0 stays in
//                 mmioGuid / mmioVariable); absent means none and is not
//                 written. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Fade on RX / TX: fadeOnRx / fadeOnTx read from and
//                 written to the entry context (written only when set).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - createMeterItem: a data out item made in Preview or
//                 Validation mode never sends (no timer, no outbound
//                 message); previews never act. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - A control.* shortcut shows its one button by Thetis button
//                 number. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-25 - Per-item update interval: context key updateIntervalMs,
//                 read on create, written on capture when non-zero, and set
//                 from the item's new-item default by makeEntry (not for bar
//                 presets, composites or waveform faces). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - makeEntry applies MeterItem::applyNewItemDefaults() to new
//                 items. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-15 - The Recordings applet (applet:recordings), placed hidden,
//                 recording plan Task 7. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-16 - The Voice keyer applet (applet:voice_keyer), placed hidden,
//                 recording plan Task 12. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-24 - The Roundtable applet (applet:roundtable), Roundtable plan
//                 Task 13, by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - CW transmit, the CWX applet (applet:cwx). J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-10-22 - Nereus band buttons (NEREUSBAND), the applet-styled band grid.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-09 - Workspace preview only: a preview tile has no background of
//                 its own, so the container's background shows through it as
//                 it does around the applet in the window. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: a widget factory registers its
//                 declared properties (declaredProperties). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: createPreview passes the effective
//                 context and the Preview render mode to widget factories.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - The Rotor applet (applet:rotor), rotor control plan Task 6, by
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-07 - Per-instance QWidget factories for the workspace preview
//                 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-03 — Canonical independent control creation shortcuts by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Plain preview and unavailable explanations by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-04 - SSB Mod Monitor added. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-05 - Corrections for review findings. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include "gui/containers/ButtonColours.h"
#include "gui/containers/WidgetZoom.h"
#include "ContainerContentRegistry.h"
#include "ContentFade.h"
#include "gui/instruments/LongpathContent.h"
#include "gui/meters/WaveformMeterItem.h"
#include "ContainerControlCatalog.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/ItemColourLook.h"
#include "core/UnbuiltFeatureList.h"
#include "gui/styles/WorkspacePreview.h"
#include <QUuid>
#include <QJsonArray>
#include <QJsonDocument>
#include "gui/meters/presets/BarPresetItem.h"
#include "gui/meters/presets/PowerSwrPresetItem.h"
#include "gui/meters/presets/AnanMultiMeterItem.h"
#include "gui/meters/presets/CrossNeedleItem.h"
#include "gui/meters/presets/MagicEyePresetItem.h"
#include "gui/meters/presets/SignalTextPresetItem.h"
#include "gui/meters/presets/HistoryGraphPresetItem.h"
#include "gui/meters/presets/VfoDisplayPresetItem.h"
#include "gui/meters/presets/ClockPresetItem.h"
#include "gui/meters/presets/ContestPresetItem.h"
#include "gui/meters/presets/SMeterPresetItem.h"
#include <memory>
#include <QLabel>
#include <QVBoxLayout>
#include "gui/meters/MeterWidget.h"
#include <cmath>
#include "gui/meters/SpacerItem.h"
#include "gui/meters/FadeCoverItem.h"
#include "gui/meters/LEDItem.h"
#include "gui/meters/HistoryGraphItem.h"
#include "gui/meters/MagicEyeItem.h"
#include "gui/meters/NeedleScalePwrItem.h"
#include "gui/meters/SignalTextItem.h"
#include "gui/meters/DialItem.h"
#include "gui/meters/TextOverlayItem.h"
#include "gui/meters/WebImageItem.h"
#include "gui/meters/FilterDisplayItem.h"
#include "gui/meters/RotatorItem.h"
#include "gui/meters/BandButtonItem.h"
#include "gui/meters/NereusBandButtonItem.h"
#include "gui/meters/ModeButtonItem.h"
#include "gui/meters/FilterButtonItem.h"
#include "gui/meters/AntennaButtonItem.h"
#include "gui/meters/TuneStepButtonItem.h"
#include "gui/meters/OtherButtonItem.h"
#include "gui/meters/VoiceRecordPlayItem.h"
#include "gui/meters/VfoDisplayItem.h"
#include "gui/meters/ClockItem.h"
#include "gui/meters/ClickBoxItem.h"
#include "gui/meters/DataOutItem.h"
namespace NereusSDR {
namespace {
std::unique_ptr<MeterItem> allocate(const QString& type) {
    if(type=="meter.radeMicWaveform") { return std::make_unique<WaveformMeterItem>(); }
    if(type=="meter.radeSpeechWaveform") { return std::make_unique<WaveformMeterItem>(WaveformMeterItem::Source::DecodedSpeech); }
    if(type=="meter.powerSwr" || type=="PowerSwrPreset") { return std::make_unique<PowerSwrPresetItem>(); }
    if(type=="meter.ananMulti" || type=="AnanMM") { return std::make_unique<AnanMultiMeterItem>(); }
    if(type=="meter.crossNeedle" || type=="CrossNeedle") { return std::make_unique<CrossNeedleItem>(); }
    if(type=="meter.magicEye" || type=="MagicEyePreset") { return std::make_unique<MagicEyePresetItem>(); }
    if(type=="meter.signalText" || type=="SignalTextPreset") { return std::make_unique<SignalTextPresetItem>(); }
    if(type=="meter.historyGraph" || type=="HistoryGraphPreset") { return std::make_unique<HistoryGraphPresetItem>(); }
    if(type=="meter.vfoDisplay" || type=="VfoDisplayPreset") { return std::make_unique<VfoDisplayPresetItem>(); }
    if(type=="meter.clock" || type=="ClockPreset") { return std::make_unique<ClockPresetItem>(); }
    if(type=="meter.contest" || type=="ContestPreset") { return std::make_unique<ContestPresetItem>(); }
    if(type=="meter.sMeter" || type=="SMeterPreset") { return std::make_unique<SMeterPresetItem>(); }
    if(type=="meter.spacer") { return std::make_unique<SpacerItem>(); }
    for(const QString& variant:BarPresetItem::variants()) { if(type==BarPresetItem::typeIdForFlavor(variant)) { auto face=std::make_unique<BarPresetItem>(); face->configureVariant(variant); return face; } }
    if (type == QLatin1String("meter.mic") || type == QLatin1String("meter.alc") || type == QLatin1String("meter.customBar") || type == QLatin1String("BarPreset")) {
        auto face=std::make_unique<BarPresetItem>();
        if(type==QLatin1String("meter.mic")) { face->configureAsMic(); }
        if(type==QLatin1String("meter.alc")) { face->configureAsAlc(); }
        return face;
    }
    if (type == QLatin1String("BAR")) { return std::make_unique<BarItem>(); }
    if (type == QLatin1String("SOLID")) { return std::make_unique<SolidColourItem>(); }
    if (type == QLatin1String("IMAGE")) { return std::make_unique<ImageItem>(); }
    if (type == QLatin1String("SCALE")) { return std::make_unique<ScaleItem>(); }
    if (type == QLatin1String("TEXT")) { return std::make_unique<TextItem>(); }
    if (type == QLatin1String("NEEDLE")) { return std::make_unique<NeedleItem>(); }
    if (type == QLatin1String("SPACER")) { return std::make_unique<SpacerItem>(); }
    if (type == QLatin1String("FADECOVER")) { return std::make_unique<FadeCoverItem>(); }
    if (type == QLatin1String("LED")) { return std::make_unique<LEDItem>(); }
    if (type == QLatin1String("HISTORY")) { return std::make_unique<HistoryGraphItem>(); }
    if (type == QLatin1String("MAGICEYE")) { return std::make_unique<MagicEyeItem>(); }
    if (type == QLatin1String("NEEDLESCALEPWR")) { return std::make_unique<NeedleScalePwrItem>(); }
    if (type == QLatin1String("SIGNALTEXT")) { return std::make_unique<SignalTextItem>(); }
    if (type == QLatin1String("DIAL")) { return std::make_unique<DialItem>(); }
    if (type == QLatin1String("TEXTOVERLAY")) { return std::make_unique<TextOverlayItem>(); }
    if (type == QLatin1String("WEBIMAGE")) { return std::make_unique<WebImageItem>(); }
    if (type == QLatin1String("FILTERDISPLAY")) { return std::make_unique<FilterDisplayItem>(); }
    if (type == QLatin1String("ROTATOR")) { return std::make_unique<RotatorItem>(); }
    if (type == QLatin1String("BANDBTNS")) { return std::make_unique<BandButtonItem>(); }
    if (type == QLatin1String("NEREUSBAND")) { return std::make_unique<NereusBandButtonItem>(); }
    if (type == QLatin1String("MODEBTNS")) { return std::make_unique<ModeButtonItem>(); }
    if (type == QLatin1String("FILTERBTNS")) { return std::make_unique<FilterButtonItem>(); }
    if (type == QLatin1String("ANTENNABTNS")) { return std::make_unique<AntennaButtonItem>(); }
    if (type == QLatin1String("TUNESTEPBTNS")) { return std::make_unique<TuneStepButtonItem>(); }
    if (type == QLatin1String("OTHERBTNS")) { return std::make_unique<OtherButtonItem>(); }
    if (type == QLatin1String("VOICERECPLAY")) { return std::make_unique<VoiceRecordPlayItem>(); }
    if (type == QLatin1String("VFO")) { return std::make_unique<VfoDisplayItem>(); }
    if (type == QLatin1String("CLOCK")) { return std::make_unique<ClockItem>(); }
    if (type == QLatin1String("CLICKBOX")) { return std::make_unique<ClickBoxItem>(); }
    if (type == QLatin1String("DATAOUT")) { return std::make_unique<DataOutItem>(); }
    return {};
}
bool validBaseFields(const QString& raw) {
    const QStringList fields = raw.split(QLatin1Char('|'));
    if (fields.size() < 7) { return false; }
    for (int i = 1; i <= 4; ++i) {
        bool ok = false; const float value = fields[i].toFloat(&ok);
        if (!ok || !std::isfinite(value)) { return false; }
    }
    for (int i : {5,6}) {
        bool ok = false; fields[i].toInt(&ok); if (!ok) { return false; }
    }
    return true;
}
QString catalogType(const QString& type)
{
    const QHash<QString,QString> aliases{{"BarPreset","meter.customBar"},{"PowerSwrPreset","meter.powerSwr"},{"AnanMM","meter.ananMulti"},{"CrossNeedle","meter.crossNeedle"},{"MagicEyePreset","meter.magicEye"},{"SignalTextPreset","meter.signalText"},{"HistoryGraphPreset","meter.historyGraph"},{"VfoDisplayPreset","meter.vfoDisplay"},{"ClockPreset","meter.clock"},{"ContestPreset","meter.contest"},{"SMeterPreset","meter.sMeter"}};
    return aliases.value(type,type);
}
// The type an entry's content resolves to. BarPreset (and its catalog type,
// the custom bar) is the bar the record's flavor names; the properties win
// over the legacy record, as createMeterItem applies them. An unknown
// flavor keeps the entry's own type.
QString resolvedType(const ContentEntry& entry)
{
    if (catalogType(entry.typeId) != QLatin1String("meter.customBar")) { return entry.typeId; }
    QString flavor = entry.config.value(QStringLiteral("properties")).toObject().value(QStringLiteral("flavor")).toString();
    if (flavor.isEmpty()) {
        const QString raw = entry.config.value(QStringLiteral("legacyRecord")).toString();
        flavor = QJsonDocument::fromJson(raw.toUtf8()).object().value(QStringLiteral("flavor")).toString();
    }
    const QString type = BarPresetItem::typeIdForFlavor(flavor);
    return type.isEmpty() ? entry.typeId : type;
}
const char* kEntryProperty = "containerContentEntry";
}
ContainerContentRegistry::ContainerContentRegistry(QObject* parent) : QObject(parent)
{
    // Metadata/import/validation callers need no QApplication.
}
ContainerContentRegistry::~ContainerContentRegistry()
{
    // Parked views are Qt children; hosted views belong to their final host.
    blockSignals(true);
    for (auto it=m_singletons.cbegin();it!=m_singletons.cend();++it) {
        if (!it.value()) { continue; }
        disconnect(it.value(), nullptr, this, nullptr);
        // Registry borrows the constructed view. Return parked/hosted views to
        // their original construction owner before removing the parking widget.
        restoreNativeConstraints(it.value()); it.value()->hide(); it.value()->setParent(m_originalParents.value(it.value()));
    }
    delete m_parking;
}
// The Main Panel's first-launch order: the S-Meter first, the Mod Monitor
// second at the time it is placed, the SSB Mod Monitor directly under it,
// Roundtable controls directly under Roundtable, every other applet after
// the ones already there. The first launch and Reset Default Layout both
// place through this, so a reset draws what a first launch draws.
void ContainerContentRegistry::placeFirstLaunchApplet(QVector<ContentEntry>& contents,
                                                      const ContentEntry& entry)
{
    if (entry.typeId == QLatin1String("applet:s_meter")) {
        contents.prepend(entry);
    } else if (entry.typeId == QLatin1String("applet:mod_monitor")) {
        contents.insert(qMin(1, contents.size()), entry);
    } else if (entry.typeId == QLatin1String("applet:ssb_mod_monitor")) {
        for (int i = 0; i < contents.size(); ++i) {
            if (contents[i].typeId == QLatin1String("applet:mod_monitor")) {
                contents.insert(i + 1, entry);
                return;
            }
        }
        contents.append(entry);
    } else if (entry.typeId == QLatin1String("applet:roundtable_controls")) {
        for (int i = 0; i < contents.size(); ++i) {
            if (contents[i].typeId == QLatin1String("applet:roundtable")) {
                contents.insert(i + 1, entry);
                return;
            }
        }
        contents.append(entry);
    } else {
        contents.append(entry);
    }
}

// CW transmit (R-CW-44): the CWX applet is placed hidden until asked for
// (Tools > CWX, the status-bar CWX label, CAT ZZKO), as its registration
// says. The SSB Mod Monitor, the Recordings panel, the Voice keyer, the
// QRZ lookup and the logbook's panels start off and are one click away in
// the panels list. Every other applet keeps its first-launch state.
ContentEntry ContainerContentRegistry::firstLaunchEntry(ContentEntry entry)
{
    if (entry.typeId == QLatin1String("applet:cwx")
        || entry.typeId == QLatin1String("applet:ssb_mod_monitor")
        || entry.typeId == QLatin1String("applet:recordings")
        || entry.typeId == QLatin1String("applet:voice_keyer")
        || entry.typeId == QLatin1String("applet:qso_log")
        || entry.typeId == QLatin1String("applet:qrz")
        || entry.typeId == QLatin1String("applet:spe")
        || entry.typeId.startsWith(QLatin1String("logbook."))) {
        entry.visible = false;
    }
    return entry;
}

QString ContainerContentRegistry::appletTypeForVisibilityId(const QString& id)
{
    // A panel of the logbook window is its own content type.
    if (id.startsWith(QLatin1String("logbook."))) { return id; }
    static const QHash<QString, QString> aliases = {
        {"Rx","rx"},{"Display","Display"},{"Tx","TX"},{"PhoneCw","PHCW"},
        {"Rade","RADE"},{"Vax","vax"},{"PureSignal","pure_signal"},
        {"ModMon","mod_monitor"},{"SsbModMon","ssb_mod_monitor"},{"Tci","tci"},{"ClientChain","tci_clients"},
        {"Cat","cat"},{"Cwx","cwx"},{"Amp","amp"},{"Tuner","tuner"},{"Rotor","rotor"},{"Roundtable","roundtable"},{"RoundtableControls","roundtable_controls"},{"Recordings","recordings"},{"VoiceKeyer","voice_keyer"},{"Qrz","qrz"},{"QsoLog","qso_log"},{"RfKit","RfKit"},{"Spe","spe"},
        {"SMeter","s_meter"}};
    return aliases.contains(id) ? QStringLiteral("applet:") + aliases.value(id) : QString();
}
void ContainerContentRegistry::attachSingleton(const QString& typeId, QWidget* widget)
{
    bool known = false;
    for (const auto& d : descriptors()) { if (d.typeId == catalogType(typeId) && d.singleton) { known = true; } }
    if (!known || m_singletons.value(typeId) == widget) { return; }
    // A second factory cannot replace a live singleton and invalidate connections.
    if (m_singletons.value(typeId) && widget) { return; }
    QWidget* previous = m_singletons.value(typeId);
    disconnect(m_destroyConnections.take(typeId));
    if (previous) { returnBorrowedView(previous); m_originalParents.remove(previous); m_nativeSizes.remove(previous); }
    m_singletons[typeId] = widget; m_attachedIdentities[typeId] = widget;
    if (widget) {
        // Retain the native constraint contract once, before any container projection.
        // Free Canvas clears presentation constraints without changing edit minima.
        m_nativeSizes[widget]={widget->minimumSize(),widget->maximumSize(),widget->sizeHint(),widget->minimumSizeHint().expandedTo(widget->minimumSize()).expandedTo(QSize(24,24))};
        if (!m_originalParents.contains(widget)) { m_originalParents[widget] = widget->parentWidget(); }
        m_destroyConnections[typeId] = connect(widget, &QObject::destroyed, this, [this, typeId, widget] {
            m_originalParents.remove(widget); m_nativeSizes.remove(widget);
            if (m_attachedIdentities.value(typeId) != widget) { return; }
            m_singletons.remove(typeId); m_attachedIdentities.remove(typeId);
            ++m_generation; notifyRuntimeChanged();
        });
    }
    ++m_generation; notifyRuntimeChanged();
}
QWidget* ContainerContentRegistry::singletonView(const QString& typeId) const { return m_singletons.value(typeId); }
QSize ContainerContentRegistry::singletonCanvasMinimum(const QString& typeId) const {return m_nativeSizes.value(singletonView(typeId)).editMinimum.expandedTo(QSize(24,24));}
QSize ContainerContentRegistry::singletonCanvasSizeHint(const QString& typeId) const {return m_nativeSizes.value(singletonView(typeId)).hint.expandedTo(QSize(320,80));}
void ContainerContentRegistry::restoreNativeConstraints(QWidget* widget) {
    if(widget && m_nativeSizes.contains(widget)) {const auto sizes=m_nativeSizes.value(widget);widget->setMinimumSize(sizes.minimum);widget->setMaximumSize(sizes.maximum);}
}
void ContainerContentRegistry::returnBorrowedView(QWidget* widget)
{
    // Back at its own size and colours: a container's zoom and button
    // colours are that container's.
    if (widget) { WidgetZoom::apply(widget, 1.0); ButtonColours::apply(widget, {}); }
    if (widget && m_originalParents.contains(widget)) { restoreNativeConstraints(widget); widget->hide(); widget->setParent(m_originalParents.value(widget)); }
}
void ContainerContentRegistry::parkSingleton(QWidget* widget)
{
    if (widget) {
        WidgetZoom::apply(widget, 1.0);
        ButtonColours::apply(widget, {});
        restoreNativeConstraints(widget);
        if (!m_parking) { m_parking = new QWidget(); m_parking->hide(); }
        widget->hide(); widget->setParent(m_parking);
    }
}
void ContainerContentRegistry::setSingletonPlacements(const QHash<QString, QString>& placements)
{
    if (m_placements != placements) { m_placements = placements; ++m_generation; }
}
bool ContainerContentRegistry::claimSingleton(const QString& typeId, const QString& entryId)
{
    if (!m_placements.contains(typeId)) { m_placements.insert(typeId, entryId); }
    return m_placements.value(typeId) == entryId;
}
void ContainerContentRegistry::setAvailable(const QString& typeId, bool available, const QString& reason)
{
    const QString value = available ? QString() : (reason.isEmpty() ? QStringLiteral("This capability is unavailable") : reason);
    if (m_unavailable.value(typeId) == value) { return; }
    if (available) { m_unavailable.remove(typeId); } else { m_unavailable[typeId] = value; }
    ++m_generation; notifyRuntimeChanged();
}
bool ContainerContentRegistry::isAvailable(const QString& typeId) const
{
    for (const auto& d : descriptors()) { if (d.typeId == catalogType(typeId)) { return d.available; } }
    return false;
}
QString ContainerContentRegistry::unavailableReason(const QString& typeId) const
{
    for (const auto& d : descriptors()) { if (d.typeId == catalogType(typeId)) { return d.unavailableReason; } }
    return QStringLiteral("Unknown content type; original data retained");
}
QString ContainerContentRegistry::groupTitle(ContentGroup group)
{
    switch (group) {
    case ContentGroup::ReadyMadeMeters: return QStringLiteral("Ready-made meters");
    case ContentGroup::BuildingBlocks: return QStringLiteral("Building blocks");
    case ContentGroup::Buttons: return QStringLiteral("Buttons");
    case ContentGroup::Panels: return QStringLiteral("Panels");
    case ContentGroup::PanelSections: return QStringLiteral("Panel sections");
    case ContentGroup::LongpathInstruments: return QStringLiteral("Longpath instruments");
    }
    return {};
}
bool ContainerContentRegistry::isAvailable(const ContentEntry& entry) const
{
    return isAvailable(resolvedType(entry));
}
QString ContainerContentRegistry::unavailableReason(const ContentEntry& entry) const
{
    return unavailableReason(resolvedType(entry));
}
QVector<ContentDescriptor> ContainerContentRegistry::descriptors() const {
    QVector<ContentDescriptor> result;
    // Every type is listed under one heading (ContentGroup); the titles are
    // the operator's words, so a type's title is never its C++ name.
    const auto add = [&result](const QString& typeId, const QString& title, ContentGroup group,
                               bool singleton = false) {
        result.append({typeId, title, singleton, true, {}, group});
    };
    add(QStringLiteral("meter.radeMicWaveform"), QStringLiteral("Microphone waveform"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.radeSpeechWaveform"), QStringLiteral("Decoded speech waveform"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.powerSwr"), QStringLiteral("Power / SWR"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.ananMulti"), QStringLiteral("ANAN multi meter"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.crossNeedle"), QStringLiteral("Cross needle"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.magicEye"), QStringLiteral("Magic eye"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.signalText"), QStringLiteral("Signal text"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.historyGraph"), QStringLiteral("Signal history"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.vfoDisplay"), QStringLiteral("VFO display"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.clock"), QStringLiteral("Clock"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.contest"), QStringLiteral("Contest controls"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.sMeter"), QStringLiteral("S-Meter bar"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.spacer"), QStringLiteral("Spacer"), ContentGroup::ReadyMadeMeters);
    // meter.adcMax is created like the others: its bar veils itself with the
    // one reason ("ADC magnitude is not available") and takes no reading.
    // A variant missing from barTitles falls back to "<variant> bar".
    const QHash<QString, QString> barTitles{
        {QStringLiteral("Comp"), QStringLiteral("Compression bar")},
        {QStringLiteral("Eq"), QStringLiteral("EQ bar")},
        {QStringLiteral("Leveler"), QStringLiteral("Leveler bar")},
        {QStringLiteral("Cfc"), QStringLiteral("CFC bar")},
        {QStringLiteral("CfcGain"), QStringLiteral("CFC gain bar")},
        {QStringLiteral("LevelerGain"), QStringLiteral("Leveler gain bar")},
        {QStringLiteral("AlcGain"), QStringLiteral("ALC gain bar")},
        {QStringLiteral("AlcGroup"), QStringLiteral("ALC group bar")},
        {QStringLiteral("Agc"), QStringLiteral("AGC bar")},
        {QStringLiteral("AgcGain"), QStringLiteral("AGC gain bar")},
        {QStringLiteral("Signal"), QStringLiteral("Signal peak bar")},
        {QStringLiteral("SignalAvg"), QStringLiteral("Signal average bar")},
        {QStringLiteral("SignalMaxBin"), QStringLiteral("Signal max bin bar")},
        {QStringLiteral("Adc"), QStringLiteral("ADC bar")},
        {QStringLiteral("AdcMax"), QStringLiteral("ADC maximum bar")},
        {QStringLiteral("PbSnr"), QStringLiteral("PB SNR bar")},
        {QStringLiteral("Pwr"), QStringLiteral("Power bar")},
        {QStringLiteral("ReversePwr"), QStringLiteral("Reverse power bar")},
        {QStringLiteral("Swr"), QStringLiteral("SWR bar")}};
    for (const QString& variant : BarPresetItem::variants()) {
        add(BarPresetItem::typeIdForFlavor(variant), barTitles.value(variant, variant + QStringLiteral(" bar")),
            ContentGroup::ReadyMadeMeters);
    }
    add(QStringLiteral("meter.mic"), QStringLiteral("Mic bar"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.alc"), QStringLiteral("ALC bar"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("meter.customBar"), QStringLiteral("Custom bar face"), ContentGroup::ReadyMadeMeters);
    add(QStringLiteral("BAR"), QStringLiteral("Bar"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("SOLID"), QStringLiteral("Solid color"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("IMAGE"), QStringLiteral("Image"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("SCALE"), QStringLiteral("Scale"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("TEXT"), QStringLiteral("Text readout"), ContentGroup::BuildingBlocks);
    // Two ready-made starts of the text overlay (makeEntry), for the
    // operator's own words. "Text readout" above shows a reading.
    add(QString::fromLatin1(kPlainTextCreationId), QStringLiteral("Text"), ContentGroup::BuildingBlocks);
    add(QString::fromLatin1(kTextBoxCreationId), QStringLiteral("Text box"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("NEEDLE"), QStringLiteral("Needle"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("SPACER"), QStringLiteral("Spacer"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("FADECOVER"), QStringLiteral("Fade cover"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("LED"), QStringLiteral("LED"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("HISTORY"), QStringLiteral("History graph"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("MAGICEYE"), QStringLiteral("Magic eye"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("NEEDLESCALEPWR"), QStringLiteral("Power scale"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("SIGNALTEXT"), QStringLiteral("Signal text"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("DIAL"), QStringLiteral("Dial"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("TEXTOVERLAY"), QStringLiteral("Text overlay"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("WEBIMAGE"), QStringLiteral("Web image"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("FILTERDISPLAY"), QStringLiteral("Filter display"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("ROTATOR"), QStringLiteral("Rotator"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("BANDBTNS"), QStringLiteral("Band buttons"), ContentGroup::Buttons);
    add(QStringLiteral("NEREUSBAND"), QStringLiteral("Band buttons (panel style)"), ContentGroup::Buttons);
    add(QStringLiteral("MODEBTNS"), QStringLiteral("Mode buttons"), ContentGroup::Buttons);
    add(QStringLiteral("FILTERBTNS"), QStringLiteral("Filter buttons"), ContentGroup::Buttons);
    add(QStringLiteral("ANTENNABTNS"), QStringLiteral("Antenna buttons"), ContentGroup::Buttons);
    add(QStringLiteral("TUNESTEPBTNS"), QStringLiteral("Tune step buttons"), ContentGroup::Buttons);
    add(QStringLiteral("OTHERBTNS"), QStringLiteral("Other buttons"), ContentGroup::Buttons);
    for (const auto& control : supportedContainerControls()) {
        add(control.creationId, control.title, ContentGroup::Buttons);
    }
    add(QStringLiteral("VOICERECPLAY"), QStringLiteral("Voice record and play"), ContentGroup::Buttons);
    add(QStringLiteral("VFO"), QStringLiteral("VFO display"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("CLOCK"), QStringLiteral("Clock"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("CLICKBOX"), QStringLiteral("Click box"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("DATAOUT"), QStringLiteral("Data output"), ContentGroup::BuildingBlocks);
    add(QStringLiteral("applet:rx"), QStringLiteral("RX"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:Display"), QStringLiteral("Display"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:TX"), QStringLiteral("TX"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:PHCW"), QStringLiteral("Phone / CW"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:RADE"), QStringLiteral("RADE"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:vax"), QStringLiteral("VAX"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:pure_signal"), QStringLiteral("PureSignal"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:mod_monitor"), QStringLiteral("AM Mod Monitor"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:ssb_mod_monitor"), QStringLiteral("SSB Mod Monitor"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:cat"), QStringLiteral("CAT"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:cwx"), QStringLiteral("CWX"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:tci"), QStringLiteral("TCI Server"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:tci_clients"), QStringLiteral("TCI Clients"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:amp"), QStringLiteral("4O3A Power Genius"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:tuner"), QStringLiteral("4O3A Tuner Genius"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:rotor"), QStringLiteral("Rotor"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:roundtable"), QStringLiteral("Roundtable"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:roundtable_controls"), QStringLiteral("Roundtable controls"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:recordings"), QStringLiteral("Recordings"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:voice_keyer"), QStringLiteral("Voice keyer"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:qso_log"), QStringLiteral("QSO Log"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:qrz"), QStringLiteral("QRZ"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:RfKit"), QStringLiteral("RF-Kit RF2K-S"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:spe"), QStringLiteral("SPE Expert 1.5K-FA"), ContentGroup::Panels, true);
    add(QStringLiteral("applet:s_meter"), QStringLiteral("S-Meter"), ContentGroup::Panels, true);
    for (auto& descriptor : result) {
        std::optional<UnbuiltFeature> feature;
        if (descriptor.typeId == QLatin1String("FILTERDISPLAY")) { feature = UnbuiltFeature::ContainerFilterDisplay; }
        if (descriptor.typeId == QLatin1String("CLICKBOX")) { feature = UnbuiltFeature::ContainerClickBox; }
        if (descriptor.typeId == QLatin1String("VOICERECPLAY")) { feature = UnbuiltFeature::Voice; }
        if (feature && !UnbuiltFeatures::isBuilt(*feature)) {
            descriptor.available = false; descriptor.unavailableReason = QStringLiteral("This capability is not built");
        }
    }
    for (const QString& typeId : m_widgetFactoryOrder) { result.append(m_widgetFactories.value(typeId).descriptor); }
    for (auto& d : result) {
        if (m_unavailable.contains(d.typeId)) { d.available = false; d.unavailableReason = m_unavailable.value(d.typeId); }
    }
    result.append({QStringLiteral("DISCORDBTNS"), QStringLiteral("Discord control (removed)"), false, false, QStringLiteral("This control was retired"), ContentGroup::Buttons});
    return result;
}
ContentEntry ContainerContentRegistry::makeEntry(const QString& typeId) const {
    ContentEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.typeId = typeId;
    entry.name = typeId + QStringLiteral(" (unavailable)");
    for (const auto& descriptor : descriptors()) {
        if (descriptor.typeId == catalogType(typeId)) { entry.name = descriptor.title; break; }
    }
    // A new frequency instrument's second line is the transmit slice; a
    // record without the key is one saved before the pick (migrateEntryOnLoad).
    if (typeId == QLatin1String(LongpathContent::kFrequencyType)
        || typeId == QLatin1String(LongpathContent::kFrequencyCustomType)) {
        entry.config.insert(QString::fromLatin1(LongpathContent::kSecondSliceKey),
                            QString::fromLatin1(LongpathContent::kSecondSliceTx));
    }
    for (const auto& control : supportedContainerControls()) {
        if (typeId != control.creationId) { continue; }
        OtherButtonItem item;
        item.setColumns(1);
        item.setOnlyVisible(control.buttonId);
        entry.typeId = QStringLiteral("OTHERBTNS");
        entry.config.insert(QStringLiteral("legacyRecord"), item.serialize());
        entry.canvasRect = QRectF(item.x(), item.y(), item.itemWidth(), item.itemHeight());
        entry.paintOrder = item.zOrder();
        return entry;
    }
    if (typeId == QLatin1String(kPlainTextCreationId) || typeId == QLatin1String(kTextBoxCreationId)) {
        // Saved as the text overlay they are, so nothing new is on disk.
        TextOverlayItem item;
        item.applyNewItemDefaults();
        // Both lines, so the text shows on receive and on transmit; the
        // second starts empty.
        item.setLineMode(TextOverlayItem::LineMode::Both);
        item.setText1(QStringLiteral("Text"));
        item.setText2(QString());
        item.setScrollX(0.0f);
        const bool box = typeId == QLatin1String(kTextBoxCreationId);
        item.setShowBackPanel(box);
        if (box) {
            item.setPanelBackColour1(QColor::fromRgb(kTextBoxFill));
            item.setPanelBackColour2(QColor::fromRgb(kTextBoxFill));
        }
        entry.typeId = QStringLiteral("TEXTOVERLAY");
        if (item.updateIntervalMs() > 0) { entry.context.insert(QStringLiteral("updateIntervalMs"), item.updateIntervalMs()); }
        entry.config.insert(QStringLiteral("legacyRecord"), item.serialize());
        entry.canvasRect = QRectF(item.x(), item.y(), item.itemWidth(), item.itemHeight());
        entry.paintOrder = item.zOrder();
        return entry;
    }
    const auto item = allocate(typeId);
    // New items take Thetis defaults; restored items never pass through here.
    if (item) { item->applyNewItemDefaults(); }
    // Bar presets, composites and waveform faces keep their own cadence keys.
    const bool ownCadence = qobject_cast<const WaveformMeterItem*>(item.get()) || qobject_cast<const BarPresetItem*>(item.get())
        || qobject_cast<const CompositePresetItem*>(item.get());
    if (item && !ownCadence && item->updateIntervalMs() > 0) { entry.context.insert(QStringLiteral("updateIntervalMs"), item->updateIntervalMs()); }
    if (const auto* waveform=qobject_cast<const WaveformMeterItem*>(item.get())) { entry.config.insert("properties",waveform->configuration()); }
    if (const auto* face=qobject_cast<const BarPresetItem*>(item.get())) { entry.config.insert(QStringLiteral("properties"),face->configuration()); }
    if (const auto* face=qobject_cast<const CompositePresetItem*>(item.get())) { entry.config.insert(QStringLiteral("properties"),face->savedConfiguration()); }
    if (item) { entry.config.insert(QStringLiteral("legacyRecord"), item->serialize()); entry.canvasRect = QRectF(item->x(),item->y(),item->itemWidth(),item->itemHeight()); entry.paintOrder = item->zOrder(); }
    return entry;
}
QString ContainerContentRegistry::validateEntry(const ContentEntry& entry) const {
    // Unavailable records are valid recoverable data, never editing failures.
    if (entry.extensions.contains(QStringLiteral("unavailableReason"))) { return {}; }
    const QString type = catalogType(resolvedType(entry));
    for (const auto& descriptor : descriptors()) { if (descriptor.typeId == type && !descriptor.available) { return {}; } }
    if (!allocate(entry.typeId)) { return {}; }
    std::unique_ptr<MeterItem> item(createMeterItem(entry, nullptr, ContentRenderMode::Validation));
    return item ? QString() : QStringLiteral("Invalid legacy %1 record").arg(entry.typeId);
}
MeterItem* ContainerContentRegistry::createMeterItem(const ContentEntry& entry, QObject* parent,
                                                   ContentRenderMode mode) const {
    // Re-evaluate current support; a stored explanation is not a permanent veto.
    // Judged on the resolved type: a BarPreset entry is the bar its flavor names.
    const QString type = catalogType(resolvedType(entry));
    for (const auto& descriptor : descriptors()) {
        if (descriptor.typeId == type && !descriptor.available) { return nullptr; }
    }
    auto item = allocate(entry.typeId);
    if (!item) { return nullptr; }
    auto* web = qobject_cast<WebImageItem*>(item.get());
    if (web) { web->setFetchEnabled(false); }
    // Previews never act: a data out copy outside the live host sends
    // nothing. Set before its record (and endpoint) is read, so its timer
    // never starts.
    if (auto* out = qobject_cast<DataOutItem*>(item.get())) {
        out->setSendEnabled(mode == ContentRenderMode::Live);
    }
    // An LED copy outside the live host never asks to stop transmitting.
    if (auto* led = qobject_cast<LEDItem*>(item.get())) {
        led->setStopEnabled(mode == ContentRenderMode::Live);
        // Nor publishes its result for a text overlay's LED gate.
        led->setPublishEnabled(mode == ContentRenderMode::Live);
    }
    // Likewise a rotator copy outside the live host never commands the rotor.
    if (auto* rotator = qobject_cast<RotatorItem*>(item.get())) {
        rotator->setControlEnabled(mode == ContentRenderMode::Live);
    }
    const QString raw = entry.config.value(QStringLiteral("legacyRecord")).toString();
    auto* face=qobject_cast<BarPresetItem*>(item.get());
    auto* composite=qobject_cast<CompositePresetItem*>(item.get());
    auto* waveform=qobject_cast<WaveformMeterItem*>(item.get());
    if(waveform) {
        if(!raw.isEmpty() && !waveform->deserialize(raw)) { return nullptr; }
        if(!waveform->applyConfiguration(entry.config.value("properties").toObject())) { return nullptr; }
    } else if(composite) {
        if(!raw.isEmpty() && !composite->deserialize(raw)) { return nullptr; }
        if(!composite->applyConfiguration(entry.config.value(QStringLiteral("properties")).toObject())) { return nullptr; }
        composite->setPreviewInert(mode!=ContentRenderMode::Live);
    } else if (face) {
        if(!raw.isEmpty() && !face->deserialize(raw)) { return nullptr; }
        if(!face->applyConfiguration(entry.config.value(QStringLiteral("properties")).toObject())) { return nullptr; }
    } else if (!raw.isEmpty()) {
        if (!validBaseFields(raw) || raw.section(QLatin1Char('|'), 0, 0) != (entry.typeId=="meter.spacer" ? QStringLiteral("SPACER") : entry.typeId) || !item->deserialize(raw)) { return nullptr; }
    }
    const QJsonObject overrides = entry.config.value(QStringLiteral("overrides")).toObject();
    if (!face && !composite && !waveform && !overrides.isEmpty()) {
        QStringList fields = item->serialize().split(QLatin1Char('|'));
        for (auto it = overrides.begin(); it != overrides.end(); ++it) {
            bool ok = false; const int index = it.key().toInt(&ok);
            if (!ok || index <= 0 || index >= fields.size() || !it.value().isString()) { return nullptr; }
            fields[index] = it.value().toString();
        }
        const QString effective = fields.join(QLatin1Char('|'));
        if (!validBaseFields(effective) || !item->deserialize(effective)) { return nullptr; }
    }
    // PCM faces retain imported scalar/MMIO context as data, never activate it.
    if (!waveform) {
        if (entry.context.contains(QStringLiteral("bindingId"))) { item->setBindingId(entry.context.value(QStringLiteral("bindingId")).toInt()); }
        item->setMmioBinding(QUuid(entry.context.value(QStringLiteral("mmioGuid")).toString()), entry.context.value(QStringLiteral("mmioVariable")).toString());
        // Variables 2 and up: element i is index i + 1.
        const QJsonArray variables = entry.context.value(QStringLiteral("mmioVariables")).toArray();
        for (int i = 0; i < variables.size() && i + 1 < MeterItem::kMaxMmioVariables; ++i) {
            const QJsonObject variable = variables.at(i).toObject();
            item->setMmioBinding(i + 1, QUuid(variable.value(QStringLiteral("guid")).toString()), variable.value(QStringLiteral("variable")).toString());
        }
    }
    if (entry.context.contains(QStringLiteral("stackSlot"))) {
        item->setStackSlot(entry.context.value(QStringLiteral("stackSlot")).toInt(-1));
        item->setSlotLocalY(entry.context.value(QStringLiteral("slotLocalY")).toDouble());
        item->setSlotLocalH(entry.context.value(QStringLiteral("slotLocalH")).toDouble(1));
    }
    if (entry.context.contains(QStringLiteral("onlyWhenRx"))) { item->setOnlyWhenRx(entry.context.value(QStringLiteral("onlyWhenRx")).toBool()); }
    if (entry.context.contains(QStringLiteral("onlyWhenTx"))) { item->setOnlyWhenTx(entry.context.value(QStringLiteral("onlyWhenTx")).toBool()); }
    // Fade on RX / TX: absent keys (a layout saved before them) leave the
    // fade off and unset, so the entry re-saves without them.
    if (entry.context.contains(QLatin1String(ContentFade::kFadeOnRxKey))) { item->setFadeOnRx(entry.context.value(QLatin1String(ContentFade::kFadeOnRxKey)).toBool()); }
    if (entry.context.contains(QLatin1String(ContentFade::kFadeOnTxKey))) { item->setFadeOnTx(entry.context.value(QLatin1String(ContentFade::kFadeOnTxKey)).toBool()); }
    if (entry.context.contains(QStringLiteral("displayGroup"))) { item->setDisplayGroup(entry.context.value(QStringLiteral("displayGroup")).toInt()); }
    // Colours the user picked (ItemColourLook::kUserColoursKey): no key (an
    // item with no picks, or saved before picks were recorded) leaves none.
    if (entry.context.contains(QLatin1String(ItemColourLook::kUserColoursKey))) {
        QStringList picked;
        for (const QJsonValue& field : entry.context.value(QLatin1String(ItemColourLook::kUserColoursKey)).toArray()) { picked.append(field.toString()); }
        item->setUserColourFields(picked);
    }
    // No key (a saved item from before the update interval): every poll.
    if (!face && !composite && !waveform && entry.context.contains(QStringLiteral("updateIntervalMs"))) { item->setUpdateIntervalMs(entry.context.value(QStringLiteral("updateIntervalMs")).toInt()); }
    // Raw legacy geometry is authoritative until capture supplies an explicit rect.
    if (!entry.canvasRect.isNull()) { item->setRect(entry.canvasRect.x(), entry.canvasRect.y(), entry.canvasRect.width(), entry.canvasRect.height()); }
    item->setZOrder(entry.paintOrder);
    // Presentation only: a one-cell native control follows its actual viewport.
    item->setProperty("containerSingleControl", isSingleContainerControl(item.get()));
    ContentEntry remembered = entry;
    if (remembered.id.isEmpty()) { remembered.id = QUuid::createUuid().toString(QUuid::WithoutBraces); }
    if (remembered.name.isEmpty()) { remembered.name = makeEntry(entry.typeId).name; }
    item->setProperty(kEntryProperty, QVariant::fromValue(remembered));
    if (web && mode == ContentRenderMode::Live) { web->setFetchEnabled(true); }
    if (mode != ContentRenderMode::Live) { item->blockSignals(true); }
    item->setParent(parent);
    return item.release();
}
void ContainerContentRegistry::registerWidgetFactory(const QString& typeId, const ContentDescriptor& descriptor, WidgetFactory factory,
                                                     const QVector<ContentProperty>& properties)
{
    if (typeId.isEmpty() || !factory) { return; }
    ContentDescriptor stored = descriptor;
    stored.typeId = typeId;
    stored.singleton = false;
    if (typeId.startsWith(QLatin1String("tx.")) || typeId.startsWith(QLatin1String("rx."))) {
        stored.group = ContentGroup::PanelSections;
    } else if (typeId.startsWith(QLatin1String("longpath."))) {
        stored.group = ContentGroup::LongpathInstruments;
    } else if (typeId.startsWith(QLatin1String("sMeter."))) {
        stored.group = ContentGroup::ReadyMadeMeters;
    }
    if (!m_widgetFactories.contains(typeId)) { m_widgetFactoryOrder.append(typeId); }
    m_widgetFactories.insert(typeId, {stored, std::move(factory), properties, {}});
    ++m_generation;
    notifyRuntimeChanged();
}
void ContainerContentRegistry::beginRuntimeChanges()
{
    ++m_runtimeDeferral;
}
void ContainerContentRegistry::endRuntimeChanges()
{
    if (m_runtimeDeferral == 0) { return; }
    --m_runtimeDeferral;
    if (m_runtimeDeferral == 0 && m_runtimeChangePending) {
        m_runtimeChangePending = false;
        emit runtimeChanged();
    }
}
void ContainerContentRegistry::notifyRuntimeChanged()
{
    if (m_runtimeDeferral > 0) {
        m_runtimeChangePending = true;
        return;
    }
    emit runtimeChanged();
}
void ContainerContentRegistry::unregisterWidgetFactory(const QString& typeId)
{
    if (!m_widgetFactories.remove(typeId)) { return; }
    m_widgetFactoryOrder.removeAll(typeId);
    ++m_generation;
    notifyRuntimeChanged();
}
bool ContainerContentRegistry::hasWidgetFactory(const QString& typeId) const { return m_widgetFactories.contains(typeId); }
QVector<ContentProperty> ContainerContentRegistry::declaredProperties(const QString& typeId) const
{
    const auto it = m_widgetFactories.constFind(typeId);
    if (it != m_widgetFactories.constEnd() && !it->properties.isEmpty()) { return it->properties; }
    return m_declaredProperties.value(typeId);
}
void ContainerContentRegistry::declareProperties(const QString& typeId, const QVector<ContentProperty>& properties)
{
    m_declaredProperties.insert(typeId, properties);
}
void ContainerContentRegistry::setButtonColoured(const QString& typeId)
{
    m_buttonColoured.insert(typeId);
}
void ContainerContentRegistry::setNewEntryCanvasSize(const QString& typeId, std::function<QSize(const ContentEntry&)> size)
{
    const auto it = m_widgetFactories.find(typeId);
    if (it != m_widgetFactories.end()) { it->newEntryCanvasSize = std::move(size); }
}
QSize ContainerContentRegistry::newEntryCanvasSize(const ContentEntry& entry) const
{
    const auto it = m_widgetFactories.constFind(entry.typeId);
    return it != m_widgetFactories.constEnd() && it->newEntryCanvasSize ? it->newEntryCanvasSize(entry) : QSize();
}
QWidget* ContainerContentRegistry::createWidget(const ContentEntry& entry, QWidget* parent,
                                                ContentRenderMode mode) const
{
    const auto it = m_widgetFactories.constFind(entry.typeId);
    if (it == m_widgetFactories.constEnd() || !isAvailable(entry.typeId)) { return nullptr; }
    QWidget* widget = it->factory(entry, parent, mode);
    if (!widget) { return nullptr; }
    if (widget->parentWidget() != parent) { widget->setParent(parent); }
    widget->setProperty("containerFactoryType", entry.typeId);
    widget->setProperty("containerEntryId", entry.id);
    return widget;
}
QWidget* ContainerContentRegistry::createPreview(const ContentEntry& entry, QWidget* parent) const
{
    return createPreview(entry, parent, entry.context);
}
QWidget* ContainerContentRegistry::createPreview(const ContentEntry& entry, QWidget* parent,
                                                 const QJsonObject& context) const
{
    if (hasWidgetFactory(entry.typeId) && isAvailable(entry.typeId)) {
        // The live host's entry: the effective context in place of the
        // entry's own, built inert.
        ContentEntry effective = entry;
        effective.context = context;
        if (QWidget* view = createWidget(effective, parent, ContentRenderMode::Preview)) {
            view->setAttribute(Qt::WA_TransparentForMouseEvents);
            // As in the live host: a widget may have set these already.
            if (!view->property("freeCanvasMinimum").isValid()) {
                view->setProperty("freeCanvasMinimum", QSizeF(view->minimumSizeHint()));
            }
            if (!view->property("freeCanvasHint").isValid()) {
                view->setProperty("freeCanvasHint", view->sizeHint());
            }
            return view;
        }
    }
    if (!entry.typeId.startsWith("applet:") && isAvailable(entry)) {
        auto meter=std::make_unique<MeterWidget>();
        if (auto* item=createMeterItem(entry,meter.get(),ContentRenderMode::Preview)) {
            meter->addItem(item); meter->setAttribute(Qt::WA_TransparentForMouseEvents);
            meter->setParent(parent); return meter.release();
        }
    }
    auto* tile=new QWidget(parent); auto* layout=new QVBoxLayout(tile);
    tile->setMinimumHeight(64); tile->setStyleSheet("background:#172534;color:#c8d8e8;border:1px solid #203040;");
    if (WorkspacePreview::enabled()) {
        // The container's background (ContainerPreviewWidget) shows through.
        tile->setStyleSheet("background:transparent;color:#c8d8e8;border:1px solid #203040;");
    }
    const QString reason=entry.extensions.contains("unavailableReason") ? entry.extensions.value("unavailableReason").toString() : !isAvailable(entry) ? unavailableReason(entry)
        : (entry.typeId.startsWith("applet:") ? (entry.typeId=="applet:s_meter" ? tr("Existing S-meter view. Source changes take effect on Apply; preview controls are disabled.") : tr("This applet keeps its current radio and slice. Preview controls are disabled."))
        : tr("Unsupported configuration; original data retained."));
    auto* title=new QLabel(entry.name+QStringLiteral(": ")+reason,tile); title->setWordWrap(true); layout->addWidget(title);
    if (auto* view=singletonView(entry.typeId); view && view->isVisible() && isAvailable(entry.typeId)) {
        // Existing presentation only. This never constructs or reparents a singleton.
        auto* snapshot=new QLabel(tile); snapshot->setPixmap(view->grab().scaledToWidth(480,Qt::SmoothTransformation)); layout->addWidget(snapshot);
    }
    return tile;
}
ContentEntry ContainerContentRegistry::withNewItemIdentity(const ContentEntry& entry) const
{
    if (entry.typeId != QLatin1String("LED") && entry.typeId != QLatin1String("WEBIMAGE")) { return entry; }
    const std::unique_ptr<MeterItem> item(createMeterItem(entry, nullptr, ContentRenderMode::Validation));
    if (!item) { return entry; }
    if (auto* led = qobject_cast<LEDItem*>(item.get())) { led->setGuid(QUuid::createUuid()); }
    else if (auto* web = qobject_cast<WebImageItem*>(item.get())) { web->setGuid(QUuid::createUuid()); }
    else { return entry; }
    return captureMeterItem(*item, entry);
}

ContentEntry ContainerContentRegistry::captureMeterItem(const MeterItem& item, const ContentEntry& prior) const {
    ContentEntry entry = prior.id.isEmpty() ? item.property(kEntryProperty).value<ContentEntry>() : prior;
    const QString serialized = item.serialize();
    const auto* face=qobject_cast<const BarPresetItem*>(&item);
    const auto* composite=qobject_cast<const CompositePresetItem*>(&item);
    const auto* waveform=qobject_cast<const WaveformMeterItem*>(&item);
    if(waveform && entry.typeId.isEmpty()) { entry=makeEntry(waveform->typeId()); }
    if(waveform) { entry.config.insert("properties",waveform->configuration()); entry.config.insert("legacyRecord",serialized); entry.extensions.remove("unavailableReason"); }
    if (face && entry.typeId.isEmpty()) { entry=makeEntry(face->typeId()); entry.config.insert(QStringLiteral("legacyRecord"),serialized); }
    if(composite && entry.typeId.isEmpty()) { entry=makeEntry(composite->typeId()); entry.config.insert(QStringLiteral("legacyRecord"),serialized); }
    if (entry.typeId.isEmpty()) { entry = makeEntry(serialized.section(QLatin1Char('|'),0,0)); entry.config.insert(QStringLiteral("legacyRecord"), serialized); }
    if (entry.id.isEmpty()) { entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces); }
    if(face) { entry.config.insert(QStringLiteral("properties"),face->configuration()); entry.extensions.remove(QStringLiteral("unavailableReason")); }
    if(composite) { entry.config.insert(QStringLiteral("properties"),composite->savedConfiguration()); entry.extensions.remove(QStringLiteral("unavailableReason")); }
    auto baseline = allocate(entry.typeId);
    if (auto* web = qobject_cast<WebImageItem*>(baseline.get())) { web->setFetchEnabled(false); }
    if (!face && !composite && !waveform && baseline && baseline->deserialize(entry.config.value(QStringLiteral("legacyRecord")).toString())) {
        const QStringList before = baseline->serialize().split(QLatin1Char('|'));
        const QStringList after = serialized.split(QLatin1Char('|'));
        QJsonObject overrides = entry.config.value(QStringLiteral("overrides")).toObject();
        for (int i = 1; i < after.size(); ++i) {
            if (i >= before.size() || after[i] != before[i]) { overrides.insert(QString::number(i), after[i]); }
            else { overrides.remove(QString::number(i)); }
        }
        entry.config.insert(QStringLiteral("overrides"), overrides);
    }
    // Retain exact imported double geometry when the float-based renderer did
    // not edit it; hydration alone must not round the document coordinates.
    if(entry.canvasRect.isNull() || float(entry.canvasRect.x())!=item.x() || float(entry.canvasRect.y())!=item.y() || float(entry.canvasRect.width())!=item.itemWidth() || float(entry.canvasRect.height())!=item.itemHeight()) {
        entry.canvasRect = QRectF(item.x(),item.y(),item.itemWidth(),item.itemHeight());
    }
    entry.paintOrder = item.zOrder();
    if (!waveform) {
        entry.context.insert(QStringLiteral("bindingId"),item.bindingId());
        entry.context.insert(QStringLiteral("mmioGuid"),item.mmioGuid().toString(QUuid::WithoutBraces));
        entry.context.insert(QStringLiteral("mmioVariable"),item.mmioVariable());
        QJsonArray variables;
        int last = 0;
        for (int index = 1; index < MeterItem::kMaxMmioVariables; ++index) {
            if (!item.mmioGuid(index).isNull() || !item.mmioVariable(index).isEmpty()) { last = index; }
        }
        for (int index = 1; index <= last; ++index) {
            const QUuid guid = item.mmioGuid(index);
            variables.append(QJsonObject{{QStringLiteral("guid"), guid.isNull() ? QString() : guid.toString(QUuid::WithoutBraces)},
                                         {QStringLiteral("variable"), item.mmioVariable(index)}});
        }
        if (variables.isEmpty()) { entry.context.remove(QStringLiteral("mmioVariables")); }
        else { entry.context.insert(QStringLiteral("mmioVariables"), variables); }
    }
    entry.context.insert(QStringLiteral("stackSlot"),item.stackSlot());
    entry.context.insert(QStringLiteral("slotLocalY"),item.slotLocalY());
    entry.context.insert(QStringLiteral("slotLocalH"),item.slotLocalH());
    entry.context.insert(QStringLiteral("onlyWhenRx"),item.onlyWhenRx());
    entry.context.insert(QStringLiteral("onlyWhenTx"),item.onlyWhenTx());
    // Written only once the item's fade was set explicitly (button grids
    // and fade covers keep theirs in the record).
    if (item.hasExplicitFade()) {
        entry.context.insert(QLatin1String(ContentFade::kFadeOnRxKey),item.fadeOnRx());
        entry.context.insert(QLatin1String(ContentFade::kFadeOnTxKey),item.fadeOnTx());
    }
    entry.context.insert(QStringLiteral("displayGroup"),item.displayGroup());
    // Written only while the item holds a picked colour, so an item with
    // none saves exactly as before.
    const QStringList picked=item.userColourFields();
    if (picked.isEmpty()) { entry.context.remove(QLatin1String(ItemColourLook::kUserColoursKey)); }
    else { entry.context.insert(QLatin1String(ItemColourLook::kUserColoursKey),QJsonArray::fromStringList(picked)); }
    if (!face && !composite && !waveform && item.updateIntervalMs() > 0) { entry.context.insert(QStringLiteral("updateIntervalMs"),item.updateIntervalMs()); }
    else { entry.context.remove(QStringLiteral("updateIntervalMs")); }
    return entry;
}
} // namespace NereusSDR
