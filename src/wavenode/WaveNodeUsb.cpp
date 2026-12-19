#include "WaveNodeUsb.h"

#include <QSerialPortInfo>
#include <QtMath>
#include <algorithm>

#ifdef Q_OS_WIN
// FTDI D2XX entry points, loaded at run time so the app still runs (on the
// COM fallback) when the D2XX driver is absent. Only D2XX carries the WN-2
// fast-sample stream used by the Output Spectrum.
namespace {
using FT_HANDLE = void*;
using FT_STATUS = unsigned long;
using FT_OpenFn = FT_STATUS(WINAPI*)(int, FT_HANDLE*);
using FT_OpenExFn = FT_STATUS(WINAPI*)(void*, unsigned long, FT_HANDLE*);
using FT_CloseFn = FT_STATUS(WINAPI*)(FT_HANDLE);
using FT_ReadFn = FT_STATUS(WINAPI*)(FT_HANDLE, void*, unsigned long, unsigned long*);
using FT_WriteFn = FT_STATUS(WINAPI*)(FT_HANDLE, void*, unsigned long, unsigned long*);
using FT_SetBaudFn = FT_STATUS(WINAPI*)(FT_HANDLE, unsigned long);
using FT_SetDataFn = FT_STATUS(WINAPI*)(FT_HANDLE, unsigned char, unsigned char, unsigned char);
using FT_SetTimeoutsFn = FT_STATUS(WINAPI*)(FT_HANDLE, unsigned long, unsigned long);
using FT_PurgeFn = FT_STATUS(WINAPI*)(FT_HANDLE, unsigned long);
using FT_GetQueueFn = FT_STATUS(WINAPI*)(FT_HANDLE, unsigned long*);

FT_OpenFn gFtOpen = nullptr;
FT_OpenExFn gFtOpenEx = nullptr;
FT_CloseFn gFtClose = nullptr;
FT_ReadFn gFtRead = nullptr;
FT_WriteFn gFtWrite = nullptr;
FT_SetBaudFn gFtSetBaud = nullptr;
FT_SetDataFn gFtSetData = nullptr;
FT_SetTimeoutsFn gFtSetTimeouts = nullptr;
FT_PurgeFn gFtPurge = nullptr;
FT_GetQueueFn gFtGetQueue = nullptr;

constexpr unsigned long kFtOpenBySerial = 0x00000001;
constexpr unsigned long kFtPurgeRxTx = 0x00000003;
} // namespace
#endif

namespace {
// POWER_CAL_3 defaults; the detector A/D reference and DC scaling from the
// vendor direct-COM reader.
constexpr double kAdcRefVolts = 3.68;
constexpr double kDcVoltsFullScale = 17.48;
constexpr double kDcAmpsFullScale = 25.0;
constexpr double kSwrMinWatts = 1.0;
constexpr double kTempCPerVolt = 17.0;
constexpr double kTempOffsetC = 0.0;

QString bandNameForCode(int code)
{
    static const char* names[16] = {
        "OFF", "160m", "80m", "60m", "40m", "30m", "20m", "17m",
        "15m", "12m", "10m", "6m", "2m", "1.25m", "70cm", "33cm"
    };
    return QString::fromLatin1(names[std::clamp(code, 0, 15)]);
}
} // namespace

WaveNodeUsb::WaveNodeUsb(QObject* parent)
    : QObject(parent)
{
    m_txTimer.setInterval(200);
    connect(&m_txTimer, &QTimer::timeout, this, &WaveNodeUsb::sendHostPacket);
    m_retryTimer.setInterval(2000);
    connect(&m_retryTimer, &QTimer::timeout, this, &WaveNodeUsb::retryOpen);
    connect(&m_port, &QSerialPort::readyRead, this, &WaveNodeUsb::onReadyRead);
#ifdef Q_OS_WIN
    m_pollTimer.setInterval(20);
    connect(&m_pollTimer, &QTimer::timeout, this, &WaveNodeUsb::pollD2xx);
#endif
    connect(&m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error == QSerialPort::ResourceError || error == QSerialPort::DeviceNotFoundError) {
            setStatus(tr("WaveNode disconnected - retrying"));
            m_port.close();
            m_txTimer.stop();
            m_retryTimer.start();
        }
    });
}

