// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original WaveNode reader, written from WaveNode's
// own published documents. No WaveNode or third-party source was read.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "WaveNodeUsb.h"

#include "core/AppSettings.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>
#include <chrono>
#include <cmath>
#include <utility>
#ifdef Q_OS_WIN
#include <QLibrary>
#include <windows.h>
#elif defined(NEREUS_HAVE_LIBFTDI)
#include <ftdi.h>
#include <libusb.h>
#endif

namespace NereusSDR {
namespace {
// WaveNode, "Description of WaveNode USB Data Format", Rev. 3, 3_20_2025.
// https://wavenodedevelop.com/wp-content/uploads/2025/03/USB_interface_rev_3-1.pdf
// Notes 1 and 7: bytes 0, 61 and 62 are always the same, and each reading is
// 12 bits, the low 8 first. docs/protocols/wavenode-usb.md has the whole map.
constexpr int kFrameSize = 63;
constexpr quint8 kStart = 0x01;
constexpr int kEnd1Byte = 61;
constexpr quint8 kEnd1 = 0xff;
constexpr int kEnd2Byte = 62;
constexpr quint8 kEnd2 = 0xf0;
constexpr int kAverageByte = 1;      // sensor 1 forward, 4 bytes a sensor
constexpr int kPeakByte = 17;
constexpr int kReadingsEnd = 33;
constexpr int kSensorTypeByte = 52;
constexpr int kPacketNumberByte = 56;
constexpr quint8 kHighBits = 0x0f;
// Note 2 says a packet is 64 bytes. The table ends at byte 62, so one byte
// after it is not described.
constexpr int kTrailingBytes = 1;

// Technote 101, Rev. 3/15/2019: the meter's converter takes 0 to 3.6 V, after
// a 4:1 divider. power_cal_3 lists watts against that voltage, which follow
// 200 x volts squared for the HF-1 and UHF-1, 4 times that for the 8KW and
// 1/40 of it for the LP-1.
// https://wavenodedevelop.com/support/documents/
// https://wavenodedevelop.com/wp-content/uploads/2017/12/power_cal_3.pdf
constexpr double kFullScaleVolts = 3.6;
constexpr double kFullScaleCount = 4095.0;
constexpr double kStandardWattsPerVoltSquared = 200.0;
constexpr double kEightKwScale = 4.0;
constexpr double kLp1Scale = 1.0 / 40.0;
// The table's first row above zero. SWR below it would come from noise.
constexpr double kLowestStandardWatts = 1.0;

// NereusSDR limits.
constexpr qint64 kRetryMs = 2000;
constexpr qint64 kRequestMs = 1000;
constexpr qint64 kCoreFreshMs = 3000;
constexpr int kMaxDevices = 16;
constexpr int kMaxDeviceName = 64;
constexpr int kMaxReply = 8192;

const QByteArray kSignature = QByteArrayLiteral("Nereus-WAVENODE-1\n");
const QString kDeviceKey = QStringLiteral("WaveNodeUsb/Device");
const QString kNoSerial = QStringLiteral("no-serial-number");
const QUuid kIdNamespace(QStringLiteral("{3f0c7a52-5d3e-4a55-9b1e-6d0f2b9e7c41}"));

qint64 nowMs()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

double scale(WaveNodeSensorType type)
{
    switch (type) {
    case WaveNodeSensorType::Standard: return 1.0;
    case WaveNodeSensorType::EightKw: return kEightKwScale;
    case WaveNodeSensorType::Lp1: return kLp1Scale;
    case WaveNodeSensorType::Other: break;
    }
    return 0.0;
}

bool validFrame(const QByteArray& bytes, qsizetype at)
{
    const auto byte = [&](int index) { return static_cast<quint8>(bytes.at(at + index)); };
    if (byte(0) != kStart || byte(kEnd1Byte) != kEnd1 || byte(kEnd2Byte) != kEnd2) {
        return false;
    }
    for (int index = kAverageByte + 1; index < kReadingsEnd; index += 2) {
        if (byte(index) > kHighBits) { return false; }
    }
    return true;
}

bool validDevice(const QString& device)
{
    if (device.size() > kMaxDeviceName) { return false; }
    for (const QChar ch : device) {
        if (!ch.isPrint()) { return false; }
    }
    return true;
}

QString key(const WaveNodeInput::Device& device)
{
    return device.serial.trimmed().isEmpty() ? kNoSerial : device.serial;
}

QString json(const QJsonObject& object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
} // namespace

std::optional<double> WaveNodeStream::watts(int count, WaveNodeSensorType type)
{
    if (type == WaveNodeSensorType::Other) { return std::nullopt; }
    const double volts = count / kFullScaleCount * kFullScaleVolts;
    return kStandardWattsPerVoltSquared * volts * volts * scale(type);
}

std::optional<double> WaveNodeStream::swr(double forward, double reflected)
{
    if (forward <= 0 || reflected < 0 || reflected >= forward) { return std::nullopt; }
    const double r = std::sqrt(reflected / forward);
    return (1 + r) / (1 - r);
}

void WaveNodeStream::feed(QByteArrayView bytes, qint64 atMs)
{
    if (atMs - m_lastChunk >= kFreshMs) {
        m_pending.clear();
        m_sinceFrame = -1;
    }
    m_lastChunk = atMs;
    m_pending.append(bytes);
    const auto skip = [this] { if (m_sinceFrame >= 0) { ++m_sinceFrame; } };
    qsizetype at = 0;
    while (at < m_pending.size()) {
        if (static_cast<quint8>(m_pending.at(at)) != kStart) {
            ++at;
            skip();
            continue;
        }
        if (m_pending.size() - at < kFrameSize) { break; }
        if (validFrame(m_pending, at)) {
            const QByteArray frame = m_pending.mid(at, kFrameSize);
            if (m_sinceFrame >= 0) {
                const auto number = static_cast<quint8>(frame.at(kPacketNumberByte));
                const auto last = static_cast<quint8>(m_frame.at(kPacketNumberByte));
                m_missed += static_cast<quint8>(number - last - 1);
            }
            m_frame = frame;
            m_received = atMs;
            m_sinceFrame = 0;
            at += kFrameSize;
            continue;
        }
        // Damaged where the next packet was due: the last reading is over.
        // Anywhere else a 01 is only part of the fast samples.
        if (m_sinceFrame == kTrailingBytes) {
            ++m_rejected;
            m_frame.clear();
            m_sinceFrame = -1;
        }
        ++at;
        skip();
    }
    m_pending.remove(0, at);
}

int WaveNodeStream::count(int lowByte) const
{
    return static_cast<quint8>(m_frame.at(lowByte)) | static_cast<quint8>(m_frame.at(lowByte + 1)) << 8;
}

std::optional<WaveNodeSensor> WaveNodeStream::sensor(int number, qint64 nowMs) const
{
    if (number < 1 || number > 4 || age(nowMs) < 0 || age(nowMs) >= kFreshMs) {
        return std::nullopt;
    }
    WaveNodeSensor result;
    const int index = number - 1;
    // Byte 52: sensor 1 in the two lowest bits, sensor 4 in the two highest.
    switch (static_cast<quint8>(m_frame.at(kSensorTypeByte)) >> (2 * index) & 3) {
    case 0: result.type = WaveNodeSensorType::Standard; break;
    case 1: result.type = WaveNodeSensorType::EightKw; break;
    case 2: result.type = WaveNodeSensorType::Lp1; break;
    default: result.type = WaveNodeSensorType::Other; return result;
    }
    const int offset = 4 * index;
    result.forward = watts(count(kAverageByte + offset), result.type);
    result.reflected = watts(count(kAverageByte + offset + 2), result.type);
    result.peak = watts(count(kPeakByte + offset), result.type);
    if (*result.forward >= kLowestStandardWatts * scale(result.type)) {
        result.swr = swr(*result.forward, *result.reflected);
    }
    return result;
}

// Lives on the USB thread. It calls the owner back through queued calls, and
// the owner stops that thread before it goes away.
class WaveNodeUsb::Reader final : public QObject {
public:
    Reader(WaveNodeUsb* owner, std::unique_ptr<WaveNodeInput> input)
        : m_owner(owner), m_input(std::move(input))
    {
        m_timer.setParent(this);
        connect(&m_timer, &QTimer::timeout, this, [this] { m_open ? readOnce() : tryOpen(); });
    }

