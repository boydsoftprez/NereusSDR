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
#elif defined(NEREUS_HAVE_LIBFTDI)
#include <ftdi.h>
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
#elif defined(NEREUS_HAVE_LIBFTDI)
        return true;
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
#elif defined(NEREUS_HAVE_LIBFTDI)
        if (serial.isEmpty() || devices().count(serial) != 1) { return false; }
        m_context.reset(ftdi_new());
        if (!m_context) { return false; }
        auto* ctx = m_context.get();
        ctx->usb_read_timeout = 100;
        ctx->usb_write_timeout = 100;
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
        if (m_opened && ftdi_set_baudrate(ctx, 921600) == 0
            && ftdi_set_bitmode(ctx, 0xff, BITMODE_SYNCBB) == 0) {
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
#elif defined(NEREUS_HAVE_LIBFTDI)
        if (m_opened) {
            if (std::exchange(m_bitBang, false)) { write(0x00); }
            ftdi_usb_close(m_context.get());
            m_opened = false;
        }
        m_context.reset();
#endif
    }

    bool connected()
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

    bool write(quint8 code)
    {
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
    connect(radio, &RadioModel::transmittingChanged, this, &UsbBcdOutput::refresh);
    connect(radio, &RadioModel::txSliceSelected, this, &UsbBcdOutput::refresh);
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
    if (setting("Enabled").toBool() || !m_serial.isEmpty()) {
        m_timer.start();
    }
    refresh();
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
    const bool enabled = setting("Enabled").toBool();
    const QString selected = setting("Serial").toString();
    const int source = setting("Source").toInt();
    const SliceModel* slice = source >= 0 ? m_radio->sliceById(source) : nullptr;
    if (source == -1) {
        for (const auto* candidate : m_radio->slices()) {
            if (candidate->isTxSlice()) { slice = candidate; break; }
        }
    }
    // Never switch an accessory mid-transmission. Disconnect always clears it.
    if (m_radio->isConnected() && m_radio->isTransmitting()) {
        setStatus(tr("Output held during transmit"));
        return;
    }

    if (!enabled || !m_radio->isConnected() || !slice || selected != m_serial) {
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
    if (!m_radio->isConnected() || !slice) {
        setStatus(tr("Waiting for radio and selected slice"));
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
            setStatus(tr("FTDI driver unavailable"));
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