QString WaveNodeUsb::findWaveNodePort()
{
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        if (info.vendorIdentifier() == 0x0403 && info.productIdentifier() == 0xB028) {
            return info.portName();
        }
    }
    // FTDI serial numbers for the WN-2 start WN0; some drivers omit the PID.
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        if (info.serialNumber().startsWith(QLatin1String("WN"), Qt::CaseInsensitive)) {
            return info.portName();
        }
    }
    return QString();
}

void WaveNodeUsb::start(const QString& portName)
{
#ifdef Q_OS_WIN
    if (openD2xx(QString())) {
        return;
    }
#endif
    const QString target = portName.isEmpty() ? findWaveNodePort() : portName;
    if (target.isEmpty()) {
        setStatus(tr("WaveNode not found - retrying"));
        m_retryTimer.start();
        return;
    }
    if (openPort(target)) {
        return;
    }
    m_retryTimer.start();
}

void WaveNodeUsb::stop()
{
    m_retryTimer.stop();
    m_txTimer.stop();
#ifdef Q_OS_WIN
    closeD2xx();
#endif
    if (m_port.isOpen()) {
        m_port.close();
    }
    setStatus(tr("Stopped"));
}

bool WaveNodeUsb::isOpen() const
{
#ifdef Q_OS_WIN
    if (m_ftHandle != nullptr) {
        return true;
    }
#endif
    return m_port.isOpen();
}

QString WaveNodeUsb::portName() const
{
#ifdef Q_OS_WIN
    if (m_ftHandle != nullptr && !m_serial.isEmpty()) {
        return m_serial;
    }
#endif
    return m_port.portName();
}

bool WaveNodeUsb::openPort(const QString& name)
{
#ifdef Q_OS_WIN
    closeD2xx();
#endif
    if (m_port.isOpen()) {
        if (m_port.portName() == name) {
            return true;
        }
        m_port.close();
    }
    m_port.setPortName(name);
    m_port.setBaudRate(115200);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port.open(QIODevice::ReadWrite)) {
        setStatus(tr("Cannot open %1: %2").arg(name, m_port.errorString()));
        return false;
    }
    m_buffer.clear();
    m_haveFrame = false;
    m_retryTimer.stop();
    setStatus(tr("%1: connected").arg(name));
    m_txTimer.start();
    return true;
}

void WaveNodeUsb::retryOpen()
{
#ifdef Q_OS_WIN
    if (openD2xx(QString())) {
        return;
    }
#endif
    const QString target = m_port.portName().isEmpty() ? findWaveNodePort() : m_port.portName();
    if (!target.isEmpty()) {
        openPort(target);
    }
}

void WaveNodeUsb::setStatus(const QString& text)
{
    if (m_status == text) {
        return;
    }
    m_status = text;
    emit statusChanged(m_status);
}

void WaveNodeUsb::onReadyRead()
{
    m_buffer.append(m_port.readAll());
    processBuffer();
}

unsigned int WaveNodeUsb::read12(const unsigned char* p)
{
    return (unsigned int)p[0] | (((unsigned int)p[1] & 0x0F) << 8);
}

double WaveNodeUsb::rawToWatts(unsigned int raw, int sensor, unsigned char sensorTypes)
{
    const int type = (sensorTypes >> (sensor * 2)) & 0x03;
    double coef = 200.0; // HF-1 / UHF-1 / other
    if (type == 1) {
        coef = 800.0; // 8 KW
    } else if (type == 2) {
        coef = 5.0; // LP-1
    }
    const double v = double(raw) * kAdcRefVolts / 4095.0;
    return coef * v * v;
}