    ~Reader() override { closeInput(); }

    void select(const QString& device)
    {
        closeInput();
        m_device = device;
        m_timer.stop();
        if (device.isEmpty()) {
            tell(Link::Off);
            return;
        }
        tell(Link::Looking);
        m_timer.start(kRetryMs);
        tryOpen();
    }

    void scan()
    {
        QList<WaveNodeInput::Device> found;
        const auto fault = m_input->scan(&found);
        QStringList names;
        for (const auto& device : meters(found)) { names.append(key(device)); }
        // The system can hide the name of a meter that is open, here or elsewhere.
        if (m_open && !names.contains(m_device)) { names.append(m_device); }
        names.sort();
        if (names.size() > kMaxDevices) { names.resize(kMaxDevices); }
        QMetaObject::invokeMethod(m_owner, [owner = m_owner, names] {
            owner->m_devices = names;
            owner->m_scanned = true;
        }, Qt::QueuedConnection);
        if (m_device.isEmpty()) {
            tell(!names.isEmpty() || fault == WaveNodeInput::Fault::None ? Link::Off : state(fault));
        }
    }

private:
    static QList<WaveNodeInput::Device> meters(const QList<WaveNodeInput::Device>& found)
    {
        QList<WaveNodeInput::Device> result;
        for (const auto& device : found) {
            if (device.usbId == WaveNodeInput::kUsbId && validDevice(key(device))) { result.append(device); }
        }
        return result;
    }

