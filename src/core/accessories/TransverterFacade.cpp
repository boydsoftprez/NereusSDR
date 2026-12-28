// no-port-check: NereusSDR-original. See TransverterFacade.h.
// Modification history (NereusSDR):
//   2026-12-28 - Transverters (VHF0-VHF13): a remote window is told when the
//                link comes up or goes. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): on or off counts as a transmit
//                setting. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
#include "core/accessories/TransverterFacade.h"

#include "core/HardwareProfile.h"
#include "core/IoBoardHl2.h"
#include "core/SkuUiProfile.h"
#include "core/UnbuiltFeatureList.h"
#include "core/session/IStationLink.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <array>
#include <cmath>
#include <optional>

namespace NereusSDR {

namespace {

QJsonObject fieldsOf(const Transverter& t)
{
    return QJsonObject{{QStringLiteral("name"), t.name},
                       {QStringLiteral("enabled"), t.enabled},
                       {QStringLiteral("beginMhz"), t.beginMhz},
                       {QStringLiteral("endMhz"), t.endMhz},
                       {QStringLiteral("loMhz"), t.loMhz},
                       {QStringLiteral("loErrorKhz"), t.loErrorKhz},
                       {QStringLiteral("rxGainDb"), t.rxGainDb},
                       {QStringLiteral("input"), jackKey(t.input)},
                       {QStringLiteral("transmitThrough"), transmitThroughKey(t.txThrough)}};
}

/// Writes the fields named over `t`. False when one is not a transverter's
/// or not in its form; `t` is then not to be used.
bool writeFields(const QJsonObject& fields, Transverter& t)
{
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        const QString key = it.key();
        const QJsonValue value = it.value();
        const auto number = [&value](double& field) {
            field = value.toDouble();
            return value.isDouble();
        };
        bool ok = false;
        if (key == QLatin1String("name")) {
            t.name = value.toString();
            ok = value.isString();
        } else if (key == QLatin1String("enabled")) {
            t.enabled = value.toBool();
            ok = value.isBool();
        } else if (key == QLatin1String("beginMhz")) {
            ok = number(t.beginMhz);
        } else if (key == QLatin1String("endMhz")) {
            ok = number(t.endMhz);
        } else if (key == QLatin1String("loMhz")) {
            ok = number(t.loMhz);
        } else if (key == QLatin1String("loErrorKhz")) {
            ok = number(t.loErrorKhz);
        } else if (key == QLatin1String("rxGainDb")) {
            ok = number(t.rxGainDb);
        } else if (key == QLatin1String("input")) {
            const std::optional<RxJack> jack = jackFromKey(value.toString());
            t.input = jack.value_or(t.input);
            ok = jack.has_value();
        } else if (key == QLatin1String("transmitThrough")) {
            const std::optional<TransmitThrough> through =
                transmitThroughFromKey(value.toString());
            t.txThrough = through.value_or(t.txThrough);
            ok = through.has_value();
        }
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool withinSetupLimits(const Transverter& t)
{
    const auto inside = [](double value, double low, double high) {
        return value >= low && value <= high;
    };
    return inside(t.beginMhz, 0.0, TransverterFacade::kMaxFrequencyMhz)
        && inside(t.endMhz, 0.0, TransverterFacade::kMaxFrequencyMhz)
        && inside(t.loMhz, TransverterFacade::kMinLoMhz, TransverterFacade::kMaxLoMhz)
        && inside(t.rxGainDb, -TransverterFacade::kMaxRxGainDb, TransverterFacade::kMaxRxGainDb);
}

QString goneReason() { return QStringLiteral("That transverter is no longer on the Core."); }

} // namespace

TransverterFacade::TransverterFacade(RadioModel* model)
    : QObject(model)
    , m_model(model)
{
    if (isRemote()) {
        // The Core's values arrive before the link counts as ready, so its
        // coming up is a change of its own; so is its loss.
        m_reasonTold = unavailableReason();
        connect(m_model, &RadioModel::stationLinkStateChanged, this, [this]() {
            const QString now = unavailableReason();
            if (now != m_reasonTold) {
                m_reasonTold = now;
                emit changed();
            }
        });
        return;
    }
    const TransverterTable& table = m_model->transverterTable();
    connect(&table, &TransverterTable::slotChanged, this, &TransverterFacade::refresh);
    connect(&table, &TransverterTable::slotRemoved, this, &TransverterFacade::refresh);
    connect(&table, &TransverterTable::tunePowerFromTransverterChanged, this,
            &TransverterFacade::refresh);
    // The table is loaded for a radio with none set up without a change.
    connect(m_model, &RadioModel::currentRadioChanged, this, &TransverterFacade::refresh);
    connect(m_model, &RadioModel::connectionStateChanged, this, &TransverterFacade::refresh);
    refresh();
}

bool TransverterFacade::isRemote() const { return m_model->role() == RadioModel::Role::Remote; }

void TransverterFacade::refresh()
{
    QString next;
    if (UnbuiltFeatures::isBuilt(UnbuiltFeature::Transverters)) {
        const TransverterTable& table = m_model->transverterTable();
        QJsonArray list;
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            if (table.slot(slot).used) {
                QJsonObject entry = fieldsOf(table.slot(slot));
                entry.insert(QStringLiteral("slot"), slot);
                list.append(entry);
            }
        }
        next = QString::fromUtf8(
            QJsonDocument(QJsonObject{{QStringLiteral("ready"), hasRadio()},
                                      {QStringLiteral("tunePowerFromTransverter"),
                                       table.tunePowerFromTransverter()},
                                      {QStringLiteral("transverters"), list}})
                .toJson(QJsonDocument::Compact));
    }
    if (next != m_json) {
        m_json = next;
        ++m_revision;
        emit changed();
    }
}

QString TransverterFacade::unavailableReason() const
{
    if (!isRemote()) {
        return {};
    }
    const IStationLink* const link = m_model->stationLink();
    if (link == nullptr || !link->stationLinkReady()) {
        return QStringLiteral("Connect to the Core to change its transverters.");
    }
    return link->transvertersAvailable()
        ? QString()
        : QStringLiteral("This Core cannot share its transverters with this app. Updating the "
                         "Core may help.");
}

bool TransverterFacade::hasRadio() const
{
    return isRemote() ? m_stationReady : !m_model->transverterTable().mac().isEmpty();
}

// ── Edits from Setup ─────────────────────────────────────────────────────

void TransverterFacade::send(const QString& verb, const QJsonObject& arguments)
{
    IStationLink* const link = m_model->stationLink();
    const IStationLink::CommandOutcome outcome = link != nullptr
        ? link->sendTransverterCommand(verb, arguments)
        : IStationLink::CommandOutcome{false, unavailableReason()};
    if (!outcome.sent) {
        restoreStationValues();
        m_model->reportStationSliceCommandRejected(outcome.reason);
    }
}

bool TransverterFacade::setSlot(int slot, const Transverter& value)
{
    TransverterTable& table = m_model->transverterTable();
    if (!isRemote()) {
        return table.setSlot(slot, value);
    }
    const Transverter before = table.slot(slot);
    table.setBoardCapabilities(m_model->boardCapabilities());
    if (!before.used || !table.setSlot(slot, value)) {
        return false;
    }
    // Only what changed: the rest may be newer on the Core than here.
    const QJsonObject was = fieldsOf(before);
    QJsonObject fields = fieldsOf(table.slot(slot));
    for (const QString& key : fields.keys()) {
        if (was.value(key) == fields.value(key)) {
            fields.remove(key);
        }
    }
    if (!fields.isEmpty()) {
        send(QStringLiteral("transverter.set"),
             QJsonObject{{QStringLiteral("slot"), slot}, {QStringLiteral("fields"), fields}});
    }
    return true;
}

int TransverterFacade::addSlot()
{
    if (isRemote()) {
        send(QStringLiteral("transverter.add"), {});
        return -1;
    }
    return m_model->transverterTable().addSlot();
}

void TransverterFacade::removeSlot(int slot)
{
    if (isRemote()) {
        send(QStringLiteral("transverter.remove"), QJsonObject{{QStringLiteral("slot"), slot}});
        return;
    }
    m_model->transverterTable().removeSlot(slot);
}

void TransverterFacade::setTunePowerFromTransverter(bool on)
{
    if (m_model->transverterTable().tunePowerFromTransverter() == on) {
        return;
    }
    m_model->transverterTable().setTunePowerFromTransverter(on);
    if (isRemote()) {
        send(QStringLiteral("transverter.setTunePower"),
             QJsonObject{{QStringLiteral("enabled"), on}});
    }
}

void TransverterFacade::setPower(int slot, int percent)
{
    if (isRemote()) {
        send(QStringLiteral("transverter.setPower"),
             QJsonObject{{QStringLiteral("slot"), slot}, {QStringLiteral("percent"), percent}});
        return;
    }
    m_model->transmitModel().setPowerForBand(bandForTransverterSlot(slot), percent);
}

// ── The Core's side of a remote edit ─────────────────────────────────────

QString TransverterFacade::applyRemoteEdit(int slot, const QJsonObject& fields)
{
    TransverterTable& table = m_model->transverterTable();
    const Transverter now = table.slot(slot);
    if (!now.used) {
        return goneReason();
    }
    Transverter next = now;
    if (fields.isEmpty() || !writeFields(fields, next)) {
        return QStringLiteral("The transverter change was not understood.");
    }
    if (next.input != now.input && next.input != RxJack::SameAsIfBand
        && !offeredJacks(m_model->boardCapabilities(),
                         skuUiProfileFor(m_model->hardwareProfile().model),
                         m_model->ioBoard().isDetected()).contains(next.input)) {
        return QStringLiteral("The radio does not have that input.");
    }
    if (next.enabled && next.beginMhz < next.endMhz
        && !TransverterTable::ifTunable(next, m_model->boardCapabilities())) {
        return QStringLiteral("The radio cannot tune this transverter's IF.");
    }
    if (!withinSetupLimits(next) || !table.setSlot(slot, next)) {
        return QStringLiteral("The Core cannot use this transverter. Check its name, range and "
                              "LO.");
    }
    return {};
}

bool TransverterFacade::changesTransmit(const QJsonObject& fields)
{
    for (const char* const name : {"enabled", "beginMhz", "endMhz", "loMhz", "loErrorKhz",
                                   "transmitThrough"}) {
        if (fields.contains(QLatin1String(name))) {
            return true;
        }
    }
    return false;
}

QString TransverterFacade::applyRemoteRemove(int slot)
{
    if (!m_model->transverterTable().slot(slot).used) {
        return goneReason();
    }
    // Setup's own rule: removing one clears its pins and drive.
    if (m_model->isCoreOnAir()) {
        return RadioModel::onAirReason();
    }
    m_model->transverterTable().removeSlot(slot);
    return {};
}

QString TransverterFacade::applyRemotePower(int slot, int percent)
{
    const Transverter transverter = m_model->transverterTable().slot(slot);
    if (!transverter.used) {
        return goneReason();
    }
    if (transverter.txThrough == TransmitThrough::ReceiveOnly) {
        return QStringLiteral("%1 is receive only.").arg(transverter.name);
    }
    if (percent < 0 || percent > 100) {
        return QStringLiteral("Power is from 0 to 100%.");
    }
    m_model->transmitModel().setPowerForBand(bandForTransverterSlot(slot), percent);
    return {};
}

// ── A remote window's copy ───────────────────────────────────────────────

bool TransverterFacade::applyStationValue(const QByteArray& propertyName, const QVariant& value)
{
    if (propertyName == "revision") {
        m_revision = value.toUInt();
        return true;
    }
    if (propertyName != "json") {
        return false;
    }
    if (isRemote()) {
        m_json = value.toString();
        restoreStationValues();
    }
    return true;
}

void TransverterFacade::restoreStationValues()
{
    if (!isRemote()) {
        return;
    }
    const QJsonObject document = QJsonDocument::fromJson(m_json.toUtf8()).object();
    std::array<Transverter, kTransverterCount> table{};
    const QJsonArray list = document.value(QStringLiteral("transverters")).toArray();
    for (const QJsonValue& entry : list) {
        QJsonObject fields = entry.toObject();
        const int slot = fields.take(QStringLiteral("slot")).toInt(-1);
        Transverter transverter;
        if (slot >= 0 && slot < kTransverterCount && writeFields(fields, transverter)) {
            transverter.used = true;
            table[static_cast<std::size_t>(slot)] = transverter;
        }
    }
    m_stationReady = document.value(QStringLiteral("ready")).toBool();
    m_model->transverterTable().showStationTable(
        table, document.value(QStringLiteral("tunePowerFromTransverter")).toBool());
    emit changed();
}

void TransverterFacade::clearStationValues()
{
    if (!isRemote() || (m_json.isEmpty() && !m_stationReady)) {
        return;
    }
    m_json.clear();
    m_revision = 0;
    restoreStationValues();
}

} // namespace NereusSDR
