// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original D2XX transport and Thetis-compatible band data.
#include "UsbBcdOutput.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QLibrary>
#include <utility>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace NereusSDR {
namespace {

constexpr auto kSettings = "hardware/oc/usbBcd/";

QVariant setting(const char* name)
{
    return AppSettings::instance().value(QLatin1String(kSettings) + QLatin1String(name));
}

} // namespace

class UsbBcdOutput::Driver {
public:
    ~Driver() { close(); }

    bool available()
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
#else
        return false;
#endif
    }

    QStringList devices()
    {
        QStringList result;
#ifdef Q_OS_WIN
        DWORD count = 0;
        if (!available() || m_count(&count) != 0) { return result; }
        for (DWORD i = 0; i < count; ++i) {
            DWORD flags{}, type{}, id{}, location{};
            char serial[16]{}, description[64]{};
            void* handle{};
            if (m_info(i, &flags, &type, &id, &location, serial, description, &handle) == 0 && serial[0]) {
                serial[sizeof(serial) - 1] = '\0';
                result.append(QString::fromLatin1(serial));
            }
        }
        result.removeDuplicates();
#endif
        return result;
    }

    bool open(const QString& serial)
    {
#ifdef Q_OS_WIN
        auto name = serial.toLatin1();
        if (!available() || m_open(name.data(), 1, &m_handle) != 0) { return false; }
        if (m_timeouts(m_handle, 100, 100) == 0 && m_baud(m_handle, 921600) == 0
            && m_mode(m_handle, 0xff, 0x04) == 0) {
            m_bitBang = true;
            if (write(0x00)) { return true; }
        }
        close();
#else
        Q_UNUSED(serial);
#endif
        return false;
    }

    void close()
    {
#ifdef Q_OS_WIN
        if (m_handle) {
            if (std::exchange(m_bitBang, false)) { write(0x00); }
            m_close(std::exchange(m_handle, nullptr));
        }
#endif
    }

    bool connected()
    {
#ifdef Q_OS_WIN
        UCHAR pins{};
        return m_handle && m_getMode(m_handle, &pins) == 0;
#else
        return false;
#endif
    }

    bool write(quint8 code)
    {
#ifdef Q_OS_WIN
        DWORD written{};
        return m_handle && m_write(m_handle, &code, 1, &written) == 0 && written == 1;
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
#endif
};

UsbBcdOutput::UsbBcdOutput(RadioModel* radio)
    : QObject(radio)
    , m_radio(radio)
    , m_driver(std::make_unique<Driver>())
{
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::sliceAdded, this, &UsbBcdOutput::followReceiver);
    connect(radio, &RadioModel::sliceRemoved, this, &UsbBcdOutput::followReceiver);
    connect(radio, &RadioModel::connectionStateChanged, this, &UsbBcdOutput::refresh);
    followReceiver();
    configurationChanged();
}

UsbBcdOutput::~UsbBcdOutput() = default;

quint8 UsbBcdOutput::bandCode(Band band)
{
    // Thetis UsbBCDCable.cs, SetBCDbyBand: 160 m = 1 through 6 m = 10,
    // with 60 m and bands outside that table yielding zero.
    const int index = static_cast<int>(band);
    int code = 0;
    if (band >= Band::Band160m && band <= Band::Band6m && band != Band::Band60m) {
        code = index + (band < Band::Band60m ? 1 : 0);
    }
    return quint8(code);
}

QStringList UsbBcdOutput::devices()
{
    return m_driver->devices();
}

void UsbBcdOutput::setStatus(const QString& status)
{
    if (m_status == status) { return; }
    m_status = status;
    emit statusChanged(m_status);
}

void UsbBcdOutput::configurationChanged()
{
    m_retry.invalidate();
    if (setting("enabled").toBool() || !m_serial.isEmpty()) {
        m_timer.start();
    }
    refresh();
}

void UsbBcdOutput::followReceiver()
{
    disconnect(m_bandConnection);
    if (auto* slice = m_radio->sliceById(0)) {
        m_bandConnection = connect(slice, &SliceModel::bandChanged, this, &UsbBcdOutput::refresh);
    }
    refresh();
}

void UsbBcdOutput::refresh()
{
    const bool enabled = setting("enabled").toBool();
    const QString selected = setting("serial").toString();
    const auto* slice = m_radio->sliceById(0);

    if (!enabled || selected != m_serial) {
        if (!m_serial.isEmpty()) {
            m_driver->close();
            m_serial.clear();
            m_lastCode = -1;
        }
    }

    if (!enabled) {
        m_timer.stop();
        setStatus(tr("Disabled"));
        return;
    }
    if (selected.isEmpty()) {
        setStatus(tr("Select an FTDI adapter"));
        return;
    }
    if (m_serial.isEmpty()) {
        if (m_retry.isValid() && m_retry.elapsed() < 2000) { return; }
        m_retry.start();
        if (!m_driver->available()) {
            setStatus(tr("FTDI D2XX driver unavailable"));
            return;
        }
        if (!m_driver->open(selected)) {
            setStatus(tr("Could not open FTDI adapter %1").arg(selected));
            return;
        }
        m_serial = selected;
    }
    const quint8 code = bandCode(slice ? slice->band() : Band::GEN);
    const bool changed = m_lastCode != code;
    if (!changed && m_health.isValid() && m_health.elapsed() < 2000) { return; }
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
    setStatus(tr("Output 0x%1").arg(code, 2, 16, QLatin1Char('0')));
}

} // namespace NereusSDR