    static Link state(WaveNodeInput::Fault fault)
    {
        switch (fault) {
        case WaveNodeInput::Fault::None: break;
        case WaveNodeInput::Fault::NoDriver: return Link::NoDriver;
        case WaveNodeInput::Fault::Denied: return Link::Denied;
        case WaveNodeInput::Fault::Busy: return Link::Busy;
        case WaveNodeInput::Fault::Failed: return Link::Failed;
        }
        return Link::Open;
    }

    void tryOpen()
    {
        QList<WaveNodeInput::Device> found;
        const auto fault = m_input->scan(&found);
        QList<WaveNodeInput::Device> matches;
        for (const auto& device : meters(found)) {
            if (key(device) == m_device) { matches.append(device); }
        }
        if (matches.isEmpty()) {
            tell(fault != WaveNodeInput::Fault::None ? state(fault) : Link::Missing);
            return;
        }
        if (matches.size() > 1) {
            tell(Link::Duplicate);
            return;
        }
        const Link link = state(m_input->open(matches.first()));
        m_open = link == Link::Open;
        tell(link);
        if (m_open) { m_timer.start(m_input->pollMs()); }
    }

    void readOnce()
    {
        QByteArray bytes;
        if (!m_input->read(&bytes)) {
            closeInput();
            tell(Link::Missing);
            m_timer.start(kRetryMs);
            return;
        }
        if (!bytes.isEmpty()) {
            QMetaObject::invokeMethod(m_owner, [owner = m_owner, bytes, at = nowMs()] {
                owner->receive(bytes, at);
            }, Qt::QueuedConnection);
        }
    }

    void closeInput()
    {
        if (std::exchange(m_open, false)) { m_input->close(); }
    }

    void tell(Link link)
    {
        QMetaObject::invokeMethod(m_owner, [owner = m_owner, link] {
            // A meter that went away takes its last reading with it.
            if (link != Link::Open) { owner->m_stream = {}; }
            owner->m_link = link;
        }, Qt::QueuedConnection);
    }

