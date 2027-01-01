// src/gui/instruments/LongpathContent.cpp

// --- From src/gui/applets/BandwidthFilterApplet.cpp ---
// =================================================================
// src/gui/applets/BandwidthFilterApplet.cpp  (Longpath)
// =================================================================
//
// Longpath-original. Begruendung steht im Header.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-20 — Original fuer NereusSDR von Martin Fischer,
//                 KI-gestuetzt ueber Anthropic Claude (Cowork).
// =================================================================

// =================================================================
// src/gui/instruments/LongpathContent.cpp  (NereusSDR)
// =================================================================
//
// Ported from Longpath source (values only):
//   src/gui/applets/BandwidthFilterApplet.cpp (passband trace refresh
//   interval and sample density) at revision
//   551576e30c42731c6d51ce005c5f23ec38be391c,
//   https://github.com/oe5sos/Longpath, primary author Martin Fischer
//   (OE5SOS). The upstream banner is copied above.
//
//   Upstream source has no top-of-file copyright or GPL header; the
//   project-level LICENSE (GPLv3) applies.
//
//   Everything else is NereusSDR-original: the registry factories, the
//   slice and MeterPoller bindings, and traceFromRendered(), which reads
//   SpectrumWidget::renderedPixels() instead of Longpath's
//   SpectrumWidget::dbmOverRange().
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-26 - American spelling in the words shown. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-23 - The filter pane draws a CW passband around the dial
//                 (R-CW-24), following the mode and the CW pitch.
//                 Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                 Code.
//   2026-12-22 - Transverters (VHF0-VHF13): typed frequencies are checked
//                against the slice. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-14 - Retain detail and smooth pan fallback frames in the dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Recover the visible part of a filter when detail stops.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-12 - Passband properties and signed frequency editor.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 - Final review fix wave (I9): a new frequency instrument
//                 stores "tx" (the transmit slice); a record saved before
//                 the pick existed loads as "first", the first other slice
//                 it showed then (D5). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Picker names: Frequency, Custom frequency, Needle meter,
//                 Bar meter and Filter passband, listed under the
//                 "Longpath instruments" heading instead of a suffix.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-22 - The bandwidth pane's centre drag moves the passband with
//                 SliceModel::shiftFilter, which keeps its width at the
//                 filter limits (Thetis ConstrainFilter, filterShift true).
//                 J.J. Boyd (KG4VCF), with AI-assisted transformation via
//                 Claude Code.
//   2026-10-12 - Shared accessory display readings and independent legal
//                 marker / display scale by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-07 - Written for the workspace visual review by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - The frequency instrument's VFO row uses the slice
//                 letters. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-08 - Needles and bars register their context with the
//                 poller (MeterPoller::addReadingConsumer), so they read
//                 live without a Thetis meter face in the same context,
//                 and drop the old slice's value and peak when the slice
//                 behind the context changes.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - The frequency instrument refreshes the other slice and the
//                 active marker on every slice change; a no-meter reading on
//                 the secondary binding clears it; the upstream comment on
//                 the trace interval is copied to its constant.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Container Settings previews build the instruments inert
//                 (ContentRenderMode::Preview): no reading consumer, slice
//                 follower or trace timer, seeded once from the cached
//                 readings and the slice. A needle or bar's registration
//                 replay reaches that widget alone.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - The four types declare their editable properties for the
//                 Container Settings property editor (readings, frequency
//                 form, bar compact, filter label); the bar's compact form
//                 and the filter pane's label come from the entry config.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-20 - Frequency (Custom) registers beside Frequency (Longpath)
//                 and applies font size, colour, centering and the slice
//                 lines from the entry config. Brian Sutton,
//                 AI-assisted via xAI Grok.
//   2026-10-23 - The slice follower also rebinds when station ownership or
//                 the selected RX changes. A direct connection publishes the
//                 slice before the station adopts it, and that adoption does
//                 not emit activeSliceChanged when the slice is already
//                 active, so the frequency stayed on the empty reading.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-24 - The slice follower also rebinds when a remote window's
//                 slice access changes (Sources::watchSliceAccess), so a
//                 remote window's frequency shows its digits too.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - A needle or bar on reverse power takes the per-instance
//                 power scale and follows MainPowerMeter::scaleChanged, as
//                 forward power does. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-25 - The frequency types' second line shows the slice picked
//                 in "Second line" (secondSlice): the transmit slice by
//                 default, none, or Slice A to D; hidden when that slice is
//                 not open or is the item's own. It follows txSliceChanged.
//                 The Custom line toggles are named for slices.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - A needle or bar takes the VHF S9 rule from its entry's
//                 slice: Signal Peak and Signal Avg are raised 20 dB at or
//                 above 30 MHz (aboveS9Adjusted, AboveS9Frequency.h), so S9
//                 sits at -93 dBm there, as Thetis getPerc does. Max Bin
//                 and the TX readings are unchanged. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - The five types declare "Fade on RX" and "Fade on TX"
//                 (ContentFade::properties); the container host gives a
//                 row with either on its fade overlay. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - followAboveS9Frequency: the needle's slice following for
//                 the VHF S9 rule, for the added S-meter dial. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "models/MainPowerMeter.h"
#include "gui/instruments/PowerReadingDescriptor.h"
#include "gui/instruments/LongpathContent.h"

#include "models/FilterPresetStore.h"
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QSpinBox>
#include <QSignalBlocker>

#include "core/ControlRanges.h"
#include "core/SliceOwnership.h"
#include "gui/SpectrumWidget.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContentFade.h"
#include "gui/instruments/BarInstrument.h"
#include "gui/instruments/FrequencyInstrument.h"
#include "gui/instruments/NeedleInstrument.h"
#include "gui/instruments/ReadingSource.h"
#include "gui/meters/AboveS9Frequency.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterPoller.h"
#include "gui/widgets/BandwidthFilterPane.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QColor>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>