double WaveNodeUsb::computeSwr(unsigned int rawFwd, unsigned int rawRef, double fwdWatts)
{
    // Below the 1 W validity threshold SWR is not meaningful; show a matched
    // line (1.00) and let swrValid mark the low-power case. Above it, a
    // reflected sample at or over the forward sample reads 99.9.
    if (fwdWatts < kSwrMinWatts) {
        return 1.0;
    }
    if (rawFwd == 0 || rawRef >= rawFwd) {
        return 99.9;
    }
    const double ratio = double(rawRef) / double(rawFwd);
    double swr = (1.0 + ratio) / (1.0 - ratio);
    return std::clamp(swr, 1.0, 99.9);
}

void WaveNodeUsb::processBuffer()
{
    while (m_buffer.size() >= 64) {
        const auto* data = reinterpret_cast<const unsigned char*>(m_buffer.constData());
        const int n = m_buffer.size();
        int statusStart = -1;
        int fastStart = -1;
        for (int i = 0; i <= n - 64; ++i) {
            if (data[i] == 0x01 && data[i + 61] == 0xFF && data[i + 62] == 0xF0) {
                statusStart = i;
                break;
            }
        }
        for (int i = 0; i <= n - 1050; ++i) {
            if (data[i] == 0xAA && data[i + 1] == 0xFF && data[i + 2] == 0x55
                && data[i + 1049] == 0x77) {
                fastStart = i;
                break;
            }
        }
        int start = -1;
        bool fast = false;
        if (fastStart >= 0 && (statusStart < 0 || fastStart < statusStart)) {
            start = fastStart;
            fast = true;
        } else if (statusStart >= 0) {
            start = statusStart;
        }
        if (start < 0) {
            // Keep enough bytes for a fast frame straddling this read.
            const int keep = qMin(1049, n);
            m_buffer = m_buffer.right(keep);
            return;
        }
        if (start > 0) {
            m_buffer.remove(0, start);
        }
        if (fast) {
            if (m_buffer.size() < 1050) {
                return;
            }
            parseFastFrame(reinterpret_cast<const unsigned char*>(m_buffer.constData()));
            m_buffer.remove(0, 1050);
        } else {
            if (m_buffer.size() < 64) {
                return;
            }
            parseFrame(reinterpret_cast<const unsigned char*>(m_buffer.constData()));
            m_buffer.remove(0, 64);
        }
    }
}

void WaveNodeUsb::parseFastFrame(const unsigned char* frame)
{
    // AA FF 55, one unused byte, 1045 samples, 77 end.
    ++m_fastFrames;
    if (!m_scope) {
        return;
    }
    QVector<quint8> samples(1045);
    for (int i = 0; i < 1045; ++i) {
        samples[i] = frame[4 + i];
    }
    emit fastSamples(samples, m_scopeChannel);
}

void WaveNodeUsb::parseFrame(const unsigned char* frame)
{
    memcpy(m_lastFrame, frame, sizeof(m_lastFrame));
    m_haveFrame = true;
    ++m_statusFrames;

    WaveNodeReadings r;
    const unsigned char sensorTypes = frame[52];
    for (int n = 0; n < 4; ++n) {
        const unsigned char* avg = frame + 1 + (n * 4);
        const unsigned char* peak = frame + 17 + (n * 4);
        const unsigned int fwdAvg = read12(avg);
        const unsigned int refAvg = read12(avg + 2);
        const unsigned int fwdPeak = read12(peak);
        const unsigned int refPeak = read12(peak + 2);
        r.fwdAvgW[n] = rawToWatts(fwdAvg, n, sensorTypes);
        r.fwdPeakW[n] = rawToWatts(fwdPeak, n, sensorTypes);
        r.refAvgW[n] = rawToWatts(refAvg, n, sensorTypes);
        r.refPeakW[n] = rawToWatts(refPeak, n, sensorTypes);
        r.swr[n] = computeSwr(fwdAvg, refAvg, r.fwdAvgW[n]);
        r.swrValid[n] = r.fwdAvgW[n] >= kSwrMinWatts;
    }

    r.dcVolts = double(read12(frame + 33)) * kDcVoltsFullScale / 4095.0;
    r.dcAmps = double(read12(frame + 35)) * kDcAmpsFullScale / 4095.0;
    for (int i = 0; i < 4; ++i) {
        r.auxVolts[i] = double(read12(frame + 37 + (i * 2))) * kAdcRefVolts / 4095.0;
    }
    // Aux 1 and 2 carry the two temperature sensors on this station.
    for (int i = 0; i < 2; ++i) {
        r.tempC[i] = r.auxVolts[i] * kTempCPerVolt + kTempOffsetC;
        r.tempF[i] = r.tempC[i] * 9.0 / 5.0 + 32.0;
    }

    r.logicIn = frame[50] & 0x0F;
    r.swrProtect = (frame[51] & 0x0F) != 0;
    r.sensorTypes = sensorTypes;
    r.firmware = frame[53];
    r.swrTrip = (frame[54] & 0x01) != 0;
    r.valid = true;

    m_last = r;
    emit readingsChanged(r);
}