    WaveNodeUsb* m_owner;
    std::unique_ptr<WaveNodeInput> m_input;
    QTimer m_timer;
    QString m_device;
    bool m_open = false;
};

namespace {
#if defined(Q_OS_WIN) || defined(NEREUS_HAVE_LIBFTDI)
// 115200 baud, 8 bits, no parity, 1 stop bit: measured by Joe Torrey (WD5Y).
// WaveNode's document does not give them.
constexpr int kBaud = 115200;
constexpr int kTimeoutMs = 100;
constexpr int kReadSize = 4096;
#endif

#ifdef Q_OS_WIN
// FTDI "D2XX Programmer's Guide". Only the calls that find, open, set up,
// read and close are ever looked up.
class SystemInput final : public WaveNodeInput {
public:
    ~SystemInput() override { close(); }

    Fault scan(QList<Device>* found) override
    {
        DWORD count = 0;
        if (!load() || m_count(&count) != 0) { return Fault::NoDriver; }
        for (DWORD index = 0; index < count; ++index) {
            DWORD flags{};
            DWORD type{};
            DWORD id{};
            DWORD location{};
            char serial[16]{};
            char description[64]{};
            void* handle{};
            if (m_detail(index, &flags, &type, &id, &location, serial, description, &handle) == 0) {
                found->append({quint32(id), QString::fromLatin1(serial, qstrnlen(serial, sizeof(serial))),
                               quint32(location)});
            }
        }
        return Fault::None;
    }

    Fault open(const Device& device) override
    {
        close();
        QByteArray serial = device.serial.toLatin1();
        void* name = serial.isEmpty() ? reinterpret_cast<void*>(quintptr(device.location)) : serial.data();
        const DWORD by = serial.isEmpty() ? kOpenByLocation : kOpenBySerial;
        if (m_open(name, by, &m_handle) != 0) {
            m_handle = nullptr;
            return Fault::Busy;
        }
        // Check what was opened, not only what was listed.
        DWORD type{};
        DWORD id{};
        char openedSerial[16]{};
        char description[64]{};
        if (m_identify(m_handle, &type, &id, openedSerial, description, nullptr) != 0 || id != kUsbId
            || m_timeouts(m_handle, kTimeoutMs, kTimeoutMs) != 0 || m_baud(m_handle, kBaud) != 0
            || m_format(m_handle, kEightBits, kOneStopBit, kNoParity) != 0
            || m_flow(m_handle, kNoFlowControl, 0, 0) != 0) {
            close();
            return Fault::Failed;
        }
        return Fault::None;
    }

    bool read(QByteArray* bytes) override
    {
        DWORD waiting = 0;
        if (!m_handle || m_waiting(m_handle, &waiting) != 0) { return false; }
        if (!waiting) { return true; }
        bytes->resize(qMin<qsizetype>(waiting, kReadSize));
        DWORD got = 0;
        if (m_read(m_handle, bytes->data(), DWORD(bytes->size()), &got) != 0) { return false; }
        bytes->truncate(got);
        return true;
    }

    void close() override
    {
        if (m_handle) { m_close(std::exchange(m_handle, nullptr)); }
    }

    // The driver collects the bytes between reads.
    int pollMs() const override { return 40; }

private:
    // D2XX Programmer's Guide, FT_OpenEx, FT_SetDataCharacteristics and
    // FT_SetFlowControl.
    static constexpr DWORD kOpenBySerial = 1;
    static constexpr DWORD kOpenByLocation = 4;
    static constexpr UCHAR kEightBits = 8;
    static constexpr UCHAR kOneStopBit = 0;
    static constexpr UCHAR kNoParity = 0;
    static constexpr USHORT kNoFlowControl = 0;

    bool load()
    {
        if (!m_library.isLoaded()) {
            wchar_t directory[MAX_PATH];
            const UINT length = GetSystemDirectoryW(directory, MAX_PATH);
            if (!length || length >= MAX_PATH) { return false; }
            m_library.setFileName(QString::fromWCharArray(directory, length) + QStringLiteral("/ftd2xx.dll"));
            if (!m_library.load()) { return false; }
        }
        return resolve(m_count, "FT_CreateDeviceInfoList") && resolve(m_detail, "FT_GetDeviceInfoDetail")
            && resolve(m_open, "FT_OpenEx") && resolve(m_close, "FT_Close")
            && resolve(m_identify, "FT_GetDeviceInfo") && resolve(m_timeouts, "FT_SetTimeouts")
            && resolve(m_baud, "FT_SetBaudRate") && resolve(m_format, "FT_SetDataCharacteristics")
            && resolve(m_flow, "FT_SetFlowControl") && resolve(m_waiting, "FT_GetQueueStatus")
            && resolve(m_read, "FT_Read");
    }