namespace NereusSDR::LongpathContent {

namespace {

// 20 Hz. Schneller waere Verschwendung: die Kurve dient dem
// Augenmass beim Kantenziehen, nicht der Signalsuche — dafuer
// ist der Panadapter da.
// [original inline comment from BandwidthFilterApplet.cpp:779-781]
// From Longpath src/gui/applets/BandwidthFilterApplet.cpp:783 [@551576e3]
constexpr int kTraceIntervalMs = 50;
// From Longpath src/gui/applets/BandwidthFilterApplet.cpp:835-837 [@551576e3]
constexpr int kTraceMinPoints = 64;
constexpr int kTraceMaxPoints = 400;
constexpr double kTraceDevicePxPerPoint = 12.0;

QString sliceLabel(const SliceModel* slice)
{
    if (!slice) { return QStringLiteral("RX"); }
    return QStringLiteral("RX %1").arg(QChar(QLatin1Char('A').unicode() + slice->sliceIndex()));
}

// Rebinds an instrument when the slice its context names may have
// changed (a slice opened or closed, the selected RX moved, or the
// station took the slice).
//
// Two parts: `bind` wires the instrument to its own slice and runs only
// when that slice changes; `refresh` covers what depends on the other
// slices and on which slice is active, and runs on every slice added,
// removed or made active, even when the own slice is unchanged.
//
// Ownership is separate from those three RadioModel signals. On a direct
// connection the slice is published while it is still unowned, and the
// station adopts it from its own sliceAdded slot. applyActiveSlices then
// sees the same active slice and emits nothing. The instrument has to
// ask for the slice again on SliceOwnership::activeChanged, or it stays
// on the empty reading. activeRxChanged covers a receive-focus move that
// does not change which slice is active.
//
// A remote window does not keep its own SliceOwnership. It finds its
// slice through the Core's slice access, whose entries arrive after the
// snapshot's slices, so it rebinds on that access too (watchSliceAccess).
class SliceFollower : public QObject {
public:
    SliceFollower(QWidget* owner, const Sources& sources, QJsonObject context)
        : QObject(owner), m_sources(sources), m_context(std::move(context))
    {
    }

    void start(std::function<void(SliceModel*)> bind,
               std::function<void(SliceModel*)> refresh = {})
    {
        m_bind = std::move(bind);
        m_refresh = std::move(refresh);
        if (RadioModel* radio = m_sources.radio) {
            connect(radio, &RadioModel::sliceAdded, this, [this](int) { rebind(); });
            connect(radio, &RadioModel::sliceRemoved, this, [this](int) { rebind(); });
            connect(radio, &RadioModel::activeSliceChanged, this, [this](int) { rebind(); });
            if (SliceOwnership* ownership = radio->sliceOwnership()) {
                connect(ownership, &SliceOwnership::activeChanged, this, [this] { rebind(); });
                connect(ownership, &SliceOwnership::activeRxChanged, this,
                        [this](const QByteArray&) { rebind(); });
            }
        }
        if (m_sources.watchSliceAccess) {
            m_sources.watchSliceAccess(this, [this] { rebind(); });
        }
        rebind();
    }

private:
    static void dropAll(QVector<QMetaObject::Connection>& connections)
    {
        for (const auto& c : std::as_const(connections)) { disconnect(c); }
        connections.clear();
    }

