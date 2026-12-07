// SPDX-License-Identifier: GPL-3.0-or-later
// =================================================================
// src/core/StationRotorController.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-native. See StationRotorController.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-10-08: Created by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code. Rotor control plan, Task 3c.
//   2026-10-08: Bench fix: the serial port list offers USB serial
//               adapters first and leaves out console ports. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08: Final review fixes: a reversed hold stops before the new
//               direction; the host scan runs on a worker thread; one
//               setup check for RadioModel and the dispatcher
//               (configFromSetup). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-05: Issue 836: configureRotor takes a serial port the scan
//               does not list when its path exists (a udev symlink).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-06: Issue 836 review: a typed port the scan does not list is
//               taken only when it is a character device under /dev (a
//               link is followed) on Linux and macOS; Windows keeps to the
//               scanned COMn ports. A remote window cannot make the Core
//               open any file. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-06: Issue 836 review, second fix: the device must also have a
//               serial port's name (tty*, cu.*, rfcomm*), checked before
//               the open, so /dev/watchdog or /dev/null is never opened.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/StationRotorController.h"

#include "core/AppSettings.h"
#include "core/RotctldProcess.h"
#include "core/RotorHeading.h"
#include "core/RotorModels.h"
#include "core/RotorRoute.h"
#include "core/SpotSourceHost.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QPromise>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QThreadPool>

#ifdef HAVE_SERIALPORT
#include <QSerialPortInfo>
#endif

#include <algorithm>
#include <cmath>
#include <memory>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

namespace NereusSDR {

Q_LOGGING_CATEGORY(lcRotorController, "nereus.rotor.controller")

namespace {

// Core-owned settings (contract, "Core-owned settings").
const QString kKeyDriver      = QStringLiteral("Rotor/Driver");
const QString kKeySerialPort  = QStringLiteral("Rotor/SerialPort");
const QString kKeyBaud        = QStringLiteral("Rotor/Baud");
const QString kKeyHost        = QStringLiteral("Rotor/Host");
const QString kKeyPort        = QStringLiteral("Rotor/Port");
const QString kKeyHamlibModel = QStringLiteral("Rotor/HamlibModel");
const QString kKeyAxes        = QStringLiteral("Rotor/Axes");
const QString kKeyEndStop     = QStringLiteral("Rotor/EndStop");
const QString kKeyRangeDeg    = QStringLiteral("Rotor/RangeDeg");
const QString kKeyOffsetDeg   = QStringLiteral("Rotor/OffsetDeg");
const QString kKeyPresets     = QStringLiteral("Rotor/Presets");

// The elevation a target may ask for (contract, "Refusals").
constexpr double kMaxElevationDeg = 90.0;

int intSetting(const QString& key, int fallback)
{
    bool ok = false;
    const int v = AppSettings::instance().value(key).toString().toInt(&ok);
    return ok ? v : fallback;
}

bool isSerialDriver(RotorDriver driver)
{
    return driver == RotorDriver::Gs232a || driver == RotorDriver::Gs232b
        || driver == RotorDriver::RotctldStarted;
}

void setReason(QString* reason, const QString& text)
{
    if (reason) { *reason = text; }
}

QStringList systemSerialPorts()
{
    QList<StationRotorController::SerialPortCandidate> ports;
#ifdef HAVE_SERIALPORT
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& info : infos) {
        StationRotorController::SerialPortCandidate port;
#ifdef Q_OS_WIN
        // "COM4": what QSerialPort and rotctld's -r take on Windows.
        port.name = info.portName();
#else
        // "/dev/ttyUSB0": rotctld's -r needs the full path.
        port.name = info.systemLocation();
#endif
        port.usbVendor = info.hasVendorIdentifier();
        ports.append(port);
    }
#endif
    QStringList consoles;
#ifdef Q_OS_LINUX
    // The kernel's own console (console= on its command line) is never a
    // rotor; one small read of a pseudo-file.
    QFile cmdline(QStringLiteral("/proc/cmdline"));
    if (cmdline.open(QIODevice::ReadOnly)) {
        consoles = StationRotorController::consoleDevicesFromCmdline(
            QString::fromLocal8Bit(cmdline.readAll()));
    }
#endif
    return StationRotorController::orderSerialPorts(ports, consoles);
}

// Issue 836: a port the scan does not list is still one when it is a real
// serial device, such as a udev symlink (/dev/ttyACM-EA4TX -> ttyACM1),
// which QSerialPortInfo never reports. The setup can come from any paired
// remote window, so nothing else is opened: on Linux and macOS the path,
// with any link followed, must be a character device under /dev/ with a
// serial port's name (tty*, cu.* or rfcomm*). The name is checked before
// anything is opened: opening /dev/watchdog arms the hardware watchdog,
// so a check after the open would be too late. On Windows a port is a
// COMn name the scan lists, so nothing more is taken.
bool typedSerialPortAccepted(const QString& port)
{
    if (port.isEmpty()) {
        return false;
    }
#ifdef Q_OS_WIN
    return false;
#else
    if (!QDir::isAbsolutePath(port)) {
        return false;
    }
    // canonicalFilePath follows every link and is empty when the target
    // is not there.
    const QString target = QFileInfo(port).canonicalFilePath();
    if (!target.startsWith(QStringLiteral("/dev/"))) {
        return false;
    }
    // ttyUSB*, ttyACM*, ttyS*, ttyAMA*, tty.* (macOS), cu.* (macOS) and
    // rfcomm* (Bluetooth serial); never null, watchdog, mem or a disk.
    const QString name = QFileInfo(target).fileName();
    if (!name.startsWith(QStringLiteral("tty")) && !name.startsWith(QStringLiteral("cu."))
        && !name.startsWith(QStringLiteral("rfcomm"))) {
        return false;
    }
    struct stat st {};
    if (::stat(QFile::encodeName(target).constData(), &st) != 0) {
        return false;
    }
    return S_ISCHR(st.st_mode);
#endif
}

QString baseName(const QString& port)
{
    const qsizetype slash = port.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? port : port.mid(slash + 1);
}

} // namespace