    template<class T>
    bool resolve(T& function, const char* name)
    {
        if (!function) { function = reinterpret_cast<T>(m_library.resolve(name)); }
        return function != nullptr;
    }

    QLibrary m_library;
    void* m_handle{};
    DWORD (WINAPI* m_count)(DWORD*){};
    DWORD (WINAPI* m_detail)(DWORD, DWORD*, DWORD*, DWORD*, DWORD*, char*, char*, void**){};
    DWORD (WINAPI* m_open)(void*, DWORD, void**){};
    DWORD (WINAPI* m_close)(void*){};
    DWORD (WINAPI* m_identify)(void*, DWORD*, DWORD*, char*, char*, void*){};
    DWORD (WINAPI* m_timeouts)(void*, DWORD, DWORD){};
    DWORD (WINAPI* m_baud)(void*, DWORD){};
    DWORD (WINAPI* m_format)(void*, UCHAR, UCHAR, UCHAR){};
    DWORD (WINAPI* m_flow)(void*, USHORT, UCHAR, UCHAR){};
    DWORD (WINAPI* m_waiting)(void*, DWORD*){};
    DWORD (WINAPI* m_read)(void*, void*, DWORD, DWORD*){};
};
#elif defined(NEREUS_HAVE_LIBFTDI)
// libftdi1 1.5, src/ftdi.c. Return codes as its documentation lists them.
class SystemInput final : public WaveNodeInput {
public:
    ~SystemInput() override { close(); }

    Fault scan(QList<Device>* found) override
    {
        // A context of its own, so a refresh cannot disturb the open meter.
        Context context(ftdi_new(), &ftdi_free);
        if (!context) { return Fault::Failed; }
        bool denied = false;
        ftdi_device_list* devices = nullptr;
        if (ftdi_usb_find_all(context.get(), &devices, kVendor, kProduct) >= 0) {
            for (auto* entry = devices; entry; entry = entry->next) {
                char serial[256]{};
                const int result = ftdi_usb_get_strings(context.get(), entry->dev, nullptr, 0, nullptr, 0,
                                                        serial, sizeof(serial));
                if (result == kNotOpened) {
                    denied = true;
                    continue;
                }
                // A meter with no serial number is still a WaveNode.
                found->append({kUsbId, result == 0 ? QString::fromLatin1(serial) : QString(),
                               location(entry->dev)});
            }
        }
        ftdi_list_free(&devices);
        return denied ? Fault::Denied : Fault::None;
    }

    Fault open(const Device& device) override
    {
        close();
        m_context.reset(ftdi_new());
        if (!m_context) { return Fault::Failed; }
        auto* context = m_context.get();
        context->usb_read_timeout = kTimeoutMs;
        context->module_detach_mode = AUTO_DETACH_REATACH_SIO_MODULE;
        int result = kNotOpened;
        ftdi_device_list* devices = nullptr;
        if (ftdi_usb_find_all(context, &devices, kVendor, kProduct) >= 0) {
            for (auto* entry = devices; entry; entry = entry->next) {
                if (location(entry->dev) == device.location) {
                    result = ftdi_usb_open_dev(context, entry->dev);
                    break;
                }
            }
        }
        ftdi_list_free(&devices);
        m_opened = result == 0;
        if (m_opened && ftdi_set_baudrate(context, kBaud) == 0
            && ftdi_set_line_property(context, BITS_8, STOP_BIT_1, NONE) == 0
            && ftdi_setflowctrl(context, SIO_DISABLE_FLOW_CTRL) == 0) {
            return Fault::None;
        }
        close();
        return result == kNotOpened ? Fault::Denied
            : result == kNotClaimed || result == kNotPermitted ? Fault::Busy : Fault::Failed;
    }