void WaveNodeUsb::sendHostPacket()
{
    if (!isOpen() || !m_haveFrame) {
        return;
    }
    unsigned char pkt[14]{};
    pkt[0] = 0x01;
    pkt[1] = (unsigned char)((m_outputs & 0x0F) << 4);
    pkt[2] = m_lastFrame[52];
    pkt[3] = (unsigned char)(2000 & 0xFF);
    pkt[4] = (unsigned char)((2000 >> 8) & 0xFF);
    pkt[5] = (unsigned char)((m_scope ? (m_scopeChannel & 0x01) : 0x00)
                             | (m_swrProtect ? 0x02 : 0x00));
    pkt[6] = (unsigned char)(m_scope ? qBound(0, m_scopeRange, 2) : 0x00);
    pkt[7] = m_lastFrame[51];
    pkt[8] = (unsigned char)(m_counter++);
    pkt[9] = 0x00;
    pkt[10] = m_scope ? 0x01 : 0x00;
    pkt[11] = m_resetPulse ? 0x01 : 0x00;
    m_resetPulse = false;
    pkt[12] = m_doubleRate ? 0x01 : 0x00;
    pkt[13] = 0x0A;
    writeBytes(reinterpret_cast<const char*>(pkt), sizeof(pkt));
#ifdef Q_OS_WIN
    if (m_ftHandle != nullptr) {
        setStatus(tr("%1 (USB D2XX): status %2, fast %3")
                      .arg(m_serial)
                      .arg(m_statusFrames)
                      .arg(m_fastFrames));
    }
#endif
}

bool WaveNodeUsb::writeBytes(const char* data, int size)
{
#ifdef Q_OS_WIN
    if (m_ftHandle != nullptr) {
        unsigned long written = 0;
        return gFtWrite && gFtWrite(m_ftHandle, const_cast<char*>(data), unsigned long(size), &written) == 0
            && written == unsigned long(size);
    }
#endif
    return m_port.write(data, size) == size;
}

void WaveNodeUsb::setOutputs(int mask)
{
    m_outputs = mask & 0x0F;
}

void WaveNodeUsb::resetSwr()
{
    m_resetPulse = true;
}

void WaveNodeUsb::setSwrProtect(bool on)
{
    m_swrProtect = on;
}

void WaveNodeUsb::setDoubleUpdateRate(bool on)
{
    m_doubleRate = on;
}

void WaveNodeUsb::setScopeEnabled(bool on)
{
    m_scope = on;
}

void WaveNodeUsb::setScopeChannel(int channel)
{
    m_scopeChannel = channel & 0x01;
}

void WaveNodeUsb::setScopeRange(int range)
{
    m_scopeRange = qBound(0, range, 2);
}