// ── Refusals (contract, "Refusals"; kept word for word) ─────────────

QString StationRotorController::noRotorReason()
{
    return QStringLiteral("No rotor is set up on this Core.");
}

QString StationRotorController::notConnectedReason()
{
    return QStringLiteral("The rotor is not connected.");
}

QString StationRotorController::azimuthOnlyReason()
{
    return QStringLiteral("This rotor turns in azimuth only.");
}

QString StationRotorController::notANumberReason()
{
    return QStringLiteral("That heading is not a number.");
}

QString StationRotorController::outOfRangeReason()
{
    return QStringLiteral("That heading is outside the rotor's range.");
}

QString StationRotorController::noGridReason()
{
    return QStringLiteral("Set your grid square in Setup to turn the beam to spots.");
}

QString StationRotorController::callNotPlacedReason()
{
    return QStringLiteral("That callsign could not be placed.");
}

QString StationRotorController::rotctldMissingReason()
{
    return RotctldProcess::notInstalledReason();
}

QString StationRotorController::unknownSerialPortReason()
{
    return QStringLiteral("That serial port is not on the Core's computer.");
}

// A configureRotor of the right kinds whose values cannot be used
// (contract, "Refusals"): a driver, axes or end stop outside its table, a
// port outside 1 to 65535, a baud of 0 or below, a range other than 360
// or 450, a Hamlib model of 0 or below with driver 4, or an offset that is
// NaN or infinite.
QString StationRotorController::setupInvalidReason()
{
    return QStringLiteral("That rotor setup is not valid.");
}