    bool read(QByteArray* bytes) override
    {
        bytes->resize(kReadSize);
        const int got = m_opened
            ? ftdi_read_data(m_context.get(), reinterpret_cast<unsigned char*>(bytes->data()), kReadSize) : -1;
        bytes->truncate(qMax(0, got));
        return got >= 0 || got == LIBUSB_ERROR_TIMEOUT;
    }

    void close() override
    {
        if (std::exchange(m_opened, false)) { ftdi_usb_close(m_context.get()); }
        m_context.reset();
    }

    // Nothing collects the bytes between reads, and the USB chip holds few.
    int pollMs() const override { return 2; }

private:
    static constexpr int kVendor = kUsbId >> 16;
    static constexpr int kProduct = kUsbId & 0xffff;
    // ftdi_usb_get_strings and ftdi_usb_open_dev: unable to open the device,
    // unable to claim it, and no permission to take it from its driver.
    static constexpr int kNotOpened = -4;
    static constexpr int kNotClaimed = -5;
    static constexpr int kNotPermitted = -8;

    static quint32 location(libusb_device* device)
    {
        return quint32(libusb_get_bus_number(device)) << 8 | libusb_get_device_address(device);
    }

    using Context = std::unique_ptr<ftdi_context, decltype(&ftdi_free)>;
    Context m_context{nullptr, &ftdi_free};
    bool m_opened = false;
};
#else
// A developer build without libftdi.
class SystemInput final : public WaveNodeInput {
public:
    Fault scan(QList<Device>*) override { return Fault::NoDriver; }
    Fault open(const Device&) override { return Fault::NoDriver; }
    bool read(QByteArray*) override { return false; }
    void close() override {}
    int pollMs() const override { return 1000; }
};
#endif
} // namespace

std::unique_ptr<WaveNodeInput> WaveNodeUsb::systemInput()
{
    return std::make_unique<SystemInput>();
}

WaveNodeUsb::WaveNodeUsb(QObject* parent, std::unique_ptr<WaveNodeInput> input) : QObject(parent)
{
    m_core.status = tr("Update the Core to read a WaveNode plugged into it.");
    if (!input) { return; }
    m_reader = new Reader(this, std::move(input));
    m_reader->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_reader, &QObject::deleteLater);
    m_thread.setObjectName(QStringLiteral("WaveNodeUsb"));
    m_thread.start();
    const QString saved = AppSettings::instance().value(kDeviceKey).toString();
    if (!saved.isEmpty() && validDevice(saved)) {
        m_device = saved;
        m_link = Link::Looking;
        QMetaObject::invokeMethod(m_reader, [reader = m_reader, saved] { reader->select(saved); });
    }
}

WaveNodeUsb::~WaveNodeUsb()
{
    m_thread.quit();
    m_thread.wait();
}

QString WaveNodeUsb::deviceLabel(const QString& device)
{
    return device == kNoSerial ? tr("WaveNode (no serial number)") : tr("WaveNode %1").arg(device);
}

QString WaveNodeUsb::replayId()
{
    return QUuid::createUuidV5(kIdNamespace, QStringLiteral("replay")).toString();
}

bool WaveNodeUsb::reading() const
{
    return m_link == Link::Open;
}

QString WaveNodeUsb::status() const
{
    switch (m_link) {
    case Link::Off:
        if (!m_reader) { return tr("USB meters are not available here."); }
        return m_scanned && m_devices.isEmpty()
            ? tr("Off. No WaveNode found. Plug it in, close other programs that use it, then click Refresh.")
            : tr("Off");
    case Link::Looking: return tr("Looking for the meter");
    case Link::Missing: return tr("%1 is not plugged in, or another program is using it.").arg(deviceLabel(m_device));
    case Link::Duplicate: return tr("Two WaveNodes have the same serial number. Unplug one of them.");
    case Link::NoDriver:
#ifdef Q_OS_WIN
        return tr("The USB driver for the meter is missing. Install the one that comes with WaveNode's own program.");
#else
        return tr("This build cannot read USB meters.");
#endif
    case Link::Denied:
#ifdef Q_OS_LINUX
        return tr("Linux does not let NereusSDR use the WaveNode. Install the NereusSDR device access rule, "
                  "then plug the meter in again.");
#else
        return tr("The WaveNode could not be opened. Close other programs that use it, then plug it in again.");
#endif
    case Link::Busy:
#ifdef Q_OS_MAC
        return tr("A macOS serial driver or another program is holding the WaveNode. Close other programs that "
                  "use it, or remove the serial driver, then plug the meter in again.");
#else
        return tr("Another program is using the WaveNode. Close that program.");
#endif
    case Link::Failed: return tr("The WaveNode could not be set up. Unplug it and plug it in again.");
    case Link::Open: break;
    }
    const qint64 age = m_stream.age(nowMs());
    if (age < 0) { return tr("Connected. Waiting for data."); }
    if (age >= WaveNodeStream::kFreshMs) { return tr("Connected, but the meter stopped sending."); }
    return m_stream.missed() ? tr("Reading. Packets missed: %1").arg(m_stream.missed()) : tr("Reading");
}

WaveNodeUsb::View WaveNodeUsb::view(bool onCore) const
{
    if (!onCore) { return {m_device, m_devices, status()}; }
    View result = m_core;
    if (m_coreOffered && (m_answered < 0 || nowMs() - m_answered >= kCoreFreshMs)) {
        result.status = tr("Waiting for the Core");
    }
    return result;
}

void WaveNodeUsb::select(bool onCore, const QString& device)
{
    if (!available(onCore) || !validDevice(device)) { return; }
    if (onCore) {
        // The operator's pick goes out even while a status request is open.
        m_request = 0;
        emit requestCore(json({{"action", "select"}, {"device", device}}));
        return;
    }
    if (device == m_device) { return; }
    AppSettings::instance().setValue(kDeviceKey, device);
    if (capturing()) { finishCapture(); }
    m_device = device;
    m_stream = {};
    m_link = device.isEmpty() ? Link::Off : Link::Looking;
    QMetaObject::invokeMethod(m_reader, [reader = m_reader, device] { reader->select(device); });
}

void WaveNodeUsb::scan(bool onCore)
{
    if (!available(onCore)) { return; }
    if (onCore) {
        m_request = 0;
        emit requestCore(json({{"action", "scan"}}));
    } else {
        QMetaObject::invokeMethod(m_reader, [reader = m_reader] { reader->scan(); });
    }
}

void WaveNodeUsb::receive(const QByteArray& bytes, qint64 atMs)
{
    // Bytes queued before a change of meter belong to the old one.
    if (m_link != Link::Open) { return; }
    m_stream.feed(bytes, atMs);
    m_recorder.append(atMs, bytes, &m_error);
}

bool WaveNodeUsb::startCapture(const QString& path)
{
    return m_link == Link::Open && !capturing()
        && m_recorder.start(path, kSignature, nowMs(), [this] { m_recorder.finishAtLimit(&m_error); }, &m_error);
}

bool WaveNodeUsb::finishCapture()
{
    return m_recorder.finish(&m_error);
}

bool WaveNodeUsb::replayFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = tr("Could not open capture. %1").arg(file.errorString());
        return false;
    }
    const auto chunks = AccessoryRecorder::read(file.read(AccessoryRecorder::kMaxFile + 1), kSignature);
    if (!chunks) {
        m_error = tr("This is not a WaveNode capture, or it is damaged.");
        return false;
    }
    stopReplay();
    m_replay = *chunks;
    m_replayStart = nowMs();
    return true;
}

