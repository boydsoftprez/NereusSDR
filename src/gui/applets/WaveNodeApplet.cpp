// NereusSDR-original: the native WaveNode panel.
// See WaveNodeApplet.h for why this replaced the imported Thetis canvas.

#include "WaveNodeApplet.h"
#include "WaveNodeItemsDialog.h"
#include "WaveNodeSwrTest.h"

#include "core/AppSettings.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ThetisContainerFile.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/TextOverlayItem.h"

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QInputDialog>
#include <QLineEdit>
#include <QMouseEvent>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>

namespace NereusSDR {
namespace {

QString normalizedStyle(const QString& value)
{
    return value.compare(QLatin1String("modern"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("modern") : QStringLiteral("classic");
}

QString normalizedUnit(const QString& value)
{
    return value.compare(QLatin1String("F"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("F") : QStringLiteral("C");
}

// Classic cross-needle -> Modern round dial, keeping the exact canvas rect.
// The complete cross record is parked in the entry so Classic restores the
// same face, calibration and bindings.
void applyRoundFace(ContentEntry& entry, const QString& guid)
{
    entry.config[QStringLiteral("waveNodeCrossRecord")] =
        entry.config.value(QStringLiteral("legacyRecord"));
    entry.config[QStringLiteral("waveNodeCrossContext")] = entry.context;
    entry.config[QStringLiteral("waveNodeCrossExtensions")] = entry.extensions;

    const int sensor = entry.canvasRect.center().x() < 0.5 ? 0 : 1;
    const int n = sensor + 1;
    entry.typeId = QStringLiteral("WAVENODEROUND");
    entry.config[QStringLiteral("legacyRecord")] =
        QStringLiteral("WAVENODEROUND|%1|%2|%3|%4|%5|%6|%7")
            .arg(entry.canvasRect.x()).arg(entry.canvasRect.y())
            .arg(entry.canvasRect.width()).arg(entry.canvasRect.height())
            .arg(-1).arg(entry.paintOrder).arg(sensor);
    entry.context = QJsonObject{
        {QStringLiteral("mmioGuid"), guid},
        {QStringLiteral("mmioVariable"), QStringLiteral("fwdpwr%1").arg(n)}};
    if (!guid.isEmpty()) {
        entry.context[QStringLiteral("mmioVariables")] = QJsonArray{
            QJsonObject{{QStringLiteral("guid"), guid},
                        {QStringLiteral("variable"), QStringLiteral("refpwr%1").arg(n)}},
            QJsonObject{{QStringLiteral("guid"), guid},
                        {QStringLiteral("variable"), QStringLiteral("swr%1").arg(n)}}};
    }
    entry.extensions = QJsonObject{};
}

void restoreCrossFace(ContentEntry& entry)
{
    if (!entry.config.contains(QStringLiteral("waveNodeCrossRecord"))) { return; }
    entry.typeId = QStringLiteral("meter.crossNeedle");
    entry.config[QStringLiteral("legacyRecord")] =
        entry.config.value(QStringLiteral("waveNodeCrossRecord"));
    entry.config.remove(QStringLiteral("waveNodeCrossRecord"));
    entry.context = entry.config.value(QStringLiteral("waveNodeCrossContext")).toObject();
    entry.config.remove(QStringLiteral("waveNodeCrossContext"));
    entry.extensions = entry.config.value(QStringLiteral("waveNodeCrossExtensions")).toObject();
    entry.config.remove(QStringLiteral("waveNodeCrossExtensions"));
}

// Fallback for a face that was never captured (fresh install, or a workspace
// migrated before the face was stored). The bridge is shipped, so the shipped
// Thetis face can be decoded once and normalized to the same naming the
// Classic/Modern and Celsius/Fahrenheit logic uses.
QVector<ContentEntry> loadShippedFace()
{
    QVector<ContentEntry> entries;
    QFile file(QCoreApplication::applicationDirPath()
               + QStringLiteral("/Container Files/WaveNode-good.dat"));
    if (!file.open(QIODevice::ReadOnly)) { return entries; }
    const DocumentResult decoded = ThetisContainerFile::decode(file.readAll());
    if (!decoded.ok || decoded.document.containers.size() != 1) { return entries; }
    entries = decoded.document.containers.first().contents;

    // The two oversized imported Amp-In/Amp-Out captions are anonymous text
    // overlays in the .dat; the native meter draws its own caption.
    for (ContentEntry& entry : entries) {
        if (entry.typeId == QLatin1String("TEXTOVERLAY")
            && entry.canvasRect.width() > 0.28 && entry.canvasRect.height() > 0.20) {
            entry.visible = false;
        }
    }

    // The four temperature labels are anonymous too. Sort them by x and name
    // them C1, F1, C2, F2.
    QVector<int> labels;
    for (int i = 0; i < entries.size(); ++i) {
        const ContentEntry& entry = entries.at(i);
        if (entry.typeId == QLatin1String("TEXTOVERLAY")
            && entry.canvasRect.y() > 0.68 && entry.canvasRect.y() < 0.78
            && entry.canvasRect.height() > 0.10 && entry.canvasRect.width() < 0.15) {
            labels.append(i);
        }
    }
    std::sort(labels.begin(), labels.end(), [&entries](int a, int b) {
        return entries.at(a).canvasRect.x() < entries.at(b).canvasRect.x();
    });
    static const char* const names[4] = {
        "Overlay Temp 1 C", "Overlay Temp 1 F",
        "Overlay Temp 2 C", "Overlay Temp 2 F"};
    for (int i = 0; i < labels.size() && i < 4; ++i) {
        entries[labels.at(i)].name = QString::fromLatin1(names[i]);
    }

    // Celsius and Fahrenheit share one rectangle.
    QHash<QString, QRectF> rects;
    for (const ContentEntry& entry : entries) {
        if (entry.name.endsWith(QLatin1String(" C"))) { rects.insert(entry.name, entry.canvasRect); }
    }
    for (ContentEntry& entry : entries) {
        if (entry.name == QLatin1String("Temp 1 F")) {
            entry.canvasRect = rects.value(QStringLiteral("Temp 1 C"), entry.canvasRect);
        } else if (entry.name == QLatin1String("Temp 2 F")) {
            entry.canvasRect = rects.value(QStringLiteral("Temp 2 C"), entry.canvasRect);
        } else if (entry.name == QLatin1String("Overlay Temp 1 F")) {
            entry.canvasRect = rects.value(QStringLiteral("Overlay Temp 1 C"), entry.canvasRect);
        } else if (entry.name == QLatin1String("Overlay Temp 2 F")) {
            entry.canvasRect = rects.value(QStringLiteral("Overlay Temp 2 C"), entry.canvasRect);
        }
    }
    return entries;
}

// --- WaveNode SWR Protect test (WD5Y overlay) ------------------------------
struct SwrProtectTestState {
    bool active = false;
    QUuid guid;
    double limit = 3.0;
    double forced = 0.0;
    bool faultShown = false;
};

SwrProtectTestState& swrTestState()
{
    static SwrProtectTestState state;
    return state;
}

MmioEndpoint* waveNodeEndpoint()
{
    return ExternalVariableEngine::instance()
        .endpointByFourChar(QStringLiteral("Zjjg"));
}

const QStringList& swrValueNames()
{
    static const QStringList names{
        QStringLiteral("swr"), QStringLiteral("swr1"), QStringLiteral("swr2"),
        QStringLiteral("swr3"), QStringLiteral("swr4")};
    return names;
}

bool readSwrProtectEnabled(MmioEndpoint* endpoint)
{
    if (!endpoint) { return false; }
    const QVariant raw = endpoint->valueForName(QStringLiteral("swrprotect"));
    if (raw.isValid()) {
        const QString text = raw.toString().trimmed();
        if (!text.isEmpty()) {
            if (text.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0
                || text.compare(QLatin1String("on"), Qt::CaseInsensitive) == 0) {
                return true;
            }
            if (text.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0
                || text.compare(QLatin1String("off"), Qt::CaseInsensitive) == 0) {
                return false;
            }
            bool ok = false;
            const double value = text.toDouble(&ok);
            if (ok) { return value >= 0.5; }
        }
    }
    const QVariant state = endpoint->valueForName(QStringLiteral("swrprotectstate"));
    if (state.isValid()) {
        const QString text = state.toString().trimmed();
        if (text.contains(QLatin1String("OFF"), Qt::CaseInsensitive)) { return false; }
        if (text.contains(QLatin1String("ON"), Qt::CaseInsensitive)) { return true; }
    }
    return false;
}

double readSwrLimit(MmioEndpoint* endpoint)
{
    if (endpoint) {
        const QVariant raw = endpoint->valueForName(QStringLiteral("swrlimit"));
        if (raw.isValid()) {
            bool ok = false;
            const double value = raw.toDouble(&ok);
            if (ok && value >= 1.0) { return value; }
        }
    }
    // The helper reports 0.0 when it follows the hardware setting and the
    // limit is not known to the console. A 3.0 fallback keeps the test usable.
    return 3.0;
}

void applySwrFaultOverrides(MmioEndpoint* endpoint, bool fault)
{
    if (!endpoint) { return; }
    if (fault) {
        endpoint->setLocalOverride(QStringLiteral("swrstate"),
                                   QStringLiteral("SWR TRIPPED"));
        endpoint->setLocalOverride(QStringLiteral("swrtrip"), 1);
    } else {
        endpoint->clearLocalOverride(QStringLiteral("swrstate"));
        endpoint->clearLocalOverride(QStringLiteral("swrtrip"));
    }
}

void clearSwrTest(bool sendResetPulse)
{
    SwrProtectTestState& state = swrTestState();
    const bool wasActive = state.active;
    const QUuid activeGuid = state.guid;
    state = SwrProtectTestState{};
    MmioEndpoint* endpoint = waveNodeEndpoint();
    if (!endpoint) { return; }
    for (const QString& name : swrValueNames()) {
        endpoint->clearLocalOverride(name);
    }
    endpoint->clearLocalOverride(QStringLiteral("swrstate"));
    endpoint->clearLocalOverride(QStringLiteral("swrtrip"));
    if (sendResetPulse && wasActive && activeGuid == endpoint->guid()) {
        ExternalVariableEngine::instance().enqueueOutbound(
            endpoint->guid(), QStringLiteral("SWRRESET"));
    }
    ExternalVariableEngine::instance().notifyDataReceived(endpoint->guid());
}

void ensureSwrTestListener()
{
    static bool connected = false;
    if (connected) { return; }
    connected = true;
    ExternalVariableEngine& engine = ExternalVariableEngine::instance();
    QObject::connect(&engine, &ExternalVariableEngine::dataReceived, &engine,
                     [](const QUuid& guid) {
        SwrProtectTestState& state = swrTestState();
        if (!state.active || guid.isNull() || guid != state.guid) { return; }
        MmioEndpoint* endpoint = waveNodeEndpoint();
        if (!endpoint || endpoint->guid() != state.guid) { return; }
        const bool protect = readSwrProtectEnabled(endpoint);
        if (protect != state.faultShown) {
            applySwrFaultOverrides(endpoint, protect);
            state.faultShown = protect;
        }
    });
    // A face SWR Reset button sends SWRRESET through the endpoint queue.
    // Clear the test on that command too, like a real trip reset, without
    // sending a second pulse.
    QObject::connect(&engine, &ExternalVariableEngine::outboundQueued, &engine,
                     [](const QUuid& guid, const QString& message) {
        SwrProtectTestState& state = swrTestState();
        if (!state.active || guid.isNull() || guid != state.guid) { return; }
        const QString command = message.trimmed();
        if (command.compare(QLatin1String("SWRRESET"), Qt::CaseInsensitive) == 0
            || command.compare(QLatin1String("SWR RESET"), Qt::CaseInsensitive) == 0) {
            clearSwrTest(false);
        }
    });
}

// --- WD5Y overlay: temperature items keep the operator's placements --------
// The face has Celsius and Fahrenheit copies of each temperature bar and its
// caption (Temp 1 C/F, Temp 2 C/F, Overlay Temp 1 C/F, Overlay Temp 2 C/F).
// The selected unit is drawn and the other stays hidden. An unplaced
// Fahrenheit item shares the Celsius item's rectangle (so switching units
// does not move the temperature); once the operator places the Fahrenheit
// item in Arrange, its own rectangle is kept across restarts.
bool isWaveNodeTempName(const QString& name)
{
    return name == QLatin1String("Temp 1 C") || name == QLatin1String("Temp 1 F")
        || name == QLatin1String("Temp 2 C") || name == QLatin1String("Temp 2 F")
        || name == QLatin1String("Overlay Temp 1 C") || name == QLatin1String("Overlay Temp 1 F")
        || name == QLatin1String("Overlay Temp 2 C") || name == QLatin1String("Overlay Temp 2 F");
}

QString temperatureCelsiusTwin(const QString& fahrenheitName)
{
    if (fahrenheitName == QLatin1String("Temp 1 F")) { return QStringLiteral("Temp 1 C"); }
    if (fahrenheitName == QLatin1String("Temp 2 F")) { return QStringLiteral("Temp 2 C"); }
    if (fahrenheitName == QLatin1String("Overlay Temp 1 F")) { return QStringLiteral("Overlay Temp 1 C"); }
    if (fahrenheitName == QLatin1String("Overlay Temp 2 F")) { return QStringLiteral("Overlay Temp 2 C"); }
    return QString();
}

// The other-unit copy of a temperature item (C <-> F), or empty.
QString temperatureTwinName(const QString& name)
{
    const QString celsius = temperatureCelsiusTwin(name);
    if (!celsius.isEmpty()) { return celsius; }
    if (name == QLatin1String("Temp 1 C")) { return QStringLiteral("Temp 1 F"); }
    if (name == QLatin1String("Temp 2 C")) { return QStringLiteral("Temp 2 F"); }
    if (name == QLatin1String("Overlay Temp 1 C")) { return QStringLiteral("Overlay Temp 1 F"); }
    if (name == QLatin1String("Overlay Temp 2 C")) { return QStringLiteral("Overlay Temp 2 F"); }
    return QString();
}

bool temperatureItemPlaced(const ContentEntry& entry, const QRectF& twinRect)
{
    if (entry.config.value(QStringLiteral("waveNodeTempPlaced")).toBool()) { return true; }
    // Faces saved before the marker existed: a temperature bar whose JSON
    // record holds older geometry than its canvasRect was moved by the
    // operator; a caption far from its Celsius twin has its own place.
    if (entry.typeId == QLatin1String("meter.customBar")) {
        const QJsonObject record = QJsonDocument::fromJson(
            entry.config.value(QStringLiteral("legacyRecord")).toString().toUtf8()).object();
        if (!record.isEmpty()) {
            const QRectF saved(record.value(QStringLiteral("x")).toDouble(entry.canvasRect.x()),
                               record.value(QStringLiteral("y")).toDouble(entry.canvasRect.y()),
                               record.value(QStringLiteral("w")).toDouble(entry.canvasRect.width()),
                               record.value(QStringLiteral("h")).toDouble(entry.canvasRect.height()));
            if (qAbs(saved.x() - entry.canvasRect.x()) > 0.001
                || qAbs(saved.y() - entry.canvasRect.y()) > 0.001
                || qAbs(saved.width() - entry.canvasRect.width()) > 0.001
                || qAbs(saved.height() - entry.canvasRect.height()) > 0.001) {
                return true;
            }
        }
        return false;
    }
    if (entry.typeId == QLatin1String("TEXTOVERLAY") && !twinRect.isNull()) {
        return qAbs(entry.canvasRect.x() - twinRect.x()) > 0.08
            || qAbs(entry.canvasRect.y() - twinRect.y()) > 0.08
            || qAbs(entry.canvasRect.width() - twinRect.width()) > 0.08
            || qAbs(entry.canvasRect.height() - twinRect.height()) > 0.08;
    }
    return false;
}

} // namespace

namespace WaveNodeSwrTest {

bool active()
{
    SwrProtectTestState& state = swrTestState();
    if (!state.active) { return false; }
    MmioEndpoint* endpoint = waveNodeEndpoint();
    if (!endpoint || endpoint->guid() != state.guid
        || !endpoint->hasLocalOverrides()) {
        state = SwrProtectTestState{};
        return false;
    }
    return true;
}

bool protectEnabled()
{
    return readSwrProtectEnabled(waveNodeEndpoint());
}

QString statusText()
{
    if (!active()) { return {}; }
    const SwrProtectTestState& state = swrTestState();
    const bool protect = protectEnabled();
    const QString reading = QString::number(state.forced, 'f', 2);
    const QString limit = QString::number(state.limit, 'f', 1);
    if (protect) {
        return QCoreApplication::translate(
                   "WaveNodeSwrTest",
                   "SWR test active: forced SWR %1 (limit %2); SWR TRIPPED shown.")
            .arg(reading, limit);
    }
    return QCoreApplication::translate(
               "WaveNodeSwrTest",
               "SWR test active: forced SWR %1 (limit %2); SWR Protect is off, so no fault is shown.")
        .arg(reading, limit);
}

bool start(QString* error)
{
    if (error) { error->clear(); }
    ensureSwrTestListener();
    MmioEndpoint* endpoint = waveNodeEndpoint();
    if (!endpoint) {
        if (error) {
            *error = QCoreApplication::translate(
                "WaveNodeSwrTest",
                "WaveNode is not running: the Zjjg data source is unavailable.");
        }
        return false;
    }
    const double limit = readSwrLimit(endpoint);
    const double forced = QString::number(limit + 0.1, 'f', 2).toDouble();
    for (const QString& name : swrValueNames()) {
        endpoint->setLocalOverride(name, forced);
    }
    SwrProtectTestState& state = swrTestState();
    state.active = true;
    state.guid = endpoint->guid();
    state.limit = limit;
    state.forced = forced;
    state.faultShown = readSwrProtectEnabled(endpoint);
    applySwrFaultOverrides(endpoint, state.faultShown);
    ExternalVariableEngine::instance().notifyDataReceived(endpoint->guid());
    return true;
}

void reset()
{
    clearSwrTest(true);
}

} // namespace WaveNodeSwrTest

WaveNodeApplet::WaveNodeApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
    , m_registry(new ContainerContentRegistry(this))
{
    m_style = normalizedStyle(AppSettings::instance()
                                  .value(QStringLiteral("Helpers/WaveNodePanel"),
                                         QStringLiteral("classic"))
                                  .toString());
    m_unit = normalizedUnit(AppSettings::instance()
                                .value(QStringLiteral("Helpers/WaveNodeTempUnit"),
                                       QStringLiteral("C"))
                                .toString());

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rebuild();
}

void WaveNodeApplet::setFace(const QVector<ContentEntry>& contents)
{
    m_face = contents;
    rebuild();
}

void WaveNodeApplet::setPanelStyle(const QString& style)
{
    const QString wanted = normalizedStyle(style);
    if (wanted == m_style && m_canvas) { return; }
    m_style = wanted;
    AppSettings::instance().setValue(QStringLiteral("Helpers/WaveNodePanel"), m_style);
    rebuild();
}

void WaveNodeApplet::setItemEditEnabled(bool enabled)
{
    m_editing = enabled;
    if (m_canvas) { m_canvas->setLegacyEditEnabled(enabled); }
}

void WaveNodeApplet::setTempUnit(const QString& unit)
{
    const QString wanted = normalizedUnit(unit);
    if (wanted == m_unit && m_canvas) { return; }
    m_unit = wanted;
    AppSettings::instance().setValue(QStringLiteral("Helpers/WaveNodeTempUnit"), m_unit);
    rebuild();
}

void WaveNodeApplet::ensureReadoutItems()
{
    // WD5Y overlay: a readout the operator deleted in the items window stays
    // gone; the face carries a hidden preference entry saying so.
    if (readoutsDismissed()) { return; }
    auto has = [this](const QString& name) {
        return std::any_of(m_face.cbegin(), m_face.cend(),
                           [&name](const ContentEntry& entry) { return entry.name == name; });
    };
    QString guid;
    if (MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                     .endpointByFourChar(QStringLiteral("Zjjg"))) {
        guid = endpoint->guid().toString(QUuid::WithoutBraces);
    }
    bool changed = false;
    const auto add = [&](const QString& name, bool left) {
        if (has(name)) { return; }
        ContentEntry entry;
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        entry.typeId = QStringLiteral("WAVENODEREADOUT");
        entry.name = name;
        entry.canvasRect = left ? QRectF(0.043, 0.455, 0.298, 0.100)
                                : QRectF(0.656, 0.455, 0.298, 0.100);
        entry.paintOrder = 250;
        entry.visible = true;
        const int n = left ? 1 : 2;
        entry.context = QJsonObject{
            {QStringLiteral("mmioGuid"), guid},
            {QStringLiteral("mmioVariable"), QStringLiteral("fwdpwr%1").arg(n)}};
        if (!guid.isEmpty()) {
            entry.context[QStringLiteral("mmioVariables")] = QJsonArray{
                QJsonObject{{QStringLiteral("guid"), guid},
                            {QStringLiteral("variable"), QStringLiteral("refpwr%1").arg(n)}},
                QJsonObject{{QStringLiteral("guid"), guid},
                            {QStringLiteral("variable"), QStringLiteral("swr%1").arg(n)}}};
        }
        entry.config = QJsonObject{{
            QStringLiteral("legacyRecord"),
            QStringLiteral("WAVENODEREADOUT|%1|%2|%3|%4|%5|%6|%7")
                .arg(entry.canvasRect.x()).arg(entry.canvasRect.y())
                .arg(entry.canvasRect.width()).arg(entry.canvasRect.height())
                .arg(-1).arg(entry.paintOrder).arg(left ? 0 : 1)}};
        entry.config[QStringLiteral("waveNodeReadoutItem")] = true;
        m_face.append(entry);
        changed = true;
    };
    add(QStringLiteral("Readout Left"), true);
    add(QStringLiteral("Readout Right"), false);
    if (changed) { emit faceChanged(m_face); }
}

void WaveNodeApplet::rebuild()
{
    if (m_face.isEmpty()) { m_face = loadShippedFace(); }
    ensureReadoutItems();
    // Repair cross meters whose JSON face was overwritten by an older
    // geometry save. The shipped .dat supplies the full face again; the
    // operator's position stays in canvasRect.
    const QVector<ContentEntry> defaults = loadShippedFace();
    for (ContentEntry& entry : m_face) {
        if (entry.typeId != QLatin1String("meter.crossNeedle")) { continue; }
        if (QJsonDocument::fromJson(
                entry.config.value(QStringLiteral("legacyRecord")).toString().toUtf8()).isObject()) {
            continue;
        }
        const bool left = entry.canvasRect.center().x() < 0.5;
        for (const ContentEntry& source : defaults) {
            if (source.typeId != QLatin1String("meter.crossNeedle")) { continue; }
            if ((source.canvasRect.center().x() < 0.5) != left) { continue; }
            entry.config[QStringLiteral("legacyRecord")] =
                source.config.value(QStringLiteral("legacyRecord"));
            break;
        }
    }
    // Amp-In / Amp-Out are real text items, so they can be moved, resized and
    // edited independently, but they sit at the bottom of the meter and are
    // linked to it so moving the meter carries the caption.
    bool captionChanged = false;
    for (ContentEntry& entry : m_face) {
        if (entry.name != QLatin1String("Overlay 14,60")
            && entry.name != QLatin1String("Overlay 68,60")) {
            continue;
        }
        entry.visible = true;
        const bool left = entry.name == QLatin1String("Overlay 14,60");
        const int wantedZ = left ? 300 : 301;
        if (entry.paintOrder != wantedZ) {
            entry.paintOrder = wantedZ;
            captionChanged = true;
        }
        if (entry.config.value(QStringLiteral("waveNodeCaptionBoxV4")).toBool()) { continue; }
        // Below the RF/SWR/REF strip: the cross face reserves its bottom
        // 12 px, and the round readout ends above this box.
        entry.canvasRect = left
            ? QRectF(0.043, 0.568, 0.298, 0.045)
            : QRectF(0.656, 0.568, 0.298, 0.045);
        QStringList parts = entry.config.value(QStringLiteral("legacyRecord")).toString()
                                .split(QLatin1Char('|'));
        if (parts.size() >= 24) {
            parts[7] = QStringLiteral("#ffd6f0d8");
            parts[8] = QStringLiteral("#ffd6f0d8");
            parts[9] = QStringLiteral("#00000000");
            parts[10] = QStringLiteral("#00000000");
            parts[12] = QStringLiteral("Segoe UI");
            parts[13] = QStringLiteral("9");
            parts[15] = QStringLiteral("Segoe UI");
            parts[16] = QStringLiteral("9");
            entry.config[QStringLiteral("legacyRecord")] = parts.join(QLatin1Char('|'));
        }
        entry.config[QStringLiteral("waveNodeCaptionBoxV4")] = true;
        captionChanged = true;
    }
    if (captionChanged) { emit faceChanged(m_face); }

    if (m_canvas) {
        m_layout->removeWidget(m_canvas);
        delete m_canvas;
        m_canvas = nullptr;
    }
    m_canvas = new MeterWidget(this);
    m_canvas->setObjectName(QStringLiteral("waveNodeNativeCanvas"));
    // The face's own items handle their context menus; on empty face space
    // the applet offers the meter/unit menu instead of losing the click.
    m_canvas->installEventFilter(this);
    m_canvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_canvas->setMinimumHeight(220);
    m_canvas->setLegacyEditEnabled(m_editing);
    connect(m_canvas, &MeterWidget::legacyGeometryEdited, this,
            [this](const QString& id, const QRectF& rect, const QString& record) {
        for (ContentEntry& entry : m_face) {
            if (entry.id != id) { continue; }
            entry.canvasRect = rect;
            // A composite face (the cross meter) stores its whole face as a
            // JSON record. A move must not replace that with the short pipe
            // geometry record; canvasRect carries the new position instead.
            const QString existing =
                entry.config.value(QStringLiteral("legacyRecord")).toString();
            if (!QJsonDocument::fromJson(existing.toUtf8()).isObject()) {
                entry.config[QStringLiteral("legacyRecord")] = record;
            }
            // WD5Y overlay: a temperature item placed in Arrange keeps its
            // own rectangle (position and size), and its Celsius/Fahrenheit
            // twin takes the same rectangle, so the unit that is switched in
            // falls exactly on top of the other instead of the old spot.
            if (isWaveNodeTempName(entry.name)) {
                entry.config[QStringLiteral("waveNodeTempPlaced")] = true;
                const QString twin = temperatureTwinName(entry.name);
                if (!twin.isEmpty()) {
                    for (ContentEntry& other : m_face) {
                        if (other.id == entry.id || other.name != twin) { continue; }
                        other.canvasRect = rect;
                        other.config[QStringLiteral("waveNodeTempPlaced")] = true;
                    }
                }
            }
            emit faceChanged(m_face);
            break;
        }
    });
    m_layout->addWidget(m_canvas);

    // WD5Y overlay: Celsius and Fahrenheit are one temperature in one place.
    // The selected unit is drawn and the other stays hidden; both copies
    // share one rectangle (position and size), so the unit switched in falls
    // exactly on top of the other. A copy placed in Arrange keeps its saved
    // rectangle and its twin takes it too; an unplaced Fahrenheit copy shares
    // the Celsius copy's rectangle. Faces saved before the marker are
    // recognised by geometry (bar JSON record vs canvasRect; caption far from
    // its twin).
    struct TempPair { const char* c; const char* f; };
    static const TempPair kTempPairs[] = {
        {"Temp 1 C", "Temp 1 F"}, {"Temp 2 C", "Temp 2 F"},
        {"Overlay Temp 1 C", "Overlay Temp 1 F"},
        {"Overlay Temp 2 C", "Overlay Temp 2 F"},
    };
    QHash<QString, QRectF> tempRects;
    for (const TempPair& pair : kTempPairs) {
        const ContentEntry* cEntry = nullptr;
        const ContentEntry* fEntry = nullptr;
        for (const ContentEntry& entry : m_face) {
            if (entry.name == QLatin1String(pair.c)) { cEntry = &entry; }
            else if (entry.name == QLatin1String(pair.f)) { fEntry = &entry; }
        }
        if (cEntry == nullptr || fEntry == nullptr) { continue; }
        const bool cPlaced = temperatureItemPlaced(*cEntry, QRectF());
        const bool fPlaced = temperatureItemPlaced(*fEntry, cEntry->canvasRect);
        if (fPlaced && !cPlaced) {
            // The placed Fahrenheit copy holds the temperature's place and
            // size; the Celsius copy moves onto it.
            tempRects.insert(QLatin1String(pair.c), fEntry->canvasRect);
        } else if (!(fPlaced && cPlaced)) {
            // The Fahrenheit copy follows the Celsius copy unless both were
            // placed independently.
            tempRects.insert(QLatin1String(pair.f), cEntry->canvasRect);
        }
    }

    const bool modern = m_style == QLatin1String("modern");
    const bool celsius = m_unit != QLatin1String("F");
    QString guid;
    if (MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                     .endpointByFourChar(QStringLiteral("Zjjg"))) {
        guid = endpoint->guid().toString(QUuid::WithoutBraces);
    }

    for (ContentEntry entry : m_face) {
        // WD5Y overlay: the hidden preference entry draws nothing.
        if (isFacePrefsEntry(entry)) { continue; }
        // WD5Y overlay: put the temperature copy on the shared rectangle the
        // Celsius/Fahrenheit pairing resolved above (position and size).
        const auto tempRect = tempRects.constFind(entry.name);
        if (tempRect != tempRects.constEnd()) {
            entry.canvasRect = tempRect.value();
        }

        if (modern && entry.typeId == QLatin1String("meter.crossNeedle")) {
            applyRoundFace(entry, guid);
        } else if (!modern && entry.typeId == QLatin1String("WAVENODEROUND")) {
            restoreCrossFace(entry);
        }

        if (entry.name == QLatin1String("Temp 1 C")
            || entry.name == QLatin1String("Temp 2 C")
            || entry.name == QLatin1String("Overlay Temp 1 C")
            || entry.name == QLatin1String("Overlay Temp 2 C")) {
            entry.visible = celsius;
        } else if (entry.name == QLatin1String("Temp 1 F")
                   || entry.name == QLatin1String("Temp 2 F")
                   || entry.name == QLatin1String("Overlay Temp 1 F")
                   || entry.name == QLatin1String("Overlay Temp 2 F")) {
            entry.visible = !celsius;
        }
        if (!entry.visible) { continue; }

        if (MeterItem* item = m_registry->createMeterItem(entry, m_canvas)) {
            // The legacy canvas uses this property to identify the item whose
            // geometry the operator drags; without it an item cannot be moved.
            item->setProperty("containerEntryId", entry.id);
            if (entry.typeId == QLatin1String("meter.crossNeedle")) {
                item->setProperty("waveNodeReadoutSeparate", true);
                const bool left = entry.canvasRect.center().x() < 0.5;
                QString captionId;
                for (const ContentEntry& caption : m_face) {
                    if (caption.name == (left ? QLatin1String("Overlay 14,60")
                                              : QLatin1String("Overlay 68,60"))) {
                        captionId = caption.id;
                        break;
                    }
                }
                if (!captionId.isEmpty()) {
                    // Moving the meter carries its caption; the caption itself
                    // can still be dragged independently.
                    item->setProperty("legacyMovePartner", captionId);
                }
            }
            // The face's text rows fit their own boxes: resizing a text item in
            // Arrange mode resizes its text, and widening the pallet never
            // grows text past the row. Other containers keep Thetis scaling.
            if (entry.typeId == QLatin1String("TEXTOVERLAY")) {
                if (auto* overlay = qobject_cast<TextOverlayItem*>(item)) {
                    overlay->setFitTextToItem(true);
                }
            }
            m_canvas->addItem(item);
        }
    }

    // The face was designed for a wide, shallow strip. Keep a sensible floor
    // so the native container does not squeeze the readouts into each other.
    setMinimumSize(560, 240);
    m_canvas->show();
    emit canvasChanged(m_canvas);
}

bool WaveNodeApplet::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_canvas && event->type() == QEvent::ContextMenu) {
        showContextMenu(static_cast<QContextMenuEvent*>(event));
        return true;
    }
    if (watched == m_canvas && event->type() == QEvent::MouseButtonDblClick && m_editing) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (MeterItem* item = m_canvas->itemAt(mouse->position().toPoint())) {
            const QString id = item->property("containerEntryId").toString();
            for (ContentEntry& entry : m_face) {
                if (entry.id == id && entry.typeId == QLatin1String("TEXTOVERLAY")) {
                    editTextEntry(entry);
                    return true;
                }
            }
        }
    }
    return AppletWidget::eventFilter(watched, event);
}

void WaveNodeApplet::editTextEntry(ContentEntry& entry)
{
    QStringList parts = entry.config.value(QStringLiteral("legacyRecord")).toString()
                            .split(QLatin1Char('|'));
    if (parts.size() < 22) { return; }
    const QString oldText = QString::fromUtf8(
        QByteArray::fromBase64(parts.at(20).toLatin1()));
    bool ok = false;
    const QString text = QInputDialog::getText(
        this, tr("Edit text"), tr("Text:"), QLineEdit::Normal, oldText, &ok);
    if (!ok) { return; }
    const int oldSize = parts.at(13).toInt();
    const int size = QInputDialog::getInt(
        this, tr("Edit text"), tr("Font size:"),
        oldSize > 0 ? oldSize : 18, 6, 96, 1, &ok);
    if (!ok) { return; }
    const QString encoded = QString::fromLatin1(text.toUtf8().toBase64());
    parts[20] = encoded;
    parts[21] = encoded;
    parts[13] = QString::number(size);
    parts[16] = QString::number(size);
    entry.config[QStringLiteral("legacyRecord")] = parts.join(QLatin1Char('|'));
    QJsonObject overrides = entry.config.value(QStringLiteral("overrides")).toObject();
    for (const QString& key : {QStringLiteral("13"), QStringLiteral("16"),
                               QStringLiteral("20"), QStringLiteral("21")}) {
        overrides.remove(key);
    }
    if (overrides.isEmpty()) {
        entry.config.remove(QStringLiteral("overrides"));
    } else {
        entry.config[QStringLiteral("overrides")] = overrides;
    }
    emit faceChanged(m_face);
    rebuild();
}

// --- WD5Y overlay: add / delete WaveNode face items ------------------------
bool WaveNodeApplet::isFacePrefsEntry(const ContentEntry& entry)
{
    return entry.typeId == QLatin1String("WAVENODEFACE");
}

bool WaveNodeApplet::readoutsDismissed() const
{
    for (const ContentEntry& entry : m_face) {
        if (isFacePrefsEntry(entry)
            && entry.config.value(QStringLiteral("readoutsDismissed")).toBool()) {
            return true;
        }
    }
    return false;
}

void WaveNodeApplet::markReadoutsDismissed()
{
    if (readoutsDismissed()) { return; }
    ContentEntry prefs;
    prefs.id = QStringLiteral("waveNodeFacePrefs");
    prefs.typeId = QStringLiteral("WAVENODEFACE");
    prefs.name = QStringLiteral("WaveNode face options");
    prefs.config[QStringLiteral("readoutsDismissed")] = true;
    prefs.visible = true;
    m_face.append(prefs);
}

QVector<ContentEntry> WaveNodeApplet::faceEntries() const
{
    QVector<ContentEntry> result;
    result.reserve(m_face.size());
    for (const ContentEntry& entry : m_face) {
        if (!isFacePrefsEntry(entry)) { result.append(entry); }
    }
    return result;
}

bool WaveNodeApplet::addFaceEntry(ContentEntry entry)
{
    if (!m_registry || entry.typeId.isEmpty() || isFacePrefsEntry(entry)) { return false; }
    if (entry.id.isEmpty()) {
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    // A readable, unique name: the item list and the Select item menu use it.
    const QString base = entry.name.isEmpty() ? entry.typeId : entry.name;
    QString name = base;
    int suffix = 2;
    const auto taken = [this](const QString& wanted) {
        return std::any_of(m_face.cbegin(), m_face.cend(),
                           [&wanted](const ContentEntry& e) { return e.name == wanted; });
    };
    while (taken(name)) {
        name = QStringLiteral("%1 %2").arg(base).arg(suffix++);
    }
    entry.name = name;
    entry.visible = true;
    if (entry.paintOrder <= 0) {
        int top = 0;
        for (const ContentEntry& e : m_face) { top = qMax(top, e.paintOrder); }
        entry.paintOrder = top + 1;
    }
    m_face.append(entry);
    emit faceChanged(m_face);
    rebuild();
    // Show the new item the way Arrange does, selected so its grip is visible.
    if (!m_editing) { setItemEditEnabled(true); }
    if (m_canvas) { m_canvas->setSelectedEntry(entry.id); }
    return true;
}

bool WaveNodeApplet::removeFaceEntry(const QString& id)
{
    for (int i = 0; i < m_face.size(); ++i) {
        const ContentEntry& entry = m_face.at(i);
        if (entry.id != id || isFacePrefsEntry(entry)) { continue; }
        const bool wasReadout = entry.typeId == QLatin1String("WAVENODEREADOUT");
        m_face.removeAt(i);
        // The face re-adds the two numeric readouts for a face saved before
        // they existed; a readout deleted on purpose must stay gone.
        if (wasReadout) { markReadoutsDismissed(); }
        emit faceChanged(m_face);
        rebuild();
        return true;
    }
    return false;
}

void WaveNodeApplet::showItemsDialog(QWidget* anchor)
{
    WaveNodeItemsDialog dialog(this, anchor ? anchor->window() : window());
    dialog.exec();
}
// --- end WD5Y overlay: add / delete WaveNode face items --------------------

void WaveNodeApplet::contextMenuEvent(QContextMenuEvent* event)
{
    showContextMenu(event);
    event->accept();
}

void WaveNodeApplet::showContextMenu(QContextMenuEvent* event)
{
    // The applet's flag is the source of truth; reconcile the canvas before
    // showing the switch so a stale canvas cannot keep dragging enabled.
    if (m_canvas) { m_canvas->setLegacyEditEnabled(m_editing); }
    QMenu menu(this);
    auto* meters = menu.addMenu(tr("WaveNode meters"));
    const auto addStyle = [&](const QString& text, const QString& value) {
        QAction* action = meters->addAction(text);
        action->setCheckable(true);
        action->setChecked(m_style == value);
        connect(action, &QAction::triggered, this, [this, value] { setPanelStyle(value); });
    };
    addStyle(tr("Classic cross-needle"), QStringLiteral("classic"));
    addStyle(tr("Modern round dial"), QStringLiteral("modern"));

    auto* units = menu.addMenu(tr("Temperature units"));
    const auto addUnit = [&](const QString& text, const QString& value) {
        QAction* action = units->addAction(text);
        action->setCheckable(true);
        action->setChecked(m_unit == value);
        connect(action, &QAction::triggered, this, [this, value] { setTempUnit(value); });
    };
    addUnit(tr("Celsius"), QStringLiteral("C"));
    addUnit(tr("Fahrenheit"), QStringLiteral("F"));

    // WD5Y overlay: add items from the catalog (text row, reading, round
    // meter, button, spacer, background panel) and delete items already on
    // the face; the items window lists the Zjjg MMIO values to bind them to.
    menu.addSeparator();
    QAction* items = menu.addAction(tr("Add or delete items…"));
    items->setToolTip(tr("Add a text row, reading, meter, button, spacer or background panel to the WaveNode face, or delete an item. Lists the WaveNode (Zjjg) values for the reading items."));
    connect(items, &QAction::triggered, this, [this] { showItemsDialog(window()); });

    menu.addSeparator();
    // WD5Y overlay: the SWR Protect test lives in menus/settings, never as
    // an item on the WaveNode face.
    QAction* swrTest = menu.addAction(WaveNodeSwrTest::active()
                                          ? tr("Reset SWR Test")
                                          : tr("Test SWR Protect"));
    swrTest->setToolTip(WaveNodeSwrTest::active()
                            ? tr("Clear the test SWR reading and pulse SWRRESET.")
                            : tr("Force SWR just above the SWR limit; SWR TRIPPED shows only while SWR Protect is on."));
    connect(swrTest, &QAction::triggered, this, [this] {
        if (WaveNodeSwrTest::active()) {
            WaveNodeSwrTest::reset();
            return;
        }
        QString error;
        if (!WaveNodeSwrTest::start(&error)) {
            QMessageBox::information(this, tr("Test SWR Protect"), error);
            return;
        }
        if (!WaveNodeSwrTest::protectEnabled()) {
            QMessageBox::information(
                this, tr("Test SWR Protect"),
                tr("SWR Protect is off. SWR is forced above the limit, but SWR TRIPPED will not show until SWR Protect is enabled on the WaveNode face."));
        }
    });

    menu.addSeparator();
    // One clear switch. Use the applet's own state, never the action's
    // checked argument: a stale checked flag must not leave arrange mode on.
    QAction* arrange = menu.addAction(m_editing ? tr("Finish arranging")
                                                : tr("Arrange items"));
    connect(arrange, &QAction::triggered, this,
            [this] { setItemEditEnabled(!m_editing); });

    if (m_editing && m_canvas) {
        auto* select = menu.addMenu(tr("Select item"));
        for (MeterItem* item : m_canvas->items()) {
            const QString id = item->property("containerEntryId").toString();
            if (id.isEmpty()) { continue; }
            QString name = id;
            for (const ContentEntry& entry : m_face) {
                if (entry.id == id) { name = entry.name; break; }
            }
            if (name == QLatin1String("Overlay 14,60")) { name = tr("Amp-In caption"); }
            else if (name == QLatin1String("Overlay 68,60")) { name = tr("Amp-Out caption"); }
            else if (name == QLatin1String("Readout Left")) { name = tr("Numeric Left"); }
            else if (name == QLatin1String("Readout Right")) { name = tr("Numeric Right"); }
            else if (name == QLatin1String("RF Left")) { name = tr("Meter Left"); }
            else if (name == QLatin1String("RF Right")) { name = tr("Meter Right"); }
            QAction* action = select->addAction(name);
            action->setCheckable(true);
            action->setChecked(m_canvas->selectedEntry() == id);
            connect(action, &QAction::triggered, this, [this, id] {
                if (m_canvas) { m_canvas->setSelectedEntry(id); }
            });
        }
        // WD5Y overlay: delete the item selected in Arrange mode.
        QAction* deleteSelected = menu.addAction(tr("Delete selected item"));
        deleteSelected->setEnabled(!m_canvas->selectedEntry().isEmpty());
        connect(deleteSelected, &QAction::triggered, this, [this] {
            const QString id = m_canvas ? m_canvas->selectedEntry() : QString();
            if (id.isEmpty()) { return; }
            QString name;
            for (const ContentEntry& entry : m_face) {
                if (entry.id == id) { name = entry.name; break; }
            }
            const auto answer = QMessageBox::question(
                this, tr("Delete item"),
                tr("Delete \"%1\" from the WaveNode face?").arg(name.isEmpty() ? id : name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer == QMessageBox::Yes) { removeFaceEntry(id); }
        });
    }

    menu.exec(event->globalPos());
    event->accept();
}

} // namespace NereusSDR