std::optional<RotorConfig> StationRotorController::configFromSetup(
    int driver, const QString& serialPort, int baud, const QString& host, int port,
    int hamlibModel, int axes, int endStop, int rangeDeg, double offsetDeg)
{
    if (driver < static_cast<int>(RotorDriver::None)
        || driver > static_cast<int>(RotorDriver::RotctldStarted)
        || axes < static_cast<int>(RotorAxes::Azimuth)
        || axes > static_cast<int>(RotorAxes::AzimuthElevation)
        || endStop < static_cast<int>(RotorRoute::EndStop::None)
        || endStop > static_cast<int>(RotorRoute::EndStop::South)
        || port < 1 || port > 65535
        || baud <= 0
        || (static_cast<double>(rangeDeg) != RotorRoute::kFullTurnDeg
            && static_cast<double>(rangeDeg) != RotorRoute::kOverlapRangeDeg)
        || (driver == static_cast<int>(RotorDriver::RotctldStarted) && hamlibModel <= 0)
        || !std::isfinite(offsetDeg)) {
        return std::nullopt;
    }
    RotorConfig config;
    config.driver = static_cast<RotorDriver>(driver);
    config.serialPort = serialPort;
    config.baud = baud;
    config.host = host;
    config.port = static_cast<quint16>(port);
    // The contract: Hamlib's model belongs to driver 4 only.
    config.hamlibModel = config.driver == RotorDriver::RotctldStarted ? hamlibModel : 0;
    config.axes = static_cast<RotorAxes>(axes);
    config.endStop = static_cast<RotorRoute::EndStop>(endStop);
    config.rangeDeg = static_cast<double>(rangeDeg);
    config.offsetDeg = offsetDeg;
    return config;
}

// ── Life ─────────────────────────────────────────────────────────────

StationRotorController::StationRotorController(QObject* parent)
    : QObject(parent)
    , m_connection(new RotorConnection(this))
    , m_portLister(&systemSerialPorts)
{
    connect(&m_scan, &QFutureWatcherBase::finished, this, [this]() {
        if (m_scan.future().resultCount() < 1) { return; }
        const HostScan scan = m_scan.result();
        m_hostPorts = scan.ports;
        m_hostRotctld = scan.rotctld;
        emit hostScanned();
    });

    m_holdTimer.setSingleShot(true);
    // A coarse timer may fire 5% early; the lapse is 750 ms, not 712.
    m_holdTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_holdTimer, &QTimer::timeout, this, &StationRotorController::onHoldLapsed);

    connect(m_connection, &RotorConnection::connected, this, [this]() {
        m_fault.clear();
        setPhase(RotorConnectionPhase::Connected);
    });
    connect(m_connection, &RotorConnection::disconnected, this, [this]() {
        endHold();
        setPhase(m_wantConnected ? RotorConnectionPhase::Retrying
                                 : RotorConnectionPhase::Disconnected,
                 m_connectionError);
        emit positionChanged();
    });
    connect(m_connection, &RotorConnection::connectionFailed, this,
            [this](const QString& reason) {
        m_fault = reason;
        setPhase(RotorConnectionPhase::Error, reason);
    });
    connect(m_connection, &RotorConnection::reconnectScheduled, this, [this](int, int) {
        setPhase(RotorConnectionPhase::Retrying, m_connectionError);
    });
    connect(m_connection, &RotorConnection::positionUpdated, this, [this]() {
        emit positionChanged();
        emit stateChanged();
    });
    connect(m_connection, &RotorConnection::positionFreshChanged, this, [this](bool) {
        emit positionChanged();
        emit stateChanged();
    });
    connect(m_connection, &RotorConnection::turningChanged, this, [this](bool) {
        emit stateChanged();
    });
    connect(m_connection, &RotorConnection::rotorError, this,
            [this](int, const QString& reason) {
        m_fault = reason;
        emit stateChanged();
    });
}

StationRotorController::~StationRotorController()
{
    // No signals to an owner that is itself being torn down.
    const QSignalBlocker block(this);
    m_holdTimer.stop();
}

void StationRotorController::start()
{
    loadSettings();
    connectNow();
}

void StationRotorController::setCallsignLocator(CallsignLocator locator)
{
    m_locator = std::move(locator);
}

void StationRotorController::setSerialPortListerForTesting(SerialPortLister lister)
{
    m_portLister = std::move(lister);
}

// ── Settings ─────────────────────────────────────────────────────────