void WaveNodeUsb::stopReplay()
{
    m_error.clear();
    m_replay.clear();
    m_replayStream = {};
    m_next = 0;
}

void WaveNodeUsb::advanceReplay(qint64 now)
{
    while (m_next < m_replay.size() && m_replay[m_next].atMs <= now) {
        const auto& chunk = m_replay[m_next++];
        m_replayStream.feed(chunk.data, chunk.atMs);
    }
    if (replaying() && m_next == m_replay.size() && now - m_replay.last().atMs >= WaveNodeStream::kFreshMs) {
        stopReplay();
        m_error = tr("Replay finished.");
    }
}

void WaveNodeUsb::addReadings(QJsonObject& sources, int sensor, bool remoteWindow)
{
    const auto add = [&](const QString& id, const QString& name, const WaveNodeStream& stream, qint64 now) {
        QJsonObject entry{{"name", name}, {"usb", true}};
        const auto reading = stream.sensor(sensor, now);
        const qint64 age = reading ? stream.age(now) : -1;
        entry.insert("fwdpwr", reading ? reading->forward.value_or(-1) : -1);
        entry.insert("refpwr", reading ? reading->reflected.value_or(-1) : -1);
        entry.insert("swr", reading ? reading->swr.value_or(-1) : -1);
        entry.insert("peakpwr", reading ? reading->peak.value_or(-1) : -1);
        entry.insert("ageMs", QJsonObject{{"fwdpwr", age}, {"refpwr", age}, {"swr", age}});
        if (reading && reading->type == WaveNodeSensorType::Other) {
            entry.insert("note", tr("No scale for this sensor. WaveNode publishes none for its type."));
        }
        sources.insert(id, entry);
    };
    if (!m_device.isEmpty()) {
        const QString id = remoteWindow ? QStringLiteral("window/") + m_device : m_device;
        const QString name = remoteWindow ? tr("%1 · USB · this computer") : tr("%1 · USB");
        add(QUuid::createUuidV5(kIdNamespace, id).toString(), name.arg(deviceLabel(m_device)), m_stream, nowMs());
    }
    if (replaying()) {
        const qint64 now = nowMs() - m_replayStart;
        advanceReplay(now);
        if (replaying()) { add(replayId(), tr("Replay · recorded data"), m_replayStream, now); }
    }
}

