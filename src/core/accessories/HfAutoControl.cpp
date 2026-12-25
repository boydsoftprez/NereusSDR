// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. The command bytes are facts from WB0Z
// ShackControl, cited below. None of its code is used.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "HfAutoControl.h"

#include "HfAutoMonitor.h"
#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <array>
#include <utility>

namespace NereusSDR {
namespace {
using Command = HfAutoControl::Command;
using Mode = HfAutoReport::Mode;

// gauthig/wb0z-ShackControl server/services/tuner.js:27-39 and 266-281
// [@bce6829]: a frame is 7A, the command, a value and a checksum that makes
// the frame add up to zero. The frequency goes as five digits of kHz between
// two "button off" frames, and the first one after connecting goes twice,
// 400 ms apart. No command has been tried on a real tuner.
constexpr quint8 kHeader = 0x7a;
constexpr quint8 kButtonOff = 0x56;
constexpr quint8 kSetFrequency = 0x74;
constexpr int kFrequencyDigits = 5;
constexpr int kLimitKhz = 60000;
constexpr qint64 kRepeatMs = 400;

struct Entry {
    Command command;
    quint8 code;
    const char* name;
};
constexpr std::array kCommands{
    Entry{Command::Auto, 0x61, "auto"},
    Entry{Command::Bypass, 0x62, "bypass"},
    Entry{Command::Antenna1, 0x31, "antenna1"},
    Entry{Command::Antenna2, 0x32, "antenna2"},
    Entry{Command::Antenna3, 0x33, "antenna3"},
    Entry{Command::SetFrequency, kSetFrequency, "frequency"},
};

// NereusSDR limits.
constexpr int kTickMs = 100;
constexpr qint64 kConfirmMs = 3000;
constexpr qint64 kSettledMs = 1000;
// The frequency the radio comes up on after connecting is not a change.
constexpr qint64 kConnectMs = 3000;
constexpr qint64 kRequestMs = 1000;
constexpr int kMaxReply = 4096;
constexpr int kMaxText = 256;

const QString kPortKey = QStringLiteral("HfAuto/ControlPort");
const QString kFollowKey = QStringLiteral("HfAuto/FollowTransmitFrequency");

const Entry& entry(Command command)
{
    for (const auto& item : kCommands) {
        if (item.command == command) { return item; }
    }
    return kCommands.front();
}

QByteArray frame(QByteArray body)
{
    quint8 sum = 0;
    for (const char byte : body) { sum += quint8(byte); }
    return body.append(char(quint8(0 - sum)));
}

QByteArray simple(quint8 code)
{
    return frame(QByteArray(1, char(kHeader)) + char(code) + '\0');
}

bool saved(const QString& key)
{
    return AppSettings::instance().value(key, QStringLiteral("False")).toString() == QLatin1String("True");
}

bool matches(const HfAutoReport& report, Command command, int khz)
{
    const bool operating = report.mode == Mode::Auto || report.mode == Mode::Manual || report.mode == Mode::Bypass;
    switch (command) {
    case Command::Auto: return report.mode == Mode::Auto;
    case Command::Bypass: return report.mode == Mode::Bypass;
    case Command::Antenna1: return operating && report.antenna == 1;
    case Command::Antenna2: return operating && report.antenna == 2;
    case Command::Antenna3: return operating && report.antenna == 3;
    case Command::SetFrequency: return operating && report.frequencyKhz == khz;
    }
    return false;
}

QString json(const QJsonObject& object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
} // namespace

HfAutoControl::HfAutoControl(HfAutoMonitor* input, RadioModel* radio)
    : QObject(input), m_input(input), m_radio(radio)
{
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, [this] { tick(m_input->now()); });
}

QByteArray HfAutoControl::bytes(Command command, int khz)
{
    if (command != Command::SetFrequency) { return simple(entry(command).code); }
    const QByteArray digits = QByteArray::number(khz).rightJustified(kFrequencyDigits, '0');
    const QByteArray body = QByteArray(1, char(kHeader)) + char(kSetFrequency) + QByteArray(2, '\0') + digits;
    return simple(kButtonOff) + frame(body) + simple(kButtonOff);
}

bool HfAutoControl::allowsPort(const QString& port)
{
    return !port.isEmpty() && AppSettings::instance().value(kPortKey).toString() == port;
}

bool HfAutoControl::onCore() const
{
    return m_input->source() == HfAutoMonitor::Source::Core;
}

bool HfAutoControl::onAir() const
{
    return m_radio && m_radio->isConnected()
        && (m_radio->isCoreOnAir() || m_radio->stationOnAirRefusal(nullptr));
}

int HfAutoControl::transmitKhz() const
{
    return m_radio && m_radio->isConnected()
        ? int(m_radio->txFrequencyForSlice(m_radio->txBoundSlice()) / 1000) : 0;
}

HfAutoControl::View HfAutoControl::view() const
{
    View result;
    switch (m_input->source()) {
    case HfAutoMonitor::Source::Idle:
        result.allowRefusal = tr("Choose the tuner's input and click Start first.");
        break;
    case HfAutoMonitor::Source::Replay:
    case HfAutoMonitor::Source::Demo:
        result.allowRefusal = tr("There is no tuner behind recorded data.");
        break;
    case HfAutoMonitor::Source::Core:
        if (m_coreOffered) { return m_core; }
        result.allowRefusal = tr("Update the Core to control its tuner.");
        break;
    case HfAutoMonitor::Source::Desktop:
        result.allowed = m_output != nullptr;
        result.following = saved(kFollowKey);
        break;
    }
    if (!result.allowRefusal.isEmpty()) {
        result.refusal = result.frequencyRefusal = result.allowRefusal;
        return result;
    }
    result.status = m_status;
    const auto report = m_input->report();
    if (!m_output) {
        result.refusal = tr("Turn on Allow control first.");
    } else if (onAir()) {
        result.refusal = tr("Wait until the radio stops transmitting.");
    } else if (!report) {
        result.refusal = tr("The tuner is not sending reports.");
    } else if (report->mode == Mode::Startup || report->mode == Mode::Setup || report->mode == Mode::Unknown) {
        result.refusal = tr("The tuner is starting up or in its setup menu.");
    }
    const int khz = transmitKhz();
    result.frequencyRefusal = !result.refusal.isEmpty() ? result.refusal
        : !m_radio || !m_radio->isConnected() ? tr("Connect to the radio first.")
        : khz < 1 || khz >= kLimitKhz ? tr("The tuner cannot take this transmit frequency.") : QString();
    return result;
}

void HfAutoControl::setAllowed(bool allowed)
{
    if (onCore()) {
        if (!m_coreOffered) { return; }
        m_request = 0;
        emit requestCore(json({{"action", "allow"}, {"on", allowed}}));
        return;
    }
    if (m_input->source() != HfAutoMonitor::Source::Desktop || allowed == (m_output != nullptr)) { return; }
    const QString port = m_input->port();
    const bool serving = m_input->serving();
    AppSettings::instance().setValue(kPortKey, allowed ? port : QString());
    if (!m_input->openSerial(port, serving) && allowed) {
        // Keep the readings when only the sending side is refused.
        AppSettings::instance().setValue(kPortKey, QString());
        if (m_input->openSerial(port, serving)) { m_status = tr("The port could not be opened for control."); }
    }
}

void HfAutoControl::setFollowing(bool following)
{
    if (onCore()) {
        if (!m_coreOffered) { return; }
        m_request = 0;
        emit requestCore(json({{"action", "follow"}, {"on", following}}));
        return;
    }
    AppSettings::instance().setValue(kFollowKey, following ? QStringLiteral("True") : QStringLiteral("False"));
    // Turning it on brings the tuner to where the radio already is.
    m_followedKhz = 0;
}

bool HfAutoControl::send(Command command)
{
    if (onCore()) {
        if (!m_coreOffered) { return false; }
        m_request = 0;
        emit requestCore(json({{"action", "send"}, {"command", QLatin1String(entry(command).name)}}));
        return true;
    }
    const View now = view();
    const bool frequency = command == Command::SetFrequency;
    if (!(frequency ? now.frequencyRefusal : now.refusal).isEmpty()) { return false; }
    const int khz = frequency ? transmitKhz() : 0;
    if (frequency) { m_followedKhz = khz; }
    const QByteArray data = bytes(command, khz);
    if (m_output->write(data) != data.size()) {
        m_status = tr("The port did not take the command.");
        return false;
    }
    m_asked = Asked{command, khz, m_input->now()};
    m_status = tr("Waiting for the tuner to confirm.");
    if (frequency) {
        m_repeatAt = std::exchange(m_firstFrequency, false) ? m_input->now() + kRepeatMs : -1;
        m_repeatKhz = khz;
    }
    return true;
}

void HfAutoControl::attach(QIODevice* output)
{
    m_output = output;
    m_status.clear();
    m_asked.reset();
    m_firstFrequency = true;
    m_repeatAt = -1;
    m_connectedAt = -1;
    output ? m_timer.start() : m_timer.stop();
}

void HfAutoControl::tick(qint64 now)
{
    if (!m_output) { return; }
    if (m_asked) {
        const auto report = m_input->report();
        if (report && m_input->receivedAt() > m_asked->atMs && matches(*report, m_asked->command, m_asked->khz)) {
            m_asked.reset();
            m_status.clear();
        } else if (now - m_asked->atMs >= kConfirmMs) {
            m_asked.reset();
            m_status = tr("The tuner did not confirm.");
        }
    }
    if (m_repeatAt >= 0 && now >= m_repeatAt) {
        m_repeatAt = -1;
        // Keyed in between: the next frequency goes twice instead.
        if (onAir()) {
            m_firstFrequency = true;
        } else {
            m_output->write(bytes(Command::SetFrequency, m_repeatKhz));
        }
    }
    follow(now);
}

void HfAutoControl::follow(qint64 now)
{
    if (!m_radio || !m_radio->isConnected()) {
        m_connectedAt = -1;
        return;
    }
    if (m_connectedAt < 0) { m_connectedAt = now; }
    const int khz = transmitKhz();
    if (khz != m_seenKhz) {
        m_seenKhz = khz;
        m_seenAt = now;
    }
    if (!saved(kFollowKey) || now - m_connectedAt < kConnectMs) {
        m_followedKhz = khz;
        return;
    }
    if (khz != m_followedKhz && now - m_seenAt >= kSettledMs) { send(Command::SetFrequency); }
}

void HfAutoControl::offerCore(bool offered)
{
    if (offered == m_coreOffered) { return; }
    m_coreOffered = offered;
    m_request = 0;
    m_sent = -1;
    m_core = {};
    m_core.allowRefusal = m_core.refusal = m_core.frequencyRefusal = tr("Waiting for the Core");
}

void HfAutoControl::pollCore()
{
    const qint64 now = m_input->now();
    if (onCore() && m_coreOffered && (m_sent < 0 || now - m_sent >= kRequestMs)) {
        emit requestCore(json({{"action", "read"}}));
    }
}

bool HfAutoControl::beginRequest(quint32 id)
{
    if (!id || !m_coreOffered || !onCore()
        || (m_request && m_sent >= 0 && m_input->now() - m_sent < kRequestMs)) {
        return false;
    }
    m_request = id;
    m_sent = m_input->now();
    return true;
}

void HfAutoControl::acceptReply(quint32 id, const QString& reply)
{
    if (!id || id != m_request || !m_coreOffered) { return; }
    m_request = 0;
    const auto object = reply.size() <= kMaxReply
        ? QJsonDocument::fromJson(reply.toUtf8()).object() : QJsonObject{};
    if (!object.value("allowed").isBool() || !object.value("following").isBool()) {
        m_core.status = tr("The Core did not take that.");
        return;
    }
    const auto text = [&](const char* name) {
        return object.value(QLatin1String(name)).toString().left(kMaxText);
    };
    m_core = {object.value("allowed").toBool(), object.value("following").toBool(), {},
              text("refusal"), text("frequencyRefusal"), text("status")};
}

QString HfAutoControl::answer(const QString& request)
{
    if (!m_input->serving() || m_input->source() != HfAutoMonitor::Source::Desktop
        || request.size() > kMaxReply) {
        return {};
    }
    const auto object = QJsonDocument::fromJson(request.toUtf8()).object();
    const QString action = object.value("action").toString();
    const bool on = object.value("on").toBool();
    if (action == QLatin1String("allow") && object.size() == 2 && object.value("on").isBool()) {
        setAllowed(on);
        // The port may not have come back, for example with the cable out.
        if (m_input->source() != HfAutoMonitor::Source::Desktop) { return {}; }
    } else if (action == QLatin1String("follow") && object.size() == 2 && object.value("on").isBool()) {
        setFollowing(on);
    } else if (action == QLatin1String("send") && object.size() == 2) {
        const QString name = object.value("command").toString();
        const auto item = std::find_if(kCommands.begin(), kCommands.end(),
                                       [&](const Entry& one) { return name == QLatin1String(one.name); });
        if (item == kCommands.end()) { return {}; }
        send(item->command);
    } else if (action != QLatin1String("read") || object.size() != 1) {
        return {};
    }
    const View now = view();
    return json({{"allowed", now.allowed}, {"following", now.following}, {"refusal", now.refusal},
                 {"frequencyRefusal", now.frequencyRefusal}, {"status", now.status}});
}
} // namespace NereusSDR