void StationRotorController::loadSettings()
{
    RotorConfig c;   // the contract's defaults
    auto& s = AppSettings::instance();

    const int driver = intSetting(kKeyDriver, static_cast<int>(RotorDriver::None));
    c.driver = (driver >= static_cast<int>(RotorDriver::None)
                && driver <= static_cast<int>(RotorDriver::RotctldStarted))
                   ? static_cast<RotorDriver>(driver)
                   : RotorDriver::None;
    c.serialPort = s.value(kKeySerialPort).toString();
    const int baud = intSetting(kKeyBaud, c.baud);
    c.baud = baud > 0 ? baud : c.baud;
    c.host = s.value(kKeyHost).toString();
    const int port = intSetting(kKeyPort, c.port);
    c.port = (port > 0 && port <= 65535) ? static_cast<quint16>(port) : c.port;
    c.hamlibModel = intSetting(kKeyHamlibModel, c.hamlibModel);
    const int axes = intSetting(kKeyAxes, static_cast<int>(c.axes));
    c.axes = axes == static_cast<int>(RotorAxes::AzimuthElevation)
                 ? RotorAxes::AzimuthElevation
                 : RotorAxes::Azimuth;
    const int endStop = intSetting(kKeyEndStop, static_cast<int>(c.endStop));
    c.endStop = (endStop >= static_cast<int>(RotorRoute::EndStop::None)
                 && endStop <= static_cast<int>(RotorRoute::EndStop::South))
                    ? static_cast<RotorRoute::EndStop>(endStop)
                    : c.endStop;
    c.rangeDeg = RotorRoute::clampRangeDeg(
        intSetting(kKeyRangeDeg, static_cast<int>(c.rangeDeg)));
    bool ok = false;
    const double offset = s.value(kKeyOffsetDeg).toString().toDouble(&ok);
    c.offsetDeg = (ok && std::isfinite(offset)) ? offset : 0.0;

    m_config = c;
    m_presets = s.value(kKeyPresets).toString();
}

void StationRotorController::saveSettings() const
{
    auto& s = AppSettings::instance();
    s.setValue(kKeyDriver, QString::number(static_cast<int>(m_config.driver)));
    s.setValue(kKeySerialPort, m_config.serialPort);
    s.setValue(kKeyBaud, QString::number(m_config.baud));
    s.setValue(kKeyHost, m_config.host);
    s.setValue(kKeyPort, QString::number(m_config.port));
    s.setValue(kKeyHamlibModel, QString::number(m_config.hamlibModel));
    s.setValue(kKeyAxes, QString::number(static_cast<int>(m_config.axes)));
    s.setValue(kKeyEndStop, QString::number(static_cast<int>(m_config.endStop)));
    s.setValue(kKeyRangeDeg, QString::number(static_cast<int>(m_config.rangeDeg)));
    s.setValue(kKeyOffsetDeg, QString::number(m_config.offsetDeg, 'g', 10));
}

// ── Connection ───────────────────────────────────────────────────────

void StationRotorController::connectNow()
{
    endHold();
    m_wantConnected = false;
    m_connection->disconnectFromRotor();
    m_connection->configure(m_config);
    m_config = m_connection->config();   // the range as the connection holds it
    m_connectionError.clear();

    if (m_config.driver == RotorDriver::None) {
        setPhase(RotorConnectionPhase::Disabled);
        return;
    }
    m_wantConnected = true;
    setPhase(RotorConnectionPhase::Connecting);
    if (!m_connection->connectToRotor()) {
        // Driver 4 with no rotctld: no retry (connectionFailed has the
        // reason already).
        m_wantConnected = false;
        setPhase(RotorConnectionPhase::Error, m_connection->lastError());
    }
}

void StationRotorController::setPhase(RotorConnectionPhase phase, const QString& error)
{
    m_phase = phase;
    m_connectionError = phase == RotorConnectionPhase::Connected ? QString() : error;
    emit stateChanged();
}

// ── Properties ───────────────────────────────────────────────────────

