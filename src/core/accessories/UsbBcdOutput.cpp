// SPDX-License-Identifier: GPL-3.0-or-later
// =================================================================
// src/core/accessories/UsbBcdOutput.cpp  (NereusSDR)
// Ported from Thetis source:
//   Project Files/Source/Console/CAT/UsbBCDCable.cs, original licence below
// =================================================================
// Modification history (NereusSDR):
//   2026-12-08 — Sigi (DH1KLM), band table and FTDI setup (#860).
//   2026-12-12 — J.J. Boyd (KG4VCF), assisted by OpenAI Codex. Adapted
//                 for local and paired Core use on Windows, macOS and
//                 Linux. Restored the source notice and provenance.
// =================================================================
//=================================================================
// UsbBCDCable.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2010-2023  Doug Wigley
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//

#include "UsbBcdOutput.h"
#include "WaveNodeUsb.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <QSet>
#include <QUuid>
#include <utility>
#ifdef Q_OS_WIN
#include <windows.h>
#elif defined(NEREUS_HAVE_LIBFTDI)
#include <ftdi.h>
#endif

namespace NereusSDR {
namespace {

#if defined(Q_OS_WIN) || defined(NEREUS_HAVE_LIBFTDI)
// From Thetis UsbBCDCable.cs:99-101 [v2.10.3.15]
constexpr int kBaudRate = 921600;
constexpr quint8 kOutputMask = 0xff; // 8-bit mask
// From Thetis UsbBCDCable.cs:153-158 [v2.10.3.15]
constexpr quint8 kAllRelaysClear = 0x00;
// NereusSDR bounds both transport calls independently of the baud rate.
constexpr int kIoTimeoutMs = 100;
#ifdef Q_OS_WIN
// libftdi1 1.5, src/ftdi.h:72 (BITMODE_SYNCBB).
constexpr quint8 kSyncBitBang = 0x04;
#endif
#endif

QString accessHint()
{
#if defined(Q_OS_LINUX)
    return UsbBcdOutput::tr("Check read/write access to the adapter in /dev/bus/usb. Serial access alone is insufficient.");
#elif defined(Q_OS_MAC)
    return UsbBcdOutput::tr("Check USB access. A macOS serial driver may already own the adapter.");
#else
    return UsbBcdOutput::tr("Check USB access and the FTDI D2XX driver.");
#endif
}

// Restrict both local selection and replies to the serial fields the
// driver can represent. Never treat a device index or product name as a serial.
bool validSerial(const QString& serial)
{
    if (serial.isEmpty()) { return true; }
    if (serial.size() > 255 || serial.trimmed().isEmpty()) { return false; }
    for (QChar ch : serial) {
        if (!ch.isPrint() || ch.toLatin1() == 0) { return false; }
    }
    return true;
}

QJsonObject encode(const UsbBcdOutput::Selection& value)
{
    return {{"enabled", value.enabled}, {"serial", value.serial}, {"source", value.source}};
}

bool decode(const QJsonObject& obj, UsbBcdOutput::Selection& result)
{
    if (obj.size() != 3 || !obj.value("enabled").isBool() || !obj.value("serial").isString()) {
        return false;
    }
    result = {obj.value("enabled").toBool(), obj.value("serial").toString(), obj.value("source").toInt(-2)};
    return validSerial(result.serial) && result.source >= -1 && (result.enabled || result.serial.isEmpty());
}

QString json(const QJsonObject& obj)
{
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

} // namespace

class UsbBcdOutput::FtdiDriver final : public Driver {
public:
    ~FtdiDriver() override { close(); }
    bool available() override
    {
#ifdef Q_OS_WIN
        if (!m_library.isLoaded()) {
            wchar_t directory[MAX_PATH];
            const UINT length = GetSystemDirectoryW(directory, MAX_PATH);
            if (!length || length >= MAX_PATH) { return false; }
            m_library.setFileName(QString::fromWCharArray(directory, length) + QStringLiteral("/ftd2xx.dll"));
            if (!m_library.load()) { return false; }
        }
        return resolve(m_count, "FT_CreateDeviceInfoList")
            && resolve(m_info, "FT_GetDeviceInfoDetail")
            && resolve(m_open, "FT_OpenEx")
            && resolve(m_close, "FT_Close")
            && resolve(m_baud, "FT_SetBaudRate")
            && resolve(m_mode, "FT_SetBitMode")
            && resolve(m_timeouts, "FT_SetTimeouts")
            && resolve(m_getMode, "FT_GetBitMode")
            && resolve(m_write, "FT_Write");
#elif defined(NEREUS_HAVE_LIBFTDI)
        return true;
#else
        return false;
#endif
    }