void WaveNodeUsb::offerCore(bool offered)
{
    if (offered == m_coreOffered) { return; }
    m_coreOffered = offered;
    m_request = 0;
    m_sent = -1;
    m_answered = -1;
    m_core = {};
    m_core.status = offered ? tr("Waiting for the Core") : tr("Update the Core to read a WaveNode plugged into it.");
}

void WaveNodeUsb::pollCore()
{
    const qint64 now = nowMs();
    if (m_coreOffered && (m_sent < 0 || now - m_sent >= kRequestMs)) {
        emit requestCore(json({{"action", "read"}}));
    }
}

bool WaveNodeUsb::beginRequest(quint32 id)
{
    if (!id || !m_coreOffered || (m_request && nowMs() - m_sent < kRequestMs)) { return false; }
    m_request = id;
    m_sent = nowMs();
    return true;
}

void WaveNodeUsb::acceptReply(quint32 id, const QString& reply)
{
    if (!id || id != m_request || !m_coreOffered) { return; }
    m_request = 0;
    const auto object = reply.size() <= kMaxReply
        ? QJsonDocument::fromJson(reply.toUtf8()).object() : QJsonObject{};
    View result;
    result.device = object.value("device").toString();
    result.status = object.value("status").toString().left(512);
    const auto devices = object.value("devices").toArray();
    if (!object.value("device").isString() || !validDevice(result.device) || devices.size() > kMaxDevices) {
        return;
    }
    for (const auto& device : devices) {
        const QString name = device.toString();
        if (!name.isEmpty() && validDevice(name)) { result.devices.append(name); }
    }
    m_core = result;
    m_answered = nowMs();
}

QString WaveNodeUsb::answer(const QString& request)
{
    if (!m_reader || request.size() > kMaxReply) { return {}; }
    const auto object = QJsonDocument::fromJson(request.toUtf8()).object();
    const QString action = object.value("action").toString();
    if (action == QLatin1String("select") && object.size() == 2 && object.value("device").isString()
        && validDevice(object.value("device").toString())) {
        select(false, object.value("device").toString());
    } else if (action == QLatin1String("scan") && object.size() == 1) {
        scan(false);
    } else if (action != QLatin1String("read") || object.size() != 1) {
        return {};
    }
    const View now = view(false);
    return json({{"device", now.device}, {"devices", QJsonArray::fromStringList(now.devices)},
                 {"status", now.status}});
}

} // namespace NereusSDR