QString StationRotorController::label() const
{
    const QString port = m_config.serialPort;
    switch (m_config.driver) {
    case RotorDriver::None:
        return {};
    case RotorDriver::Gs232a:
        return QStringLiteral("Yaesu GS-232A on %1").arg(port);
    case RotorDriver::Gs232b:
        return QStringLiteral("Yaesu GS-232B on %1").arg(port);
    case RotorDriver::Rotctld:
        return QStringLiteral("Hamlib's rotctld at %1 port %2")
            .arg(m_config.host)
            .arg(m_config.port);
    case RotorDriver::RotctldStarted: {
        const auto models = commonRotorModels();
        for (const RotorModel& m : models) {
            if (m.hamlibId == m_config.hamlibModel) {
                return QStringLiteral("%1 on %2").arg(m.name, port);
            }
        }
        return QStringLiteral("Hamlib rotor model %1 on %2")
            .arg(m_config.hamlibModel)
            .arg(port);
    }
    }
    return {};
}

QString StationRotorController::serialPort() const
{
    return isSerialDriver(m_config.driver) ? m_config.serialPort : QString();
}

QString StationRotorController::host() const
{
    return m_config.driver == RotorDriver::Rotctld ? m_config.host : QString();
}

QStringList StationRotorController::serialPorts() const
{
    // The lister's order is kept: the system's is orderSerialPorts().
    QStringList ports = m_portLister ? m_portLister() : QStringList{};
    ports.removeDuplicates();
    return ports;
}

QStringList StationRotorController::orderSerialPorts(const QList<SerialPortCandidate>& ports,
                                                     const QStringList& consoleDevices)
{
    static const QStringList kUsbPrefixes = {
        QStringLiteral("ttyUSB"),      QStringLiteral("ttyACM"),
        QStringLiteral("cu.usbserial"), QStringLiteral("cu.usbmodem"),
        QStringLiteral("tty.usbserial"), QStringLiteral("tty.usbmodem")};
    QStringList usb;
    QStringList other;
    for (const SerialPortCandidate& port : ports) {
        const QString base = baseName(port.name);
        if (base.isEmpty() || base.startsWith(QLatin1String("ttyFIQ"))
            || consoleDevices.contains(base)) {
            continue;
        }
        const bool isUsb = port.usbVendor
            || std::any_of(kUsbPrefixes.cbegin(), kUsbPrefixes.cend(),
                           [&base](const QString& prefix) { return base.startsWith(prefix); });
        QStringList& group = isUsb ? usb : other;
        if (!group.contains(port.name)) { group.append(port.name); }
    }
    // Digits compare as numbers (ttyUSB2 before ttyUSB10, COM3 before
    // COM10). Done by hand: QCollator's numeric mode needs ICU, which the
    // Linux Qt builds lack, and without it compares the digits as text.
    const auto byName = [](const QString& a, const QString& b) {
        int i = 0;
        int j = 0;
        while (i < a.size() && j < b.size()) {
            if (a[i].isDigit() && b[j].isDigit()) {
                int iEnd = i;
                int jEnd = j;
                while (iEnd < a.size() && a[iEnd].isDigit()) { ++iEnd; }
                while (jEnd < b.size() && b[jEnd].isDigit()) { ++jEnd; }
                // Leading zeros aside, a longer run is the larger number.
                int iNum = i;
                int jNum = j;
                while (iNum < iEnd - 1 && a[iNum] == QLatin1Char('0')) { ++iNum; }
                while (jNum < jEnd - 1 && b[jNum] == QLatin1Char('0')) { ++jNum; }
                const QStringView na = QStringView(a).mid(iNum, iEnd - iNum);
                const QStringView nb = QStringView(b).mid(jNum, jEnd - jNum);
                if (na.size() != nb.size()) { return na.size() < nb.size(); }
                const int c = na.compare(nb);
                if (c != 0) { return c < 0; }
                i = iEnd;
                j = jEnd;
                continue;
            }
            if (a[i] != b[j]) { return a[i] < b[j]; }
            ++i;
            ++j;
        }
        return (a.size() - i) < (b.size() - j);
    };
    std::sort(usb.begin(), usb.end(), byName);
    std::sort(other.begin(), other.end(), byName);
    return usb + other;
}