    QStringList devices() override
    {
        QStringList result;
#ifdef Q_OS_WIN
        DWORD count = 0;
        if (!available() || m_count(&count) != 0) { return result; }
        for (DWORD i = 0; i < count; ++i) {
            DWORD flags{}, type{}, id{}, location{};
            char serial[16]{}, description[64]{};
            void* handle{};
            // A WaveNode meter is only ever read. This output writes, so it
            // must never be offered one.
            if (m_info(i, &flags, &type, &id, &location, serial, description, &handle) == 0 && serial[0]
                && id != WaveNodeInput::kUsbId) {
                serial[sizeof(serial) - 1] = '\0';
                result.append(QString::fromLatin1(serial));
            }
        }
#elif defined(NEREUS_HAVE_LIBFTDI)
        // Enumeration gets its own context so a refresh cannot close the active adapter.
        Context scan(ftdi_new(), &ftdi_free);
        if (!scan) { return result; }
        ftdi_device_list* devices = nullptr;
        if (ftdi_usb_find_all(scan.get(), &devices, 0, 0) >= 0) {
            for (auto* entry = devices; entry; entry = entry->next) {
                char serial[256]{};
                if (ftdi_usb_get_strings(scan.get(), entry->dev, nullptr, 0, nullptr, 0,
                                         serial, sizeof(serial)) == 0 && serial[0]) {
                    result.append(QString::fromLatin1(serial));
                }
            }
        }
        ftdi_list_free(&devices);
#endif
        return result;
    }

    bool open(const QString& serial) override
    {
        // From Thetis UsbBCDCable.cs:130-158 [v2.10.3.15]
        // Open the relay device by serial number
        //  The serial number is always uniques, so the safest
        // NereusSDR also rejects duplicate serials before opening either driver.
        if (serial.isEmpty() || devices().count(serial) != 1) { return false; }
#ifdef Q_OS_WIN
        auto name = serial.toLatin1();
        if (!available() || m_open(name.data(), 1, &m_handle) != 0) { return false; }
        if (m_timeouts(m_handle, kIoTimeoutMs, kIoTimeoutMs) == 0
            // Set the baud rate
            && m_baud(m_handle, kBaudRate) == 0
            // Set the bit mode
            && m_mode(m_handle, kOutputMask, kSyncBitBang) == 0) {
            m_bitBang = true;
            // Clear all the relays
            // Note: From the Data Sheet, when in Sync Mode you can
            //  only read the interface pins when writing.  So start
            //  start out with all the values cleared.
            if (write(kAllRelaysClear)) { return true; }
        }
        close();
#elif defined(NEREUS_HAVE_LIBFTDI)
        m_context.reset(ftdi_new());
        if (!m_context) { return false; }
        auto* ctx = m_context.get();
        ctx->usb_read_timeout = kIoTimeoutMs;
        ctx->usb_write_timeout = kIoTimeoutMs;
        ctx->module_detach_mode = AUTO_DETACH_REATACH_SIO_MODULE;
        ftdi_device_list* devices = nullptr;
        if (ftdi_usb_find_all(ctx, &devices, 0, 0) >= 0) {
            for (auto* entry = devices; entry; entry = entry->next) {
                char name[256]{};
                if (ftdi_usb_get_strings(ctx, entry->dev, nullptr, 0, nullptr, 0, name, sizeof(name)) == 0
                    && QString::fromLatin1(name) == serial) {
                    m_opened = ftdi_usb_open_dev(ctx, entry->dev) == 0;
                    break;
                }
            }
        }
        ftdi_list_free(&devices);
        // Match the D2XX transport in this file. libftdi 1.5 ftdi.h:72 defines synchronous mode.
        // From Thetis UsbBCDCable.cs:139-158 [v2.10.3.15]
        // Set the baud rate
        if (m_opened && ftdi_set_baudrate(ctx, kBaudRate) == 0
            // Set the bit mode
            && ftdi_set_bitmode(ctx, kOutputMask, BITMODE_SYNCBB) == 0) {
            m_bitBang = true;
            // Clear all the relays
            // Note: From the Data Sheet, when in Sync Mode you can
            //  only read the interface pins when writing.  So start
            //  start out with all the values cleared.
            if (write(kAllRelaysClear)) { return true; }
        }
        close();
#else
        Q_UNUSED(serial);
#endif
        return false;
    }