#ifdef Q_OS_WIN
bool WaveNodeUsb::loadD2xx()
{
    if (m_ftdiModule != nullptr) {
        return gFtOpenEx != nullptr;
    }
    m_ftdiModule = LoadLibraryW(L"ftd2xx.dll");
    if (m_ftdiModule == nullptr) {
        return false;
    }
    const auto sym = [this](const char* name) { return GetProcAddress(m_ftdiModule, name); };
    gFtOpen = reinterpret_cast<FT_OpenFn>(sym("FT_Open"));
    gFtOpenEx = reinterpret_cast<FT_OpenExFn>(sym("FT_OpenEx"));
    gFtClose = reinterpret_cast<FT_CloseFn>(sym("FT_Close"));
    gFtRead = reinterpret_cast<FT_ReadFn>(sym("FT_Read"));
    gFtWrite = reinterpret_cast<FT_WriteFn>(sym("FT_Write"));
    gFtSetBaud = reinterpret_cast<FT_SetBaudFn>(sym("FT_SetBaudRate"));
    gFtSetData = reinterpret_cast<FT_SetDataFn>(sym("FT_SetDataCharacteristics"));
    gFtSetTimeouts = reinterpret_cast<FT_SetTimeoutsFn>(sym("FT_SetTimeouts"));
    gFtPurge = reinterpret_cast<FT_PurgeFn>(sym("FT_Purge"));
    gFtGetQueue = reinterpret_cast<FT_GetQueueFn>(sym("FT_GetQueueStatus"));
    if ((!gFtOpen && !gFtOpenEx) || !gFtClose || !gFtRead || !gFtWrite || !gFtSetBaud
        || !gFtSetData || !gFtSetTimeouts || !gFtPurge || !gFtGetQueue) {
        FreeLibrary(m_ftdiModule);
        m_ftdiModule = nullptr;
        return false;
    }
    return true;
}

bool WaveNodeUsb::openD2xx(const QString& serial)
{
    if (!loadD2xx()) {
        return false;
    }
    if (m_ftHandle != nullptr) {
        return true;
    }

    // The WaveNode's FTDI serial is on its COM port; use it so the other
    // FTDI adapter on this PC is not opened. If the serial is not known,
    // try each D2XX index.
    QString target = serial;
    if (target.isEmpty()) {
        for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
            if (info.vendorIdentifier() == 0x0403 && info.productIdentifier() == 0xB028) {
                target = info.serialNumber();
                break;
            }
        }
    }

    FT_HANDLE handle = nullptr;
    if (!target.isEmpty() && gFtOpenEx != nullptr) {
        const QByteArray name = target.toLatin1();
        const FT_STATUS status = gFtOpenEx(const_cast<char*>(name.constData()),
                                           kFtOpenBySerial, &handle);
        if (status != 0) {
            handle = nullptr;
        }
    }
    if (handle == nullptr && gFtOpen != nullptr) {
        for (int index = 0; index < 4 && handle == nullptr; ++index) {
            if (gFtOpen(index, &handle) != 0) {
                handle = nullptr;
            }
        }
    }
    if (handle == nullptr) {
        return false;
    }

    gFtSetBaud(handle, 115200);
    gFtSetData(handle, 8, 0, 0);
    gFtSetTimeouts(handle, 100, 100);
    gFtPurge(handle, kFtPurgeRxTx);
    m_ftHandle = handle;
    m_serial = target.isEmpty() ? QStringLiteral("WN-2") : target;
    m_buffer.clear();
    m_haveFrame = false;
    m_retryTimer.stop();
    setStatus(tr("%1 (USB D2XX): connected").arg(m_serial));
    m_pollTimer.start();
    m_txTimer.start();
    return true;
}

void WaveNodeUsb::closeD2xx()
{
    if (m_ftHandle == nullptr) {
        return;
    }
    m_pollTimer.stop();
    if (gFtClose != nullptr) {
        gFtClose(m_ftHandle);
    }
    m_ftHandle = nullptr;
}

void WaveNodeUsb::pollD2xx()
{
    if (m_ftHandle == nullptr || gFtGetQueue == nullptr) {
        return;
    }
    unsigned long available = 0;
    if (gFtGetQueue(m_ftHandle, &available) != 0 || available == 0) {
        return;
    }
    QByteArray chunk(int(std::min<unsigned long>(available, 65536)), 0);
    unsigned long got = 0;
    if (gFtRead(m_ftHandle, chunk.data(), unsigned long(chunk.size()), &got) != 0 || got == 0) {
        return;
    }
    m_buffer.append(chunk.constData(), int(got));
    processBuffer();
}
#endif