QStringList StationRotorController::consoleDevicesFromCmdline(const QString& cmdline)
{
    QStringList devices;
    const QStringList words = cmdline.split(QRegularExpression(QStringLiteral("\\s+")),
                                            Qt::SkipEmptyParts);
    for (const QString& word : words) {
        if (!word.startsWith(QLatin1String("console="))) { continue; }
        const QString device = word.mid(8).section(QLatin1Char(','), 0, 0);
        if (!device.isEmpty() && !devices.contains(device)) { devices.append(device); }
    }
    return devices;
}

bool StationRotorController::rotctldAvailable() const
{
    return !RotctldProcess::findBinary().isEmpty();
}

void StationRotorController::scanHost()
{
    if (m_scan.isRunning()) { return; }
    // The worker gets its own copy of the lister and touches nothing of
    // this object's; the watcher (a member) delivers the answer here, or
    // nowhere if this object has gone by then.
    auto promise = std::make_shared<QPromise<HostScan>>();
    m_scan.setFuture(promise->future());
    promise->start();
    SerialPortLister lister = m_portLister;
    QThreadPool::globalInstance()->start([promise, lister = std::move(lister)]() {
        HostScan scan;
        scan.ports = lister ? lister() : QStringList{};
        scan.ports.removeDuplicates();
        scan.rotctld = !RotctldProcess::findBinary().isEmpty();
        promise->addResult(scan);
        promise->finish();
    });
}

bool StationRotorController::positionFresh() const
{
    return m_connection->positionFresh();
}

double StationRotorController::azimuthDeg() const
{
    return m_connection->azimuthDeg();
}

double StationRotorController::elevationDeg() const
{
    return m_connection->elevationDeg();
}

double StationRotorController::spanPositionDeg() const
{
    if (!m_connection->isConnected()) { return RotorRoute::kUnknownSpanDeg; }
    return m_connection->spanPositionDeg();
}

double StationRotorController::targetAzimuthDeg() const
{
    return m_connection->targetAzimuthDeg();
}

double StationRotorController::targetElevationDeg() const
{
    return m_connection->targetElevationDeg();
}

double StationRotorController::travelDeg() const
{
    if (targetAzimuthDeg() < 0.0) { return 0.0; }
    // On the controller's span, to the target as it was sent (the offset
    // removed): the route the controller takes.
    const RotorRoute::Move move = m_connection->routeToTarget();
    return move.routeKnown ? move.travelDeg : 0.0;
}

bool StationRotorController::routeKnown() const
{
    if (targetAzimuthDeg() < 0.0) { return true; }
    return m_connection->routeToTarget().routeKnown;
}

RotorMotion StationRotorController::motion() const
{
    if (!m_connection->isConnected()) { return RotorMotion::Stopped; }
    if (m_holdActive) { return RotorMotion::Nudging; }
    // The connection clears the target on arrival (within
    // RotorConnection::kArrivedDeg) or when the heading stops changing
    // (RotorConnection::kSettleMs), and on stop.
    if (targetAzimuthDeg() >= 0.0) { return RotorMotion::Turning; }
    return RotorMotion::Stopped;
}

// ── Commands ─────────────────────────────────────────────────────────

bool StationRotorController::turnable(QString* reason) const
{
    if (m_config.driver == RotorDriver::None) {
        setReason(reason, noRotorReason());
        return false;
    }
    if (!m_connection->isConnected()) {
        setReason(reason, notConnectedReason());
        return false;
    }
    return true;
}

bool StationRotorController::acceptTarget(double azimuthDeg, double elevationDeg,
                                          QString* reason)
{
    if (!std::isfinite(azimuthDeg) || !std::isfinite(elevationDeg)) {
        setReason(reason, notANumberReason());
        return false;
    }
    double az = 0.0;
    if (!RotorHeading::accept(azimuthDeg, &az)) {
        setReason(reason, outOfRangeReason());
        return false;
    }
    if (elevationDeg != -1.0) {
        if (m_config.axes != RotorAxes::AzimuthElevation) {
            setReason(reason, azimuthOnlyReason());
            return false;
        }
        if (elevationDeg < 0.0 || elevationDeg > kMaxElevationDeg) {
            setReason(reason, outOfRangeReason());
            return false;
        }
    }
    endHold();
    if (!m_connection->setTarget(az, elevationDeg)) {
        setReason(reason, notConnectedReason());
        emit stateChanged();
        return false;
    }
    emit stateChanged();
    return true;
}