    // From Thetis UsbBCDCable.cs:242-246 [v2.10.3.15]
    // NereusSDR also clears outputs before closing a configured adapter.
    void close() override
    {
#ifdef Q_OS_WIN
        if (m_handle) {
            if (std::exchange(m_bitBang, false)) { write(kAllRelaysClear); }
            m_close(std::exchange(m_handle, nullptr));
        }
#elif defined(NEREUS_HAVE_LIBFTDI)
        if (m_opened) {
            if (std::exchange(m_bitBang, false)) { write(kAllRelaysClear); }
            ftdi_usb_close(m_context.get());
            m_opened = false;
        }
        m_context.reset();
#endif
    }

    bool connected() override
    {
#ifdef Q_OS_WIN
        UCHAR pins{};
        return m_handle && m_getMode(m_handle, &pins) == 0;
#elif defined(NEREUS_HAVE_LIBFTDI)
        unsigned char pins{};
        return m_opened && ftdi_read_pins(m_context.get(), &pins) == 0;
#else
        return false;
#endif
    }

    bool write(quint8 code) override
    {
        // From Thetis UsbBCDCable.cs:110-111,226-239 [v2.10.3.15]
        // FTD2 driver requires byte arrays, only a byte is needed for device
        // Set the write buffer with the values
        // Both native APIs take the address of the value directly.
        // Write the value
        // Console.WriteLine( String.Format("SetRelays(0x{0:x2})", _values));
#ifdef Q_OS_WIN
        DWORD written{};
        return m_handle && m_write(m_handle, &code, 1, &written) == 0 && written == 1;
#elif defined(NEREUS_HAVE_LIBFTDI)
        return m_opened && ftdi_write_data(m_context.get(), &code, 1) == 1;
#else
        Q_UNUSED(code);
        return false;
#endif
    }

private:
#ifdef Q_OS_WIN
    template<class T>
    bool resolve(T& function, const char* name)
    {
        if (!function) { function = reinterpret_cast<T>(m_library.resolve(name)); }
        return function != nullptr;
    }

