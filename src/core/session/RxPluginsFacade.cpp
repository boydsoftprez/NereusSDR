// no-port-check: NereusSDR-original. See RxPluginsFacade.h.
//
// Modification history (NereusSDR):
//   2026-12-23 - Why a plugin is bypassed, and olderAppConnected. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-21 - New for NereusSDR (receive plugins phase 2) by Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
#include "core/session/RxPluginsFacade.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>
#include <cmath>

#include "models/RxPluginController.h"
#include "models/SliceModel.h"

namespace NereusSDR {

namespace {

// Longest name, unit or value text sent: a plugin's own words, bounded.
constexpr int kMaxText = 128;
// A slider in the window has at most this many places.
constexpr int kMaxSteps = 10000;

QString compact(const QJsonObject& object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

double finiteOr0(double value)
{
    return std::isfinite(value) ? value : 0.0;
}

} // namespace

RxPluginsFacade::RxPluginsFacade(QObject* parent) : QObject(parent)
{
    m_refresh.setInterval(kControlRefreshMs);
    connect(&m_refresh, &QTimer::timeout, this, &RxPluginsFacade::rebuildSlices);
}

void RxPluginsFacade::bind(RxPluginController* controller)
{
    if (m_controller) {
        disconnect(m_controller, nullptr, this, nullptr);
        if (PluginListSource* list = m_controller->pluginList()) {
            disconnect(list, nullptr, this, nullptr);
        }
    }
    m_refresh.stop();
    m_controller = controller;
    m_published = false;
}

void RxPluginsFacade::publish()
{
    if (m_published || !m_controller) {
        return;
    }
    m_published = true;
    connect(m_controller, &RxPluginController::stateChanged, this,
            &RxPluginsFacade::rebuildSlices);
    if (PluginListSource* list = m_controller->pluginList()) {
        connect(list, &PluginListSource::scanStarted, this, &RxPluginsFacade::rebuildCatalog);
        connect(list, &PluginListSource::scanFinished, this, &RxPluginsFacade::rebuildCatalog);
    }
    rebuildCatalog();
    rebuildSlices();
}

void RxPluginsFacade::setOlderAppConnected(bool connected)
{
    PluginListSource* list = m_controller ? m_controller->pluginList() : nullptr;
    if (list != nullptr && list->olderAppConnected() != connected) {
        list->setOlderAppConnected(connected);
        rebuildCatalog();
    }
}

void RxPluginsFacade::rebuildCatalog()
{
    if (!m_controller || !m_published) {
        return;
    }
    QJsonObject document{
        {QStringLiteral("available"), m_controller->cannotRunReason().isEmpty()}};
    QJsonArray plugins;
    QJsonArray failures;
    bool scanning = false;
    bool olderApp = false;
    if (const PluginListSource* list = m_controller->pluginList()) {
        scanning = list->isScanning();
        olderApp = list->olderAppConnected();
        QSet<QString> seen;
        for (const PluginDescriptor& d : list->plugins()) {
            // Two files can carry one plugin; a window chooses by id.
            if (seen.contains(d.identifier)) {
                continue;
            }
            seen.insert(d.identifier);
            plugins.append(QJsonObject{{QStringLiteral("id"), d.identifier},
                                       {QStringLiteral("name"), d.name.left(kMaxText)},
                                       {QStringLiteral("vendor"), d.vendor.left(kMaxText)}});
        }
        for (const PluginListSource::Failure& f : list->failures()) {
            failures.append(QFileInfo(f.module).fileName().left(kMaxText));
        }
    }
    document.insert(QStringLiteral("scanning"), scanning);
    document.insert(QStringLiteral("olderAppConnected"), olderApp);
    document.insert(QStringLiteral("plugins"), plugins);
    document.insert(QStringLiteral("failures"), failures);
    const QString next = compact(document);
    if (next == m_catalog) {
        return;
    }
    m_catalog = next;
    ++m_revision;
    emit catalogChanged();
    emit revisionChanged();
}

void RxPluginsFacade::rebuildSlices()
{
    if (!m_controller || !m_published) {
        return;
    }
    QJsonArray slices;
    bool loaded = false;
    for (const SliceModel* slice : m_controller->attachedSlices()) {
        const QVector<PluginControl> controls = m_controller->controls(slice);
        loaded = loaded || m_controller->plugin(slice) != nullptr;
        QJsonArray list;
        for (const PluginControl& c : controls) {
            list.append(QJsonObject{
                {QStringLiteral("id"), static_cast<qint64>(c.parameter.id)},
                {QStringLiteral("name"), c.parameter.name.left(kMaxText)},
                {QStringLiteral("unit"), c.parameter.unit.left(kMaxText)},
                {QStringLiteral("value"), finiteOr0(static_cast<double>(c.value))},
                {QStringLiteral("default"), finiteOr0(static_cast<double>(c.parameter.defaultValue))},
                {QStringLiteral("steps"), c.parameter.stepCount},
                {QStringLiteral("text"), c.text.left(kMaxText)}});
        }
        slices.append(QJsonObject{
            {QStringLiteral("slice"), slice->sliceIndex()},
            {QStringLiteral("id"), slice->rxPluginId()},
            {QStringLiteral("name"), slice->rxPluginName().left(kMaxText)},
            {QStringLiteral("vendor"), slice->rxPluginVendor().left(kMaxText)},
            {QStringLiteral("on"), slice->rxPluginOn()},
            {QStringLiteral("status"), RxPluginController::statusKey(slice->rxPluginStatus())},
            {QStringLiteral("reason"),
             slice->rxPluginStatus() == SliceModel::RxPluginStatus::Bypassed
                 ? slice->rxPluginStatusText().left(kMaxText) : QString()},
            {QStringLiteral("delayMs"), finiteOr0(m_controller->latencyMs(slice))},
            {QStringLiteral("controlCount"), m_controller->controlCount(slice)},
            {QStringLiteral("controls"), list}});
    }
    if (loaded && !m_refresh.isActive()) {
        m_refresh.start();
    } else if (!loaded) {
        m_refresh.stop();
    }
    const QString next = compact(QJsonObject{{QStringLiteral("slices"), slices}});
    if (next == m_slices) {
        return;
    }
    m_slices = next;
    ++m_revision;
    emit slicesChanged();
    emit revisionChanged();
}

void RxPluginsFacade::parseCatalog()
{
    const QJsonObject document = QJsonDocument::fromJson(m_catalog.toUtf8()).object();
    m_available = document.value(QStringLiteral("available")).toBool();
    m_scanning = document.value(QStringLiteral("scanning")).toBool();
    m_olderAppConnected = document.value(QStringLiteral("olderAppConnected")).toBool();
    m_plugins.clear();
    m_failures.clear();
    for (const QJsonValue& v : document.value(QStringLiteral("plugins")).toArray()) {
        const QJsonObject o = v.toObject();
        PluginDescriptor d;
        d.identifier = o.value(QStringLiteral("id")).toString();
        d.name = o.value(QStringLiteral("name")).toString();
        d.vendor = o.value(QStringLiteral("vendor")).toString();
        if (!d.identifier.isEmpty()) {
            m_plugins.push_back(d);
        }
    }
    for (const QJsonValue& v : document.value(QStringLiteral("failures")).toArray()) {
        // No name: the search itself did not run or did not finish.
        const QString file = v.toString();
        m_failures.push_back({file, file.isEmpty() ? tr("the Core could not look for plugins")
                                                   : tr("the Core could not read it")});
    }
}

void RxPluginsFacade::parseSlices()
{
    m_states.clear();
    bool loading = false;
    const QJsonArray slices = QJsonDocument::fromJson(m_slices.toUtf8())
                                  .object().value(QStringLiteral("slices")).toArray();
    for (const QJsonValue& v : slices) {
        const QJsonObject o = v.toObject();
        SliceState s;
        s.id = o.value(QStringLiteral("id")).toString();
        s.name = o.value(QStringLiteral("name")).toString();
        s.vendor = o.value(QStringLiteral("vendor")).toString();
        s.on = o.value(QStringLiteral("on")).toBool();
        s.status = o.value(QStringLiteral("status")).toString();
        s.reason = o.value(QStringLiteral("reason")).toString().left(kMaxText);
        s.delayMs = o.value(QStringLiteral("delayMs")).toDouble();
        s.controlCount = o.value(QStringLiteral("controlCount")).toInt();
        loading = loading || s.status == QLatin1String("loading");
        for (const QJsonValue& cv : o.value(QStringLiteral("controls")).toArray()) {
            if (s.controls.size() >= kMaxPluginControls) {
                break;
            }
            const QJsonObject co = cv.toObject();
            PluginControl c;
            c.parameter.id = static_cast<quint32>(co.value(QStringLiteral("id")).toInteger());
            c.parameter.name = co.value(QStringLiteral("name")).toString();
            c.parameter.unit = co.value(QStringLiteral("unit")).toString();
            c.parameter.stepCount =
                std::clamp(co.value(QStringLiteral("steps")).toInt(), 0, kMaxSteps);
            c.parameter.isSwitch = c.parameter.stepCount == 1;
            c.parameter.defaultValue = static_cast<float>(
                std::clamp(co.value(QStringLiteral("default")).toDouble(), 0.0, 1.0));
            c.value = static_cast<float>(
                std::clamp(co.value(QStringLiteral("value")).toDouble(), 0.0, 1.0));
            c.text = co.value(QStringLiteral("text")).toString();
            s.controls.push_back(c);
        }
        m_states.insert(o.value(QStringLiteral("slice")).toInt(-1), s);
    }
    if (loading) {
        m_loadingSince.start();
    } else {
        m_loadingSince.invalidate();
    }
}

bool RxPluginsFacade::coreIsLoading() const
{
    return m_loadingSince.isValid() && m_loadingSince.elapsed() < kLoadingGraceMs;
}

bool RxPluginsFacade::applyStationValue(const QByteArray& propertyName, const QVariant& value)
{
    if (propertyName == "catalog") {
        const QString next = value.toString();
        if (!m_controller && next != m_catalog) {
            const bool wasAvailable = m_available;
            m_catalog = next;
            parseCatalog();
            emit catalogChanged();
            if (m_available != wasAvailable) {
                emit availabilityChanged();
            }
        }
        return true;
    }
    if (propertyName == "slices") {
        const QString next = value.toString();
        if (!m_controller && next != m_slices) {
            m_slices = next;
            parseSlices();
            emit slicesChanged();
        }
        return true;
    }
    if (propertyName == "revision") {
        const quint32 next = value.toUInt();
        if (!m_controller && next != m_revision) {
            m_revision = next;
            emit revisionChanged();
        }
        return true;
    }
    return false;
}

void RxPluginsFacade::clearStationValues()
{
    if (m_controller) {
        return;
    }
    const bool had = !m_catalog.isEmpty() || !m_slices.isEmpty() || m_revision != 0;
    m_catalog.clear();
    m_slices.clear();
    m_revision = 0;
    m_available = false;
    m_scanning = false;
    m_olderAppConnected = false;
    m_plugins.clear();
    m_failures.clear();
    m_states.clear();
    m_loadingSince.invalidate();
    if (had) {
        emit catalogChanged();
        emit slicesChanged();
        emit revisionChanged();
    }
    emit availabilityChanged();
}

} // namespace NereusSDR