bool StationRotorController::setRotorTarget(double azimuthDeg, double elevationDeg,
                                            QString* reason)
{
    if (!turnable(reason)) { return false; }
    return acceptTarget(azimuthDeg, elevationDeg, reason);
}

bool StationRotorController::turnRotorToCall(const QString& call, bool longPath,
                                             QString* reason)
{
    if (!turnable(reason)) { return false; }
    // The station's grid square, from the same keys the spot reporters
    // read (FreeDvReporter/GridSquare, else User/GridSquare).
    const QString grid = SpotSourceHost::freedvGridSquare();
    if (grid.isEmpty()) {
        setReason(reason, noGridReason());
        return false;
    }
    const QString callsign = call.trimmed().toUpper();
    const std::optional<GeoPosition> where =
        (m_locator && !callsign.isEmpty()) ? m_locator(callsign) : std::nullopt;
    if (!where) {
        setReason(reason, callNotPlacedReason());
        return false;
    }
    const std::optional<double> bearing = GreatCircle::bearingFromGrid(grid, *where);
    if (!bearing) {
        // A grid square that is set but cannot be read places nothing.
        setReason(reason, noGridReason());
        return false;
    }
    const double heading = longPath ? GreatCircle::longPathBearingDeg(*bearing) : *bearing;
    return acceptTarget(heading, -1.0, reason);
}

bool StationRotorController::stopRotor(QString* reason)
{
    if (!turnable(reason)) { return false; }
    endHold();
    m_connection->stop();
    emit stateChanged();
    return true;
}

bool StationRotorController::nudgeRotor(RotorDirection direction, bool active,
                                        quint64 sessionId, QString* reason)
{
    if (!turnable(reason)) { return false; }
    const bool elevation = direction == RotorDirection::Up
                        || direction == RotorDirection::Down;
    if (elevation && m_config.axes != RotorAxes::AzimuthElevation) {
        setReason(reason, azimuthOnlyReason());
        return false;
    }

    // The newest press wins (JJ, 2026-10-08; re-review N3). A window
    // whose hold another window's press took over is overtaken: its
    // repeats are ignored until it lets go and presses again (or goes
    // quiet for kHoldLapseMs, as a hold would lapse).
    const auto overtaken = m_overtaken.find(sessionId);
    if (overtaken != m_overtaken.end()
        && overtaken.value().hasExpired(kHoldLapseMs)) {
        m_overtaken.erase(overtaken);
    }

    if (!active) {
        // The window let go: its hold stops now. An overtaken window
        // letting go leaves the winner's hold alone.
        if (m_overtaken.remove(sessionId) > 0) { return true; }
        if (m_holdActive && m_holdSession == sessionId) {
            endHold();
            m_connection->stop();
            emit stateChanged();
        }
        return true;
    }

    if (m_overtaken.contains(sessionId)) {
        // A repeat from a window that was overtaken.
        m_overtaken[sessionId].start();
        return true;
    }

    if (m_holdActive && m_holdSession != sessionId) {
        // A press from another window takes the hold over.
        qCInfo(lcRotorController) << "a newer press takes the hold over";
        QElapsedTimer heard;
        heard.start();
        m_overtaken.insert(m_holdSession, heard);
        m_holdSession = sessionId;
    }

    if (m_holdActive && m_holdDirection != direction) {
        // A reversal (a quick change of mind, or a newer press the other
        // way): stop, and let the next repeat start the new direction a
        // repeat later, rather than drive straight from one direction
        // into the other (final review M2).
        qCInfo(lcRotorController) << "hold reversed; stopping before the new direction";
        endHold();
        m_connection->stop();
        emit stateChanged();
        return true;
    }
    if (!m_holdActive) {
        if (!m_connection->startMove(direction)) {
            setReason(reason, notConnectedReason());
            return false;
        }
        m_holdActive = true;
        m_holdDirection = direction;
    }
    m_holdSession = sessionId;
    m_holdTimer.start(kHoldLapseMs);
    emit stateChanged();
    return true;
}