    void rebind()
    {
        SliceModel* slice = m_sources.sliceForContext ? m_sources.sliceForContext(m_context) : nullptr;
        if (slice != m_slice || !m_bound) {
            dropAll(m_connections);
            m_slice = slice;
            m_bound = true;
            m_bind(slice);
        }
        dropAll(m_refreshConnections);
        if (m_refresh) { m_refresh(slice); }
    }

public:
    // Runs the refresh again (the own slice is looked up too, as on any
    // slice change), for a change the three RadioModel signals do not
    // carry, such as the transmit slice moving.
    void refreshNow() { rebind(); }
    // A connection that belongs to the own-slice binding.
    void track(const QMetaObject::Connection& c) { m_connections.append(c); }
    // A connection that belongs to the refresh (other slice, active state).
    void trackRefresh(const QMetaObject::Connection& c) { m_refreshConnections.append(c); }

private:
    Sources m_sources;
    QJsonObject m_context;
    std::function<void(SliceModel*)> m_bind;
    std::function<void(SliceModel*)> m_refresh;
    QPointer<SliceModel> m_slice;
    QVector<QMetaObject::Connection> m_connections;
    QVector<QMetaObject::Connection> m_refreshConnections;
    bool m_bound = false;
};

// Whether the entry's second line follows the transmit slice ("tx", what
// a new instrument gets; absent or null also).
bool secondLineIsTxSlice(const QJsonObject& config)
{
    const QJsonValue pick = config.value(QLatin1String(kSecondSliceKey));
    return pick.isUndefined() || pick.isNull() || pick.toString() == QLatin1String(kSecondSliceTx);
}

// The slice the second line shows (config "secondSlice"): absent, the
// slice SliceModel::isTxSlice() marks (the arbiter's binding); "none",
// nothing; "A" to "D", the open slice with that letter. nullptr when that
// slice is not open or is the item's own slice, and when the item has no
// slice.
SliceModel* secondSlice(const Sources& sources, const SliceModel* slice, const QJsonObject& config)
{
    if (!sources.radio || !slice) { return nullptr; }
    // A record saved before the pick existed keeps what it showed then:
    // the first slice in RadioModel::slices() that is not this one.
    if (config.value(QLatin1String(kSecondSliceKey)).toString() == QLatin1String(kSecondSliceFirstOther)) {
        for (SliceModel* s : sources.radio->slices()) {
            if (s && s != slice) { return s; }
        }
        return nullptr;
    }
    const bool tx = secondLineIsTxSlice(config);
    const QString letter = tx ? QString() : config.value(QLatin1String(kSecondSliceKey)).toString();
    if (!tx && letter.size() != 1) { return nullptr; }
    for (SliceModel* s : sources.radio->slices()) {
        if (!s) { continue; }
        const bool picked = tx ? s->isTxSlice() : s->sliceLetter() == letter.at(0);
        if (picked) { return s == slice ? nullptr : s; }
    }
    return nullptr;
}

// An inert preview (ContentRenderMode::Preview) shows the slice behind its
// context once and follows nothing.
SliceModel* sliceNow(const Sources& sources, const QJsonObject& context)
{
    return sources.sliceForContext ? sources.sliceForContext(context) : nullptr;
}

QWidget* makeFrequency(const ContentEntry& entry, QWidget* parent, const Sources& sources, bool preview)
{
    auto* w = new FrequencyInstrument(parent);
    const QString form = entry.config.value(QLatin1String(kFormKey)).toString();
    if (form == QLatin1String("bandStrip")) { w->setForm(FrequencyInstrument::Form::BandStrip); }
    else if (form == QLatin1String("flatArc")) { w->setForm(FrequencyInstrument::Form::FlatArc); }
    QPointer<FrequencyInstrument> guard(w);
    // Frequency (Custom)'s line toggles; hiding through a toggle wins
    // over the second-line pick. Absent keys show both lines.
    const bool custom = entry.typeId == QLatin1String(kFrequencyCustomType);
    const bool showOwn = !custom || entry.config.value(QLatin1String(kShowOwnKey)).toBool(true);
    const bool showOther = !custom || entry.config.value(QLatin1String(kShowOtherKey)).toBool(true);
    const QJsonObject config = entry.config;
    SliceFollower* follower = preview ? nullptr : new SliceFollower(w, sources, entry.context);
    auto bind = [guard, follower](SliceModel* slice) {
        if (!guard) { return; }
        guard->setFrequency(slice ? slice->frequency() : 0.0);
        if (!slice || !follower) { return; }
        follower->track(QObject::connect(slice, &SliceModel::frequencyChanged, guard, [guard](double hz) {
            if (guard) { guard->setFrequency(hz); }
        }));
        // The operator's own edit: the slice's existing setter, the same
        // path the VFO flag uses (MainWindow, VfoWidget::frequencyChanged).
        QPointer<SliceModel> target(slice);
        guard->setTuningCheck([target](double hz) {
            return target && target->limitReceiveFrequencyHz(hz, 0.0) == hz;
        });
        follower->track(QObject::connect(guard, &FrequencyInstrument::frequencyEdited, slice, [target](double hz) {
            if (target) { target->setFrequency(hz); }
        }));
    };
    auto refresh = [guard, follower, sources, config, showOwn, showOther](SliceModel* slice) {
        if (!guard) { return; }
        SliceModel* other = secondSlice(sources, slice, config);
        guard->setOtherFrequency(other ? other->frequency() : 0.0);
        // The bound slice's own letter first, then the second line's.
        // "Second" is secondSlice(): the transmit slice by default, or the
        // slice the entry picks. With no second slice the line is hidden;
        // its letter stays B for slice A and A otherwise (no slice keeps
        // upstream "A"/"B").
        const QChar own = slice ? slice->sliceLetter() : QLatin1Char('A');
        const QChar fallbackOther = own == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
        guard->setSliceLetters(own, other ? other->sliceLetter() : fallbackOther);
        // The active marker compares this slice with the slice shown.
        guard->setActiveIsThis(!slice || slice->isActiveSlice() || !other || !other->isActiveSlice());
        guard->setSliceLinesVisible(showOwn, showOther && other != nullptr);
        if (!follower) { return; }
        if (slice && other) {
            follower->trackRefresh(QObject::connect(other, &SliceModel::frequencyChanged, guard, [guard](double hz) {
                if (guard) { guard->setOtherFrequency(hz); }
            }));
        }
        // The transmit slice moves without a slice being added, removed
        // or made active; slice add and remove already refresh.
        if (sources.radio && secondLineIsTxSlice(config)) {
            for (SliceModel* s : sources.radio->slices()) {
                if (!s) { continue; }
                follower->trackRefresh(QObject::connect(s, &SliceModel::txSliceChanged, follower,
                                                        [follower](bool) { follower->refreshNow(); }));
            }
        }
    };
    if (follower) {
        follower->start(bind, refresh);
    } else {
        SliceModel* slice = sliceNow(sources, entry.context);
        bind(slice);
        refresh(slice);
    }
    return w;
}

// Frequency (Custom). Absent keys are the defaults: 26 px, locked to
// that size, the amber reading colour, top-left. The slice line toggles
// are applied with the second-line pick in makeFrequency's refresh.
void applyFrequencyDisplay(FrequencyInstrument* frequency, const QJsonObject& config)
{
    const int fontPx = config.value(QLatin1String(kFontSizeKey)).toInt(26);
    const bool fit = config.value(QLatin1String(kFitWidthKey)).toBool(false);
    frequency->setDigitFont(fontPx, fit);
    const QString hex = config.value(QLatin1String(kFontColorKey)).toString();
    if (!hex.isEmpty()) {
        const QColor color(hex);
        if (color.isValid()) {
            frequency->setDigitColor(color);
        }
    }
    if (config.value(QLatin1String(kCenterKey)).toBool(false)) {
        frequency->setContentCentered(true);
    }
}

QWidget* makeFrequencyCustom(const ContentEntry& entry, QWidget* parent, const Sources& sources, bool preview)
{
    QWidget* widget = makeFrequency(entry, parent, sources, preview);
    if (auto* frequency = qobject_cast<FrequencyInstrument*>(widget)) {
        applyFrequencyDisplay(frequency, entry.config);
    }
    return widget;
}

// Task 5b: the poller reads this widget's context on its own timer frame,
// whether or not a MeterWidget shares the context. Called on creation; the
// container host builds a new widget when the source or binding changes,
// and the old one's destruction drops its registration.
// The registration replays the cached readings to this widget alone
// (`replay`), so a sibling on the same context keeps its value and peak.
void registerReadings(MeterPoller* poller, QWidget* widget, const QJsonObject& context,
                      int primary, int secondary, const std::function<void(int, double)>& replay)
{
    QList<int> bindings{primary};
    if (secondary >= 0 && secondary != primary) { bindings.append(secondary); }
    poller->addReadingConsumer(widget, context, bindings, replay);
}

// The readings a needle or bar can show (those with a scale), for the
// property editor; one NereusSDR has no producer for is listed, disabled.
QVector<ContentPropertyChoice> readingChoices(bool withNone)
{
    QVector<ContentPropertyChoice> out;
    if (withNone) {
        out.append({QObject::tr("None"), QJsonValue(QJsonValue::Null), true, {}});
    }
    for (const ReadingDescriptor* d : readingsWithScale()) {
        out.append({d->label, d->bindingId, d->available,
                    d->available ? QString() : QObject::tr("NereusSDR has no source for this reading")});
    }
    return out;
}

QVector<ContentProperty> meterProperties(const QString& typeId)
{
    ContentProperty primary;
    primary.key = QLatin1String(kBindingKey);
    primary.label = QObject::tr("Reading");
    primary.kind = ContentProperty::Kind::Reading;
    primary.choices = readingChoices(false);
    primary.effectiveDefault = [typeId](const QJsonObject& config) -> QJsonValue {
        return primaryBinding(typeId, config);
    };
    ContentProperty secondary;
    secondary.key = QLatin1String(kSecondaryKey);
    secondary.label = typeId == QLatin1String(kBarType) ? QObject::tr("Second reading (second trough)")
                                                         : QObject::tr("Second reading (second pointer)");
    secondary.kind = ContentProperty::Kind::Reading;
    secondary.choices = readingChoices(true);
    secondary.defaultValue = QJsonValue(QJsonValue::Null);
    QVector<ContentProperty> out{primary, secondary};
    if (typeId == QLatin1String(kBarType)) {
        ContentProperty compact;
        compact.key = QLatin1String(kCompactKey);
        compact.label = QObject::tr("Compact (no footer)");
        compact.kind = ContentProperty::Kind::Toggle;
        compact.defaultValue = true;
        out.append(compact);
    }
    out += ContentFade::properties();
    return out;
}

// The rows both frequency types share; each appends the fade toggles last.
QVector<ContentProperty> frequencyBaseProperties()
{
    ContentProperty form;
    form.key = QLatin1String(kFormKey);
    form.label = QObject::tr("Form");
    form.kind = ContentProperty::Kind::Choice;
    form.choices = {{QObject::tr("Number only"), QStringLiteral("numberOnly"), true, {}},
                    {QObject::tr("Band strip"), QStringLiteral("bandStrip"), true, {}},
                    {QObject::tr("Flat arc"), QStringLiteral("flatArc"), true, {}}};
    form.defaultValue = QStringLiteral("numberOnly");

    // The slice the second line shows. The transmit slice is the default
    // and is stored as "tx"; "First other slice" is what a record saved
    // before the pick existed shows.
    ContentProperty second;
    second.key = QLatin1String(kSecondSliceKey);
    second.label = QObject::tr("Second line");
    second.kind = ContentProperty::Kind::Choice;
    second.choices = {{QObject::tr("Transmit slice"), QString::fromLatin1(kSecondSliceTx), true, {}},
                      {QObject::tr("First other slice"), QString::fromLatin1(kSecondSliceFirstOther), true, {}},
                      {QObject::tr("None"), QStringLiteral("none"), true, {}},
                      {QObject::tr("Slice A"), QStringLiteral("A"), true, {}},
                      {QObject::tr("Slice B"), QStringLiteral("B"), true, {}},
                      {QObject::tr("Slice C"), QStringLiteral("C"), true, {}},
                      {QObject::tr("Slice D"), QStringLiteral("D"), true, {}}};
    second.defaultValue = QString::fromLatin1(kSecondSliceTx);
    return {form, second};
}

QVector<ContentProperty> frequencyProperties()
{
    return frequencyBaseProperties() + ContentFade::properties();
}

QVector<ContentProperty> frequencyDisplayProperties()
{
    QVector<ContentProperty> out = frequencyBaseProperties();

    ContentProperty size;
    size.key = QLatin1String(kFontSizeKey);
    size.label = QObject::tr("Font size");
    size.kind = ContentProperty::Kind::Integer;
    size.minimum = 12;
    size.maximum = 160;
    size.suffix = QObject::tr(" px");
    size.defaultValue = 26;

    ContentProperty fit;
    fit.key = QLatin1String(kFitWidthKey);
    fit.label = QObject::tr("Fit font to the width");
    fit.kind = ContentProperty::Kind::Toggle;
    fit.defaultValue = false;

    ContentProperty color;
    color.key = QLatin1String(kFontColorKey);
    color.label = QObject::tr("Font color");
    color.kind = ContentProperty::Kind::Color;
    color.defaultValue = QStringLiteral("#d8a55f");

    ContentProperty center;
    center.key = QLatin1String(kCenterKey);
    center.label = QObject::tr("Center in the box");
    center.kind = ContentProperty::Kind::Toggle;
    center.defaultValue = false;

    ContentProperty own;
    own.key = QLatin1String(kShowOwnKey);
    own.label = QObject::tr("Show this slice's line");
    own.kind = ContentProperty::Kind::Toggle;
    own.defaultValue = true;

    ContentProperty other;
    other.key = QLatin1String(kShowOtherKey);
    other.label = QObject::tr("Show the second line");
    other.kind = ContentProperty::Kind::Toggle;
    other.defaultValue = true;

    out << size << fit << color << center << own << other;
    out += ContentFade::properties();
    return out;
}

QVector<ContentProperty> filterProperties()
{
    ContentProperty label;
    label.key = QLatin1String(kLabelKey);
    label.label = QObject::tr("Label");
    label.kind = ContentProperty::Kind::Text;
    label.placeholder = QObject::tr("The source slice, for example RX A");
    ContentProperty response;
    response.key = QStringLiteral("showFilterShape");
    response.label = QObject::tr("Show WDSP filter shape (0 to −120 dB)");
    response.kind = ContentProperty::Kind::Toggle;
    response.defaultValue = false;
    ContentProperty span;
    span.key = QStringLiteral("spanHz");
    span.label = QObject::tr("Display span (Hz)");
    span.kind = ContentProperty::Kind::Integer;
    span.minimum = 2000;
    span.maximum = 20000;
    span.defaultValue = 10000;
    return QVector<ContentProperty>{label, response, span} + ContentFade::properties();
}

// Longpath BandwidthFilterApplet.cpp:368-410 anchors SSB width at the last
// edited cutoff. Use signed RF offsets and the slice's own mode limits here.
void editPassband(BandwidthFilterPane* pane, SliceModel* slice, RadioModel* radio)
{
    auto* popup = new QDialog(pane, Qt::Popup);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    auto* form = new QFormLayout(popup);
    auto* presets = new QComboBox(popup);
    presets->setPlaceholderText(QObject::tr("Custom"));
    if (radio && radio->filterPresetStore()) {
        const auto choices = radio->filterPresetStore()->presetsForMode(slice->dspMode());
        for (const auto& preset : choices) {
            if (preset.name.isEmpty() || preset.high <= preset.low) { continue; }
            presets->addItem(QObject::tr("%1 · %2 Hz").arg(preset.name).arg(preset.high - preset.low),
                             QPoint(preset.low, preset.high));
        }
    }
    form->addRow(QObject::tr("Preset"), presets);
    presets->setEnabled(presets->count() > 0);
    const auto field = [popup, form](const QString& name, int minimum, int maximum) {
        auto* box = new QSpinBox(popup);
        box->setRange(minimum, maximum);
        box->setKeyboardTracking(false);
        box->setSuffix(QObject::tr(" Hz"));
        form->addRow(name, box);
        return box;
    };
    constexpr int kLimit = SliceModel::kMaxFilterWidthHz;
    auto* low = field(QObject::tr("Low"), -kLimit, kLimit);
    auto* width = field(QObject::tr("Width"), SliceModel::kMinFilterWidthHz, 2 * kLimit);
    auto* high = field(QObject::tr("High"), -kLimit, kLimit);
    auto* centre = field(QObject::tr("Center"), -kLimit, kLimit);
    const auto refresh = [=]() {
        const QSignalBlocker a(low), b(width), c(high), d(centre);
        const int left = slice->filterLow();
        const int right = slice->filterHigh();
        const int span = right - left;
        const int middle = left + span / 2;
        // FM is exempt from the normal shift and width caps. A displayed
        // edge must never be clipped and then reused as a narrower filter.
        low->setRange(qMin(-kLimit, left), qMax(kLimit, left));
        high->setRange(qMin(-kLimit, right), qMax(kLimit, right));
        width->setMaximum(qMax(2 * kLimit, span));
        centre->setRange(qMin(-kLimit, middle), qMax(kLimit, middle));
        low->setValue(left);
        high->setValue(right);
        width->setValue(span);
        centre->setValue(middle);
        presets->setCurrentIndex(presets->findData(QPoint(left, right)));
    };
    refresh();
    QObject::connect(presets, &QComboBox::activated, slice, [=](int index) {
        const QPoint edges = presets->itemData(index).toPoint();
        slice->setFilter(edges.x(), edges.y());
        refresh();
    });
    QObject::connect(slice, &SliceModel::dspModeChanged, popup, &QDialog::close);
    QObject::connect(slice, &QObject::destroyed, popup, &QDialog::close);
    QObject::connect(pane, &BandwidthFilterPane::sourceSliceChanged, popup, &QDialog::close);
    QObject::connect(slice, &SliceModel::filterChanged, popup, refresh);
    const auto anchorLow = std::make_shared<bool>(slice->dspMode() != DSPMode::LSB);
    QObject::connect(low, &QSpinBox::valueChanged, slice, [=](int value) {
        *anchorLow = true;
        slice->setFilter(qMin(value, high->value() - SliceModel::kMinFilterWidthHz), high->value());
        refresh();
    });
    QObject::connect(high, &QSpinBox::valueChanged, slice, [=](int value) {
        *anchorLow = false;
        slice->setFilter(low->value(), qMax(value, low->value() + SliceModel::kMinFilterWidthHz));
        refresh();
    });
    QObject::connect(width, &QSpinBox::valueChanged, slice, [=](int value) {
        const DSPMode mode = slice->dspMode();
        int left = centre->value() - value / 2;
        if (mode == DSPMode::LSB || mode == DSPMode::USB) {
            left = *anchorLow ? low->value() : high->value() - value;
        }
        slice->shiftFilter(left, left + value);
        refresh();
    });
    QObject::connect(centre, &QSpinBox::valueChanged, slice, [=](int value) {
        const int span = slice->filterHigh() - slice->filterLow();
        const int left = value - span / 2;
        slice->shiftFilter(left, left + span);
        refresh();
    });
    popup->move(pane->mapToGlobal(pane->rect().center()) - QPoint(popup->sizeHint().width() / 2, 0));
    popup->show();
}

} // namespace

int primaryBinding(const QString& typeId, const QJsonObject& config)
{
    const QJsonValue explicitBinding = config.value(QLatin1String(kBindingKey));
    if (explicitBinding.isDouble()) { return explicitBinding.toInt(); }
    if (typeId == QLatin1String(kBarType)) { return MeterBinding::TxSwr; }
    if (config.value(QLatin1String(kDirectionKey)).toString() == QLatin1String("tx")) { return MeterBinding::TxPower; }
    return MeterBinding::SignalPeak;
}

QVector<float> traceFromRendered(const QVector<float>& pixels, double centreHz,
                                 double bandwidthHz, double lowHz, double highHz,
                                 int points)
{
    if (pixels.size() < 2 || bandwidthHz <= 0.0 || points < 2 || highHz <= lowHz) { return {}; }
    const double startHz = centreHz - bandwidthHz / 2.0;
    const double stopHz = centreHz + bandwidthHz / 2.0;
    if (lowHz < startHz || highHz > stopHz) { return {}; }
    const double pxPerHz = pixels.size() / bandwidthHz;
    const int last = int(pixels.size()) - 1;
    QVector<float> out(points);
    const double step = (highHz - lowHz) / points;
    for (int i = 0; i < points; ++i) {
        const double a = lowHz + step * i;
        const double b = a + step;
        const int p0 = std::clamp(int(std::floor((a - startHz) * pxPerHz)), 0, last);
        const int p1 = std::clamp(int(std::ceil((b - startHz) * pxPerHz)) - 1, p0, last);
        float peak = -std::numeric_limits<float>::infinity();
        for (int p = p0; p <= p1; ++p) { peak = std::max(peak, pixels.at(p)); }
        out[i] = peak;
    }
    return out;
}

void registerAll(ContainerContentRegistry& registry, const Sources& sources)
{
    registry.registerWidgetFactory(QLatin1String(kFrequencyType),
        {QLatin1String(kFrequencyType), QStringLiteral("Frequency"), false, true, {}},
        [sources](const ContentEntry& entry, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            return makeFrequency(entry, parent, sources, mode == ContentRenderMode::Preview);
        },
        frequencyProperties());

    registry.registerWidgetFactory(QLatin1String(kFrequencyCustomType),
        {QLatin1String(kFrequencyCustomType), QStringLiteral("Custom frequency"), false, true, {}},
        [sources](const ContentEntry& entry, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            return makeFrequencyCustom(entry, parent, sources, mode == ContentRenderMode::Preview);
        },
        frequencyDisplayProperties());

    const auto meterFactory = [sources](const ContentEntry& entry, QWidget* parent,
                                        ContentRenderMode mode) -> QWidget* {
        const int primary = primaryBinding(entry.typeId, entry.config);
        const QJsonValue secondaryValue = entry.config.value(QLatin1String(kSecondaryKey));
        const int secondary = secondaryValue.isDouble() ? secondaryValue.toInt() : -1;
        const ReadingDescriptor* descriptor = readingFor(primary);
        const bool available = descriptor && descriptor->available;
        QWidget* widget = nullptr;
        std::function<void(int, double)> onReading;
        // The poller's reason the primary reading is unavailable (a Core
        // that does not send it, no transmit source): no value, as a
        // MeterWidget shows the binding disabled.
        auto unavailable = std::make_shared<bool>(false);
        // Whether the entry's slice is at or above the S9 frequency (30 MHz).
        // There Thetis raises Signal Strength and Avg Signal Strength by
        // 20 dB before it positions them (getPerc, MeterManager.cs:41049-41052
        // [v2.10.3.15]), so S9 reads at -93 dBm; aboveS9Adjusted leaves every
        // other reading as it is. Set from the slice below, before any
        // reading arrives.
        auto aboveS9 = std::make_shared<bool>(false);
        if (entry.typeId == QLatin1String(kBarType)) {
            auto owned = std::make_unique<BarInstrument>(parent);
            owned->setCompact(entry.config.value(QLatin1String(kCompactKey)).toBool(true));
            if (!owned->setPrimary(primary)) { return nullptr; }
            BarInstrument* bar = owned.release();
            if (secondary >= 0) { bar->setSecondary(secondary); }
            QPointer<BarInstrument> guard(bar);
            onReading = [guard, primary, unavailable, aboveS9](int binding, double value) {
                if (!guard) { return; }
                if (isNoMeterReading(value) || (binding == primary && *unavailable)) {
                    if (binding == primary) { guard->clearValue(); }
                    else { guard->clearSecondValue(); }
                    return;
                }
                guard->onReading(binding, aboveS9Adjusted(binding, value, *aboveS9));
            };
            widget = bar;
        } else {
            auto owned = std::make_unique<NeedleInstrument>(parent);
            if (!owned->setPrimary(primary)) { return nullptr; }
            NeedleInstrument* needle = owned.release();
            if (secondary >= 0) { needle->setSecondary(secondary); }
            // No reading yet: offline until the first one arrives, and for
            // good when NereusSDR has no producer for the reading.
            needle->setOffline(true);
            QPointer<NeedleInstrument> guard(needle);
            onReading = [guard, primary, available, unavailable, aboveS9](int binding, double value) {
                if (!guard) { return; }
                if (isNoMeterReading(value) || (binding == primary && *unavailable)) {
                    if (binding == primary) { guard->clearValue(); guard->setOffline(true); }
                    else { guard->clearSecondValue(); }
                    return;
                }
                guard->onReading(binding, aboveS9Adjusted(binding, value, *aboveS9));
                if (binding == primary && available) { guard->setOffline(false); }
            };
            widget = needle;
        }
        // Per-model or amplifier scale belongs to this instance, not the
        // fixed descriptor table. Keep its binding and current value intact.
        // Reverse power shares it: Thetis draws it on the forward power
        // bar's scale (AddREVPWRBar calls AddPWRBar).
        if ((primary == MeterBinding::TxPower || primary == MeterBinding::TxReversePower) && sources.radio) {
            MainPowerMeter* meter = sources.radio->mainPowerMeter();
            const auto scale = [widget, meter, descriptor] {
                ReadingDescriptor d = powerReadingDescriptor(meter->visualLimitW(), meter->scaleTopW());
                d.bindingId = descriptor->bindingId;
                d.label = descriptor->label;
                if (auto* bar = qobject_cast<BarInstrument*>(widget)) { bar->setPrimaryScale(d); }
                if (auto* needle = qobject_cast<NeedleInstrument*>(widget)) { needle->setPrimaryScale(d); }
            };
            scale();
            if (mode != ContentRenderMode::Preview) {
                QObject::connect(meter, &MainPowerMeter::scaleChanged, widget, scale);
            }
        }
        widget->setProperty("longpathPrimaryBinding", primary);
        // The S9 rule follows the entry's slice: its band changes take
        // effect on the next reading, and a Follow selected RX entry moves
        // to the newly selected slice. An inert preview reads the slice once.
        if (mode == ContentRenderMode::Preview) {
            SliceModel* slice = sliceNow(sources, entry.context);
            *aboveS9 = slice && isAboveS9Frequency(slice->frequency());
        } else {
            auto* follower = new SliceFollower(widget, sources, entry.context);
            follower->start([follower, aboveS9](SliceModel* slice) {
                *aboveS9 = slice && isAboveS9Frequency(slice->frequency());
                if (!slice) { return; }
                follower->track(QObject::connect(slice, &SliceModel::frequencyChanged, follower,
                                                 [aboveS9](double hz) { *aboveS9 = isAboveS9Frequency(hz); }));
            });
        }
        if (sources.poller && available && mode == ContentRenderMode::Preview) {
            // Inert preview: the cached readings once, nothing registered.
            *unavailable = !sources.poller->bindingUnavailableReason(primary).isEmpty();
            for (int binding : {primary, secondary}) {
                if (binding < 0) { continue; }
                if (const std::optional<double> value = sources.poller->cachedReading(entry.context, binding)) {
                    onReading(binding, *value);
                }
            }
        } else if (sources.poller && available) {
            const QJsonObject context = entry.context;
            QObject::connect(sources.poller, &MeterPoller::readingUpdated, widget,
                [onReading, context, primary, secondary](const QJsonObject& from, int binding, double value) {
                    if (from != context || (binding != primary && binding != secondary)) { return; }
                    onReading(binding, value);
                });
            *unavailable = !sources.poller->bindingUnavailableReason(primary).isEmpty();
            QObject::connect(sources.poller, &MeterPoller::bindingAvailabilityChanged, widget,
                [onReading, unavailable, primary](int binding, const QString& reason) {
                    if (binding != primary) { return; }
                    *unavailable = !reason.isEmpty();
                    if (*unavailable) { onReading(primary, kNoMeterReadingDbm); }
                });
            // The slice behind the context changed: the old slice's value and
            // peak no longer apply, as MeterPoller::synchronizeRxSource resets
            // a target (MeterWidget::resetRxSource) on the same check.
            QObject::connect(sources.poller, &MeterPoller::rxSourceChanged, widget,
                [onReading, context, primary](const QJsonObject& from) {
                    if (from == context) { onReading(primary, kNoMeterReadingDbm); }
                });
            registerReadings(sources.poller, widget, context, primary, secondary, onReading);
        }
        return widget;
    };
    registry.registerWidgetFactory(QLatin1String(kNeedleType),
        {QLatin1String(kNeedleType), QStringLiteral("Needle meter"), false, true, {}},
        meterFactory, meterProperties(QLatin1String(kNeedleType)));
    registry.registerWidgetFactory(QLatin1String(kBarType),
        {QLatin1String(kBarType), QStringLiteral("Bar meter"), false, true, {}},
        meterFactory, meterProperties(QLatin1String(kBarType)));

    registry.registerWidgetFactory(QLatin1String(kFilterType),
        {QLatin1String(kFilterType), QStringLiteral("Filter passband"), false, true, {}},
        [sources](const ContentEntry& entry, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            auto* pane = new BandwidthFilterPane(parent);
            pane->setSpan(entry.config.value(QStringLiteral("spanHz")).toInt(10000));
            pane->setShowResponse(entry.config.value(QStringLiteral("showFilterShape")).toBool());
            pane->setToolTip(QObject::tr("Drag the edges or passband. Double-click to edit low, width, high and center in Hz."));
            QPointer<BandwidthFilterPane> guard(pane);
            auto slicePtr = std::make_shared<QPointer<SliceModel>>();
            const bool preview = mode == ContentRenderMode::Preview;
            SliceFollower* follower = preview ? nullptr : new SliceFollower(pane, sources, entry.context);
            const QString label = entry.config.value(QLatin1String(kLabelKey)).toString();
            auto bind = [guard, follower, slicePtr, label, radio = sources.radio](SliceModel* slice) {
                if (!guard) { return; }
                *slicePtr = slice;
                guard->setSourceSlice(slice && follower ? slice->sliceIndex() : -1);
                guard->setLabel(label.isEmpty() ? sliceLabel(slice) : label);
                guard->setHasFrequency(slice != nullptr);
                guard->setTrace({});
                if (!slice) { return; }
                guard->setAccent(QColor::fromRgb(ControlRanges::sliceColour(slice->sliceIndex())));
                guard->setVfoFrequency(slice->frequency());
                guard->setPassbandOffset(qRound(slice->cwShiftHz()));  // R-CW-24
                guard->setFilter(slice->filterLow(), slice->filterHigh());
                if (!follower) { return; }
                const auto followShift = [guard, slicePtr]() {
                    if (guard && *slicePtr) { guard->setPassbandOffset(qRound((*slicePtr)->cwShiftHz())); }
                };
                follower->track(QObject::connect(slice, &SliceModel::dspModeChanged, guard, followShift));
                if (radio) {
                    follower->track(QObject::connect(radio, &RadioModel::cwPitchChanged, guard, followShift));
                }
                follower->track(QObject::connect(slice, &SliceModel::frequencyChanged, guard, [guard](double hz) {
                    if (guard) { guard->setVfoFrequency(hz); }
                }));
                follower->track(QObject::connect(slice, &SliceModel::filterChanged, guard, [guard](int low, int high) {
                    if (guard) { guard->setFilter(low, high); }
                }));
                follower->track(QObject::connect(guard, &BandwidthFilterPane::editRequested, slice, [guard, slice, radio]() {
                    if (guard) { editPassband(guard, slice, radio); }
                }));
                // The operator's own drag: the slice's existing setter.
                QPointer<SliceModel> target(slice);
                follower->track(QObject::connect(guard, &BandwidthFilterPane::filterChanged, slice, [target](int low, int high) {
                    if (target) { target->setFilter(low, high); }
                }));
                follower->track(QObject::connect(guard, &BandwidthFilterPane::filterCentreChanged, slice, [target](int centre) {
                    if (!target) { return; }
                    const int width = target->filterHigh() - target->filterLow();
                    // The whole passband moves: shiftFilter keeps its width at a
                    // limit, as Thetis's whole-filter drag does (console.cs:50630-50636
                    // [v2.10.3.15]).
                    target->shiftFilter(centre - width / 2, centre - width / 2 + width);
                }));
            };
            if (preview) {
                // Inert preview: the slice once, no trace timer.
                bind(sliceNow(sources, entry.context));
                return pane;
            }
            follower->start(bind);

            // From Longpath src/gui/applets/BandwidthFilterApplet.cpp:779-837 [@551576e3]
            // 20 Hz. Schneller waere Verschwendung: die Kurve dient dem
            // Augenmass beim Kantenziehen, nicht der Signalsuche — dafuer
            // ist der Panadapter da.
            auto* timer = new QTimer(pane);
            timer->setInterval(kTraceIntervalMs);
            QObject::connect(timer, &QTimer::timeout, pane, [guard, slicePtr, sources]() {
                if (!guard || !guard->isVisible() || guard->hasFreshMiniTrace()) { return; }
                if (guard->hasMiniTrace()) { guard->setMiniTrace({}, 0, 0); }
                SliceModel* s = slicePtr->data();
                SpectrumWidget* pan = (s && sources.spectrumForSlice) ? sources.spectrumForSlice(s) : nullptr;
                const double f = s ? s->frequency() : 0.0;
                if (!pan || f <= 0.0) { guard->setTrace({}); return; }
                const double half = guard->spanHz() / 2.0;
                // ── Eine Stuetzstelle je ZWOELF Bildpunkte ────────
                //
                // Hier stand "je zwei Bildpunkte" — und genau daraus
                // kam die Unruhe, die der Betreiber mit "extrem
                // unruhig" beschrieben hat.
                //
                // Auf seinen OpenHPSDR-Bildern vom 2026-08-23 zaehlt
                // man im Rauschbereich Zacken von rund zwoelf
                // Bildpunkten Abstand: die Vorlage tastet GROB ab und
                // verbindet die Punkte gerade. Bei uns lagen die
                // Punkte sechsmal dichter, also lag zwischen zwei
                // Zacken kaum ein Pixel — aus der Kurve wurde ein
                // flimmerndes Band.
                //
                // Die Spitzen gehen dabei nicht verloren: die Quelle
                // nimmt je Eimer das MAXIMUM, ein Traeger bleibt also
                // in voller Hoehe stehen, nur eben als eine Zacke
                // statt als sechs.
                //
                // ── Zwoelf BILDSCHIRMpunkte, nicht zwoelf Qt-Punkte ──
                //
                // Der Betreiber am 2026-09-17: "der bandfilter könnte
                // noch genauer und besser sein."
                //
                // Die zwoelf waren von seinen OpenHPSDR-Bildern
                // abgezaehlt — Bildschirmpunkte. `pane->width()` zaehlt
                // aber Qt-Punkte, und auf seinem Retina-Schirm ist
                // jeder davon zwei Bildschirmpunkte. Unsere
                // Stuetzstellen lagen also doppelt so weit auseinander
                // wie die der Vorlage: 51 Stueck auf 620 Qt-Punkten,
                // eine je 196 Hz bei 10 kHz Spanne — ein Sprechsignal
                // von 2,8 kHz bestand aus vierzehn Punkten. Jetzt in
                // Bildschirmpunkten gerechnet: derselbe Abstand wie in
                // der Vorlage, auf Retina doppelt so viele Stellen,
                // auf einem 1:1-Schirm unveraendert. Dieselbe
                // Korrektur, die der Panadapter am 2026-08-26 fuer
                // seine Abtastbreite bekommen hat (displayWidth in
                // Geraetepunkten, SpectrumWidget::pushSpectrum).
                //
                // Untergrenze 64 statt 48, Obergrenze 400 statt 200 —
                // die alten Deckel waren fuer die halbe Dichte gesetzt.
                const qreal dpr = guard->devicePixelRatioF();
                const int pts = qBound(
                    kTraceMinPoints, static_cast<int>(std::lround(guard->width() * dpr / kTraceDevicePxPerPoint)),
                    kTraceMaxPoints);
                // Keep the filter axis fixed when the main pan is zoomed or
                // off-centre. Only draw the frequency interval we can sample.
                const double centre = pan->centerFrequency();
                const double width = pan->bandwidth();
                const double low = std::max(f - half, centre - width / 2.0);
                const double high = std::min(f + half, centre + width / 2.0);
                if (high <= low || !std::isfinite(centre) || !std::isfinite(width)) {
                    guard->setTrace({});
                    return;
                }
                const double left = (low - (f - half)) / guard->spanHz();
                const double right = (high - (f - half)) / guard->spanHz();
                // The original density was for a coarse overview. A zoomed
                // pan has real detail available even in a small dock. Keep
                // the peaks up to the existing trace geometry limit.
                const QVector<float>& pixels = pan->renderedPixels();
                const int available = qRound(pixels.size() * ((high - low) / width));
                const int minimum = std::max(2, qRound(pts * (right - left)));
                const int count = qBound(minimum, available, kTraceMaxPoints);
                guard->setTrace(traceFromRendered(pixels, centre, width, low, high, count),
                                left, right);
            });
            timer->start();
            return pane;
        },
        filterProperties());
}

void followAboveS9Frequency(QWidget* owner, const Sources& sources, const QJsonObject& context,
                            bool preview, const std::function<void(bool above)>& changed)
{
    if (preview) {
        SliceModel* slice = sliceNow(sources, context);
        changed(slice && isAboveS9Frequency(slice->frequency()));
        return;
    }
    auto* follower = new SliceFollower(owner, sources, context);
    follower->start([follower, changed](SliceModel* slice) {
        changed(slice && isAboveS9Frequency(slice->frequency()));
        if (!slice) { return; }
        follower->track(QObject::connect(slice, &SliceModel::frequencyChanged, follower,
                                         [changed](double hz) { changed(isAboveS9Frequency(hz)); }));
    });
}

} // namespace NereusSDR::LongpathContent
