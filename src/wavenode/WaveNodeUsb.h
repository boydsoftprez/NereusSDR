#pragma once
// WaveNode 2026.12.11 (WD5Y) - direct USB reader for the WaveNode WN-2.
//
// Reads the 64-byte status packets from the WN-2's FTDI interface (virtual
// COM port) and writes the 14-byte control packet, per
// "Description of WaveNode USB Data Format Rev.3" and POWER_CAL_3.
// Ported from the vendor WN_Demo direct-COM reader; no WN2 program and no
// Windows messages are used.
#include <QByteArray>
#include <QObject>
#include <QSerialPort>
#include <QString>
#include <QTimer>
#include <QVector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

struct WaveNodeReadings {
    double fwdPeakW[4]{};
    double fwdAvgW[4]{};
    double refPeakW[4]{};
    double refAvgW[4]{};
    double swr[4]{};
    bool swrValid[4]{};
    double dcVolts = 0.0;
    double dcAmps = 0.0;
    double auxVolts[4]{};
    double tempC[2]{};
    double tempF[2]{};
    int logicIn = 0;
    int bandCode = 0;
    QString bandName;
    bool swrTrip = false;
    bool swrProtect = true;
    int sensorTypes = 0;
    int firmware = 0;
    bool valid = false;
};

class WaveNodeUsb : public QObject {
    Q_OBJECT
public:
    explicit WaveNodeUsb(QObject* parent = nullptr);

    // Opens the port (VID 0403 / PID B028 when name is empty) and starts
    // reading. Safe to call while the hardware is off: it retries.
    void start(const QString& portName = QString());
    void stop();
    bool isOpen() const;
    QString portName() const;
    QString status() const { return m_status; }

    void setOutputs(int mask);
    void resetSwr();
    void setSwrProtect(bool on);
    void setDoubleUpdateRate(bool on);
    // Output-spectrum fast sampling (1050-byte AA FF 55 frames).
    void setScopeEnabled(bool on);
    void setScopeChannel(int channel); // 0 = sensor #1, 1 = sensor #2
    void setScopeRange(int range);     // 0 low, 1 middle, 2 high byte

signals:
    void readingsChanged(const WaveNodeReadings& readings);
    void statusChanged(const QString& status);
    void fastSamples(const QVector<quint8>& samples, int channel);

private slots:
    void onReadyRead();
    void retryOpen();
    void sendHostPacket();

private:
    static QString findWaveNodePort();
    bool openPort(const QString& name);
    bool loadD2xx();
    bool openD2xx(const QString& serial);
    void closeD2xx();
    void pollD2xx();
    bool writeBytes(const char* data, int size);
    void setStatus(const QString& text);
    void processBuffer();
    void parseFrame(const unsigned char* frame);
    void parseFastFrame(const unsigned char* frame);
    static unsigned int read12(const unsigned char* p);
    static double rawToWatts(unsigned int raw, int sensor, unsigned char sensorTypes);
    static double computeSwr(unsigned int rawFwd, unsigned int rawRef, double fwdWatts);

    QSerialPort m_port;
    QTimer m_txTimer;
    QTimer m_retryTimer;
    QByteArray m_buffer;
    unsigned char m_lastFrame[64]{};
    bool m_haveFrame = false;
    QString m_status;
    WaveNodeReadings m_last;
    int m_counter = 0;
    int m_outputs = 0;
    bool m_resetPulse = false;
    bool m_swrProtect = true;
    bool m_doubleRate = true;
    bool m_scope = false;
    int m_scopeChannel = 1;
    int m_scopeRange = 0;
    int m_statusFrames = 0;
    int m_fastFrames = 0;

#ifdef Q_OS_WIN
    HMODULE m_ftdiModule = nullptr;
    void* m_ftHandle = nullptr;
    QString m_serial;
    QTimer m_pollTimer;
#endif
};