void StationRotorController::sessionEnded(quint64 sessionId)
{
    m_overtaken.remove(sessionId);
    if (!m_holdActive || m_holdSession != sessionId) { return; }
    qCInfo(lcRotorController) << "the window holding a turn went away; stopping";
    endHold();
    m_connection->stop();
    emit stateChanged();
}

void StationRotorController::endHold()
{
    m_holdTimer.stop();
    m_holdActive = false;
    m_holdSession = 0;
}

void StationRotorController::onHoldLapsed()
{
    if (!m_holdActive) { return; }
    qCInfo(lcRotorController) << "no turn repeat for" << kHoldLapseMs << "ms; stopping";
    endHold();
    m_connection->stop();
    emit stateChanged();
}

bool StationRotorController::configureRotor(const RotorConfig& config, QString* reason)
{
    if (config.driver == RotorDriver::None) {
        // Disconnect and forget the setup; the presets stay.
        auto& s = AppSettings::instance();
        for (const QString& key : {kKeyDriver, kKeySerialPort, kKeyBaud, kKeyHost, kKeyPort,
                                   kKeyHamlibModel, kKeyAxes, kKeyEndStop, kKeyRangeDeg,
                                   kKeyOffsetDeg}) {
            s.remove(key);
        }
        s.saveInBackground();
        m_config = RotorConfig{};
        m_fault.clear();
        connectNow();
        return true;
    }

    if (!std::isfinite(config.offsetDeg)) {
        setReason(reason, notANumberReason());
        return false;
    }
    if (config.driver == RotorDriver::RotctldStarted && !rotctldAvailable()) {
        setReason(reason, rotctldMissingReason());
        return false;
    }
    if (isSerialDriver(config.driver) && !serialPorts().contains(config.serialPort)
        && !typedSerialPortAccepted(config.serialPort)) {
        setReason(reason, unknownSerialPortReason());
        return false;
    }

    m_config = config;
    m_config.rangeDeg = RotorRoute::clampRangeDeg(config.rangeDeg);
    m_fault.clear();
    saveSettings();
    AppSettings::instance().saveInBackground();
    qCInfo(lcRotorController) << "rotor set up, driver" << static_cast<int>(m_config.driver);
    connectNow();
    return true;
}

bool StationRotorController::disconnectRotor(QString* /*reason*/)
{
    endHold();
    m_wantConnected = false;
    m_connection->disconnectFromRotor();
    setPhase(m_config.driver == RotorDriver::None ? RotorConnectionPhase::Disabled
                                                  : RotorConnectionPhase::Disconnected);
    return true;
}

bool StationRotorController::setRotorPresets(const QString& presets, QString* reason)
{
    QStringList out;
    const QStringList lines = presets.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line.remove(QLatin1Char('\r'));
        if (line.trimmed().isEmpty()) { continue; }
        const int tab = line.lastIndexOf(QLatin1Char('\t'));
        const QString name = tab >= 0 ? line.left(tab).trimmed() : QString();
        const QString degText = tab >= 0 ? line.mid(tab + 1) : QString();
        double deg = 0.0;
        if (!RotorHeading::parse(degText, &deg)) {
            bool ok = false;
            const double v = degText.trimmed().toDouble(&ok);
            setReason(reason, (ok && std::isfinite(v)) ? outOfRangeReason()
                                                       : notANumberReason());
            return false;
        }
        out.append(name + QLatin1Char('\t') + QString::number(deg, 'g', 10));
    }
    m_presets = out.join(QLatin1Char('\n'));
    AppSettings::instance().setValue(kKeyPresets, m_presets);
    AppSettings::instance().saveInBackground();
    emit stateChanged();
    return true;
}

} // namespace NereusSDR