    QLibrary m_library;
    void* m_handle{};
    bool m_bitBang{};
    DWORD (WINAPI* m_count)(DWORD*){};
    DWORD (WINAPI* m_info)(DWORD, DWORD*, DWORD*, DWORD*, DWORD*, char*, char*, void**){};
    DWORD (WINAPI* m_open)(void*, DWORD, void**){};
    DWORD (WINAPI* m_close)(void*){};
    DWORD (WINAPI* m_baud)(void*, DWORD){};
    DWORD (WINAPI* m_mode)(void*, UCHAR, UCHAR){};
    DWORD (WINAPI* m_timeouts)(void*, DWORD, DWORD){};
    DWORD (WINAPI* m_getMode)(void*, UCHAR*){};
    DWORD (WINAPI* m_write)(void*, void*, DWORD, DWORD*){};
#elif defined(NEREUS_HAVE_LIBFTDI)
    using Context = std::unique_ptr<ftdi_context, decltype(&ftdi_free)>;
    Context m_context{nullptr, &ftdi_free};
    bool m_opened{};
    bool m_bitBang{};
#endif
};

UsbBcdOutput::UsbBcdOutput(RadioModel* radio, std::unique_ptr<Driver> driver)
    : QObject(radio)
    , m_radio(radio)
    , m_driver(driver ? std::move(driver) : std::make_unique<FtdiDriver>())
{
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::sliceAdded, this, &UsbBcdOutput::followReceiver);
    connect(radio, &RadioModel::sliceRemoved, this, &UsbBcdOutput::followReceiver);
    connect(radio, &RadioModel::connectionStateChanged, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::transmittingChanged, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::txSliceSelected, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::coreOnAirChanged, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::stationOnAirRefusalChanged, this, &UsbBcdOutput::refresh);
    followReceiver();
    // A directly attached desktop also hosts this adapter for its clients.
    if (!remoteWindow()) { load(QStringLiteral("UsbBcd/Core/")); }
}

UsbBcdOutput::~UsbBcdOutput()
{
    closeAdapter();
}

quint8 UsbBcdOutput::bandCode(Band band)
{
    // From Thetis UsbBCDCable.cs:381-462 [v2.10.3.15]
    // 160 m = 1 through 6 m = 10,
    // with 60 m and bands outside that table yielding zero.
    const int index = static_cast<int>(band);
    int code = 0;
    if (band >= Band::Band160m && band <= Band::Band6m && band != Band::Band60m) {
        code = index + (band < Band::Band60m ? 1 : 0);
    }
    return quint8(code);
}

bool UsbBcdOutput::remoteWindow() const
{
    return !m_radio->ownsLocalDsp();
}

bool UsbBcdOutput::held() const
{
    return m_radio->isConnected() && (m_radio->isCoreOnAir() || m_radio->stationOnAirRefusal(nullptr));
}

bool UsbBcdOutput::available(bool onCore) const
{
    return onCore ? m_coreOffered : !m_prefix.isEmpty();
}

void UsbBcdOutput::closeAdapter()
{
    if (!m_serial.isEmpty()) {
        m_driver->close();
        m_serial.clear();
        m_lastCode = -1;
    }
    m_retry.invalidate();
    m_health.invalidate();
}

void UsbBcdOutput::load(const QString& prefix)
{
    // OperatorLocal keys deliberately live outside hardware/oc/. A remote
    // desktop must never read adapter choices out of the Core's settings
    // proxy, and ordinary key writes cannot activate the station driver.
    m_prefix = prefix;
    const auto& settings = AppSettings::instance();
    // QVariant::toBool() treats nearly any nonempty string as true. Only
    // restore an explicit opt-in with a valid source and serial field.
    const QString serial = settings.value(m_prefix + "Serial").toString();
    bool parsed = false;
    const int source = settings.value(m_prefix + "Source").toInt(&parsed);
    const bool validSource = parsed && source >= -1;
    const bool enabled = settings.value(m_prefix + "Enabled").toString() == QStringLiteral("True")
        && validSource && validSerial(serial);
    m_local.selection = {enabled, enabled ? serial : QString(), validSource ? source : 0};
    m_local.revision = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (enabled) { m_timer.start(); }
    refresh();
}

void UsbBcdOutput::setSession(const QByteArray& identity, bool coreOffered)
{
    if (!remoteWindow()) { return; }
    const QString prefix = identity.size() == 32
        ? QStringLiteral("UsbBcd/Desktop/%1/").arg(QString::fromLatin1(identity.toHex())) : QString();
    coreOffered = coreOffered && !prefix.isEmpty();
    if (m_prefix == prefix && m_coreOffered == coreOffered && !m_core.status.isEmpty()) { return; }
    m_pending = 0;
    m_awaitingEdit = false;
    m_core = {};
    m_coreOffered = coreOffered;
    m_core.status = coreOffered ? tr("Waiting for the Core") : tr("Requires a paired Core with USB BCD support");
    if (!prefix.isEmpty() && prefix == m_prefix) {
        emit changed();
        return;
    }
    m_timer.stop();
    closeAdapter();
    m_prefix.clear();
    m_local = {};
    m_lastScan.invalidate();
    if (!prefix.isEmpty()) {
        load(prefix);
    } else {
        m_local.status = tr("Waiting for a paired Core");
    }
    emit changed();
}

void UsbBcdOutput::setStatus(const QString& status)
{
    if (m_local.status == status) { return; }
    m_local.status = status;
    emit changed();
}

bool UsbBcdOutput::configure(bool onCore, const Selection& selection)
{
    if (!available(onCore) || (onCore && m_awaitingEdit) || held() || !validSerial(selection.serial)
        || selection.source < -1 || (!selection.enabled && !selection.serial.isEmpty())) {
        return false;
    }
    const View& previous = view(onCore);
    if (previous.revision.isEmpty()) { return false; }
    if (selection.enabled && selection.source >= 0 && selection.source != previous.selection.source
        && !m_radio->sliceById(selection.source)) {
        return false;
    }
    if (selection.enabled && !selection.serial.isEmpty() && selection.serial != previous.selection.serial
        && previous.devices.count(selection.serial) != 1) {
        return false;
    }
    if (onCore) {
        request(QStringLiteral("configure"), &selection);
        return true;
    }
    auto& settings = AppSettings::instance();
    settings.setValue(m_prefix + "Serial", selection.serial);
    settings.setValue(m_prefix + "Source", selection.source);
    settings.setValue(m_prefix + "Enabled", selection.enabled ? QStringLiteral("True") : QStringLiteral("False"));
    const bool newlyEnabled = !m_local.selection.enabled && selection.enabled;
    m_local.selection = selection;
    m_local.revision = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (selection.enabled) { m_timer.start(); }
    if (!selection.enabled) {
        m_local.devices.clear();
        m_lastScan.invalidate();
    }
    m_retry.invalidate();
    refresh();
    if (newlyEnabled) { scanDevices(); }
    emit changed();
    return true;
}

void UsbBcdOutput::scanDevices()
{
    if (held() || !m_local.selection.enabled || (m_lastScan.isValid() && m_lastScan.elapsed() < 500)) { return; }
    m_lastScan.start();
    m_driverAvailable = m_driver->available();
    m_local.devices = m_driverAvailable ? m_driver->devices() : QStringList{};
    m_local.devices.removeIf([](const QString& serial) { return serial.isEmpty() || !validSerial(serial); });
    if (m_local.devices.size() > 64) { m_local.devices.resize(64); }
    if (m_local.selection.serial.isEmpty()) { refresh(); }
    emit changed();
}

void UsbBcdOutput::query(bool onCore, bool scan)
{
    if (!available(onCore)) { return; }
    if (onCore) { request(scan ? QStringLiteral("scan") : QStringLiteral("read")); }
    else if (scan) { scanDevices(); }
}

// Only the explicit user action includes a configuration. A status poll
// cannot change hardware, and the Core lists serials only when requested.
void UsbBcdOutput::request(const QString& action, const Selection* selection)
{
    QJsonObject obj{{"action", action}};
    if (selection) {
        obj.insert("selection", encode(*selection));
        obj.insert("revision", m_core.revision);
    }
    // User refreshes and changes take priority over a background read.
    emit requestCore(json(obj), action != QStringLiteral("read"));
}

bool UsbBcdOutput::beginRequest(quint32 id, bool editing)
{
    if (!id || !m_coreOffered) { return false; }
    // A click may overtake a status poll. Only one settings change can
    // be outstanding and its id must be matched before the next edit.
    if (m_pending && m_requestTime.elapsed() < 3000 && (!editing || m_awaitingEdit)) {
        return false;
    }
    const bool timedOut = m_pending && m_requestTime.elapsed() >= 3000;
    if (timedOut) {
        m_core = {};
        m_core.status = tr("No current reply from the Core");
    }
    m_pending = id;
    m_awaitingEdit = editing;
    m_requestTime.start();
    if (timedOut || editing) { emit changed(); }
    return true;
}

void UsbBcdOutput::acceptReply(quint32 id, const QString& reply)
{
    if (!m_coreOffered || !id || id != m_pending) { return; }
    m_pending = 0;
    const bool edited = std::exchange(m_awaitingEdit, false);
    const QJsonObject obj = reply.size() <= 32768
        ? QJsonDocument::fromJson(reply.toUtf8()).object() : QJsonObject{};
    View result;
    const auto devices = obj.value("devices").toArray();
    result.revision = obj.value("revision").toString();
    result.status = obj.value("status").toString();
    if (m_requestTime.elapsed() >= 3000 || !decode(obj.value("selection").toObject(), result.selection)
        || result.revision.size() != 36 || result.status.size() > 512
        || !obj.value("devices").isArray() || devices.size() > 64) {
        result = {};
        result.status = tr("Core settings changed or unavailable. Refresh to check.");
    } else {
        for (const auto& device : devices) {
            const QString serial = device.toString();
            if (!serial.isEmpty() && validSerial(serial)) { result.devices.append(serial); }
        }
    }
    if (!edited && m_core == result) { return; }
    m_core = result;
    emit changed();
}

QString UsbBcdOutput::answer(const QString& request)
{
    if (remoteWindow() || request.size() > 4096) { return {}; }
    const auto obj = QJsonDocument::fromJson(request.toUtf8()).object();
    const auto action = obj.value("action").toString();
    if (action == QStringLiteral("configure")) {
        Selection selection;
        // A competing editor or repeated command must not overwrite a
        // different choice. The driver replaces the revision on each edit.
        if (obj.size() != 3 || obj.value("revision").toString() != m_local.revision
            || !m_radio->isConnected() || !decode(obj.value("selection").toObject(), selection)
            || !configure(false, selection)) {
            return {};
        }
    } else if (obj.size() != 1) {
        return {};
    } else if (action == QStringLiteral("scan")) {
        scanDevices();
    } else if (action != QStringLiteral("read")) {
        return {};
    }
    return json({{"selection", encode(m_local.selection)},
                 {"revision", m_local.revision},
                 {"status", m_local.status},
                 {"devices", QJsonArray::fromStringList(m_local.devices)}});
}

void UsbBcdOutput::followReceiver()
{
    for (auto* slice : m_radio->slices()) {
        connect(slice, &SliceModel::bandChanged, this, &UsbBcdOutput::refresh, Qt::UniqueConnection);
        connect(slice, &SliceModel::txSliceChanged, this, &UsbBcdOutput::refresh, Qt::UniqueConnection);
    }
    refresh();
}

void UsbBcdOutput::refresh()
{
    const bool onAir = held();
    if (std::exchange(m_lastHeld, onAir) != onAir) { emit changed(); }
    const auto& [enabled, selected, source] = m_local.selection;
    if (!enabled) {
        closeAdapter();
        // MOX can drop before TX-to-RX handover completes. Check the
        // interlock again so even a disabled checkbox becomes editable.
        if (onAir && !m_timer.isActive()) { m_timer.start(); }
        if (!onAir) { m_timer.stop(); }
        setStatus(m_prefix.isEmpty() ? tr("Waiting for a paired Core") : tr("Disabled"));
        return;
    }
    const SliceModel* slice = source >= 0 ? m_radio->sliceById(source) : nullptr;
    if (source == -1) {
        for (const auto* candidate : m_radio->slices()) {
            if (candidate->isTxSlice()) { slice = candidate; break; }
        }
    }
    // Never switch an accessory mid-transmission. Disconnect always clears it.
    if (onAir) {
        setStatus(tr("Output held during transmit"));
        return;
    }
    if (!m_radio->isConnected() || !slice || (!m_serial.isEmpty() && selected != m_serial)) {
        closeAdapter();
    }

    if (!m_radio->isConnected() || !slice) {
        setStatus(tr("Waiting for radio and selected slice"));
        return;
    }
    if (selected.isEmpty()) {
        if (m_lastScan.isValid() && !m_driverAvailable) {
            setStatus(tr("FTDI driver unavailable"));
        } else if (m_lastScan.isValid() && m_local.devices.isEmpty()) {
            setStatus(tr("No adapters found. %1").arg(accessHint()));
        } else {
            setStatus(m_local.devices.size() != QSet<QString>(m_local.devices.cbegin(), m_local.devices.cend()).size()
                ? tr("Duplicate serial numbers. Select a uniquely identified adapter.")
                : tr("Select an FTDI adapter"));
        }
        return;
    }
    if (m_serial.isEmpty()) {
        if (m_retry.isValid() && m_retry.elapsed() < 2000) { return; }
        m_retry.start();
        if (!m_driver->available()) {
            setStatus(tr("FTDI driver unavailable"));
            return;
        }
        if (!m_driver->open(selected)) {
            setStatus(tr("Cannot open FTDI adapter %1. Check its serial and other users. %2").arg(selected, accessHint()));
            return;
        }
        m_serial = selected;
    }
    const quint8 code = bandCode(slice->band());
    const bool changed = m_lastCode != code;
    const QString activeStatus = tr("Output 0x%1").arg(code, 2, 16, QLatin1Char('0'));
    if (!changed && m_health.isValid() && m_health.elapsed() < 2000) {
        setStatus(activeStatus);
        return;
    }
    m_health.start();
    if (!(changed ? m_driver->write(code) : m_driver->connected())) {
        m_driver->close();
        m_serial.clear();
        m_lastCode = -1;
        m_retry.start();
        setStatus(tr("FTDI adapter %1 stopped responding").arg(selected));
        return;
    }
    m_lastCode = code;
    setStatus(activeStatus);
}

} // namespace NereusSDR
