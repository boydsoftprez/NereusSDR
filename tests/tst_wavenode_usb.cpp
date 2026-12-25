// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. Packets are built here from WaveNode's
// published byte table. No real meter, no recorded data.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "core/AppSettings.h"
#include "core/accessories/WaveNodeUsb.h"
#include "gui/applets/AudioToolsDialog.h"
#include "gui/applets/WaveNodeUsbPanel.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"

#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QMenu>
#include <QMutex>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>
#include <array>
#include <cmath>

namespace NereusSDR {
namespace {
using Type = WaveNodeSensorType;
using Fault = WaveNodeInput::Fault;
using Device = WaveNodeInput::Device;

// "Description of WaveNode USB Data Format", Rev. 3: the table's bytes 0 to
// 62 and the one more byte that Note 2's 64 needs.
struct Packet {
    std::array<int, 4> forward{};
    std::array<int, 4> reflected{};
    std::array<int, 4> peak{};
    quint8 types = 0;
    quint8 number = 0;

    QByteArray bytes() const
    {
        QByteArray result(64, '\0');
        const auto put = [&](int at, int count) {
            result[at] = char(count & 0xff);
            result[at + 1] = char(count >> 8);
        };
        result[0] = 0x01;
        for (int i = 0; i < 4; ++i) {
            put(1 + 4 * i, forward[i]);
            put(3 + 4 * i, reflected[i]);
            put(17 + 4 * i, peak[i]);
        }
        result[52] = char(types);
        result[56] = char(number);
        result[61] = char(0xff);
        result[62] = char(0xf0);
        return result;
    }
};

int countFor(double volts) { return int(std::lround(volts / 3.6 * 4095)); }

// A bench of USB devices, shared with the reader's thread.
struct Bench {
    QMutex mutex;
    QList<Device> devices;
    QByteArray waiting;
    QString opened;
    Fault fault = Fault::None;
    bool pulled = false;
    int opens = 0;
    int closes = 0;
    QThread* thread = nullptr;
};

class BenchInput final : public WaveNodeInput {
public:
    explicit BenchInput(Bench* bench) : m_bench(bench) {}
    Fault scan(QList<Device>* found) override
    {
        QMutexLocker lock(&m_bench->mutex);
        *found = m_bench->devices;
        return Fault::None;
    }
    Fault open(const Device& device) override
    {
        QMutexLocker lock(&m_bench->mutex);
        ++m_bench->opens;
        m_bench->thread = QThread::currentThread();
        if (m_bench->fault == Fault::None) { m_bench->opened = device.serial; }
        return m_bench->fault;
    }
    bool read(QByteArray* bytes) override
    {
        QMutexLocker lock(&m_bench->mutex);
        *bytes = std::exchange(m_bench->waiting, {});
        return !m_bench->pulled;
    }
    void close() override
    {
        QMutexLocker lock(&m_bench->mutex);
        ++m_bench->closes;
        m_bench->opened.clear();
    }
    int pollMs() const override { return 5; }

private:
    Bench* m_bench;
};

// Pictures are taken without a window on the screen.
class KeepOffScreen final : public QObject {
public:
    KeepOffScreen() { qApp->installEventFilter(this); }
    ~KeepOffScreen() override { qApp->removeEventFilter(this); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Polish) {
            if (auto* widget = qobject_cast<QWidget*>(watched); widget && widget->isWindow()) {
                widget->setAttribute(Qt::WA_DontShowOnScreen, true);
            }
        }
        return false;
    }
};

const Device kMeter{WaveNodeInput::kUsbId, QStringLiteral("WN200123"), 1};
const Device kSecondMeter{WaveNodeInput::kUsbId, QStringLiteral("WN200456"), 2};
// An FTDI band-data adapter, the device this must never open.
const Device kAdapter{0x04036001, QStringLiteral("A50285BI"), 3};
} // namespace

class WaveNodeUsbTest : public QObject {
    Q_OBJECT

    static QJsonObject reading(WaveNodeUsb& usb, int sensor = 1)
    {
        QJsonObject sources;
        usb.addReadings(sources, sensor, false);
        return sources.isEmpty() ? QJsonObject{} : sources.begin().value().toObject();
    }

    static Packet hundredWatts()
    {
        Packet packet;
        packet.forward[0] = countFor(0.707);
        packet.reflected[0] = countFor(0.071);
        packet.peak[0] = countFor(0.999);
        return packet;
    }

private slots:
    void init() { AppSettings::instance().remove(QStringLiteral("WaveNodeUsb/Device")); }

    // WaveNode's power_cal_3, every row: converter volts, HF-1 watts, 8KW
    // watts, LP-1 watts, and the SWR for that power with 1 W reflected.
    void publishedTable()
    {
        struct Row { double volts, standard, eightKw, lp1, swr; };
        static constexpr Row kRows[] = {
            {0.000, 0, 0, 0.000, 0},          {0.071, 1, 4, 0.025, 0},
            {0.100, 2, 8, 0.050, 5.828},      {0.122, 3, 12, 0.075, 3.732},
            {0.141, 4, 16, 0.100, 3.000},     {0.158, 5, 20, 0.125, 2.618},
            {0.223, 10, 40, 0.250, 1.925},    {0.316, 20, 80, 0.500, 1.576},
            {0.353, 25, 100, 0.625, 1.500},   {0.387, 30, 120, 0.750, 1.447},
            {0.447, 40, 160, 1.000, 1.376},   {0.500, 50, 200, 1.250, 1.329},
            {0.547, 60, 240, 1.500, 1.296},   {0.591, 70, 280, 1.750, 1.271},
            {0.632, 80, 320, 2.000, 1.252},   {0.670, 90, 360, 2.250, 1.236},
            {0.707, 100, 400, 2.500, 1.222},  {0.999, 200, 800, 5.000, 1.152},
            {1.224, 300, 1200, 7.500, 1.123}, {1.413, 400, 1600, 10.000, 1.105},
            {1.580, 500, 2000, 12.500, 1.094}, {1.731, 600, 2400, 15.000, 1.085},
            {1.869, 700, 2800, 17.500, 1.079}, {1.999, 800, 3200, 20.000, 1.073},
            {2.120, 900, 3600, 22.500, 1.069}, {2.234, 1000, 4000, 25.000, 1.065},
            {2.344, 1100, 4400, 27.500, 1.062}, {2.448, 1200, 4800, 30.000, 1.059},
            {2.548, 1300, 5200, 32.500, 1.057}, {2.644, 1400, 5600, 35.000, 1.055},
            {2.737, 1500, 6000, 37.500, 1.053}, {2.826, 1600, 6400, 40.000, 1.051},
            {2.913, 1700, 6800, 42.500, 1.050}, {2.998, 1800, 7200, 45.000, 1.048},
            {3.080, 1900, 7600, 47.500, 1.047}, {3.160, 2000, 8000, 50.000, 1.046},
        };
        double largest = 0;
        for (const auto& row : kRows) {
            const int count = countFor(row.volts);
            const auto check = [&](Type type, double expected) {
                const auto watts = WaveNodeStream::watts(count, type);
                QVERIFY(watts);
                if (expected == 0) {
                    QCOMPARE(*watts, 0.0);
                    return;
                }
                const double error = std::abs(*watts / expected - 1);
                largest = std::max(largest, error);
                // The table's three decimals and the nearest whole count.
                QVERIFY2(error < (row.standard >= 100 ? 0.003 : 0.015), qPrintable(QString::number(expected)));
            };
            check(Type::Standard, row.standard);
            check(Type::EightKw, row.eightKw);
            check(Type::Lp1, row.lp1);
            QVERIFY(!WaveNodeStream::watts(count, Type::Other));
            if (row.swr > 0) {
                QVERIFY(std::abs(*WaveNodeStream::swr(row.standard, 1) - row.swr) < 0.001);
            }
        }
        qInfo("Largest error against the published table: %.2f %%", largest * 100);
        // No reading rather than a perfect or an endless SWR.
        QVERIFY(!WaveNodeStream::swr(0, 0));
        QVERIFY(!WaveNodeStream::swr(10, 10));
        QVERIFY(!WaveNodeStream::swr(10, 11));
        QCOMPARE(*WaveNodeStream::swr(10, 0), 1.0);
    }

    void fourSensorsAndTheirTypes()
    {
        Packet packet;
        packet.forward = {countFor(0.707), countFor(1.580), countFor(2.998), countFor(1.0)};
        packet.reflected = {countFor(0.071), countFor(0.100), 0, countFor(0.1)};
        packet.peak = {countFor(0.999), countFor(1.999), countFor(3.160), countFor(1.0)};
        packet.types = 0b11100100; // sensor 4 other, 3 LP-1, 2 8KW, 1 HF-1
        const QByteArray bytes = packet.bytes();
        for (qsizetype split = 0; split < bytes.size() - 1; ++split) {
            WaveNodeStream stream;
            stream.feed(QByteArrayView(bytes).first(split), 10);
            QVERIFY(!stream.sensor(1, 10));
            stream.feed(QByteArrayView(bytes).sliced(split), 20);
            QVERIFY(stream.sensor(1, 20));
        }
        WaveNodeStream stream;
        stream.feed(bytes, 0);
        const auto one = stream.sensor(1, 0);
        const auto two = stream.sensor(2, 0);
        const auto three = stream.sensor(3, 0);
        const auto four = stream.sensor(4, 0);
        QVERIFY(one && two && three && four);
        QVERIFY(std::abs(*one->forward - 100) < 0.5 && std::abs(*one->peak - 200) < 0.6);
        QVERIFY(std::abs(*one->reflected - 1) < 0.02 && std::abs(*one->swr - 1.222) < 0.003);
        QVERIFY(std::abs(*two->forward - 2000) < 5 && std::abs(*two->peak - 3200) < 10);
        QVERIFY(std::abs(*three->forward - 45) < 0.1 && std::abs(*three->peak - 50) < 0.1);
        QCOMPARE(*three->swr, 1.0);
        QCOMPARE(four->type, Type::Other);
        QVERIFY(!four->forward && !four->reflected && !four->peak && !four->swr);
        QVERIFY(!stream.sensor(0, 0) && !stream.sensor(5, 0));
        // Under the table's first row SWR has no reading, on every scale.
        packet.forward = {countFor(0.069), countFor(0.069), countFor(0.069), 0};
        packet.reflected = {};
        stream.feed(packet.bytes(), 1);
        for (int number = 1; number <= 3; ++number) {
            QVERIFY(stream.sensor(number, 1)->forward && !stream.sensor(number, 1)->swr);
        }
    }

    void findsPacketsAgainAfterGarbage()
    {
        Packet packet = hundredWatts();
        packet.number = 254;
        WaveNodeStream stream;
        // The tail of one packet, then a fast sample block full of 01s.
        QByteArray samples = QByteArray::fromHex("aaff5500") + QByteArray(1043, 0x01) + QByteArray(1, 0x77);
        stream.feed(packet.bytes().sliced(30) + samples + packet.bytes(), 0);
        QVERIFY(stream.sensor(1, 0));
        QCOMPARE(stream.missed(), 0);
        QCOMPARE(stream.rejected(), 0);
        // The packet number runs over from 255 to 0.
        for (int number : {255, 0, 1}) {
            packet.number = quint8(number);
            stream.feed(samples + packet.bytes(), 100);
        }
        QCOMPARE(stream.missed(), 0);
        packet.number = 4;
        stream.feed(packet.bytes(), 200);
        QCOMPARE(stream.missed(), 2);
    }

    void damagedPacketIsNoReading()
    {
        Packet packet = hundredWatts();
        for (const int bad : {2, 61, 62}) {
            WaveNodeStream stream;
            packet.number = 0;
            stream.feed(packet.bytes(), 0);
            QVERIFY(stream.sensor(1, 0));
            packet.number = 1;
            QByteArray damaged = packet.bytes();
            damaged[bad] = 0x33;
            stream.feed(damaged, 200);
            QVERIFY(!stream.sensor(1, 200));
            QCOMPARE(stream.rejected(), 1);
            packet.number = 2;
            stream.feed(packet.bytes(), 400);
            QVERIFY(stream.sensor(1, 400));
        }
    }

    void staleReadingClears()
    {
        WaveNodeStream stream;
        QVERIFY(!stream.sensor(1, 0));
        const QByteArray bytes = hundredWatts().bytes();
        stream.feed(bytes, 1000);
        QVERIFY(stream.sensor(1, 2999));
        QVERIFY(!stream.sensor(1, 3000));
        // Half a packet from before a silence does not join one after it.
        stream.feed(bytes.first(20), 4000);
        stream.feed(bytes.sliced(20), 6000);
        QVERIFY(!stream.sensor(1, 6000));
    }

    void offUntilPickedAndReadsOffTheGuiThread()
    {
        Bench bench;
        bench.devices = {kAdapter, kMeter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        usb.scan(false);
        QTRY_COMPARE(usb.view(false).devices, QStringList{kMeter.serial});
        QCOMPARE(usb.view(false).status, QStringLiteral("Off"));
        QCOMPARE(bench.opens, 0);
        QVERIFY(reading(usb).isEmpty());

        usb.select(false, kMeter.serial);
        QTRY_VERIFY(usb.reading());
        {
            QMutexLocker lock(&bench.mutex);
            QVERIFY(bench.thread && bench.thread != QThread::currentThread());
            bench.waiting = hundredWatts().bytes();
        }
        QTRY_COMPARE(usb.view(false).status, QStringLiteral("Reading"));
        const auto now = reading(usb);
        QVERIFY(std::abs(now.value("fwdpwr").toDouble() - 100) < 0.5);
        QVERIFY(std::abs(now.value("peakpwr").toDouble() - 200) < 0.6);
        QVERIFY(now.value("usb").toBool());
        QVERIFY(now.value("ageMs").toObject().value("swr").toInteger(-1) >= 0);

        usb.select(false, {});
        QTRY_COMPARE(bench.closes, 1);
        QVERIFY(reading(usb).isEmpty());
        QCOMPARE(usb.view(false).status, QStringLiteral("Off"));
    }

    void refusesAnythingButAWaveNode()
    {
        // The saved choice names a device that is not a WaveNode.
        AppSettings::instance().setValue(QStringLiteral("WaveNodeUsb/Device"), kAdapter.serial);
        Bench bench;
        bench.devices = {kAdapter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        QTRY_VERIFY(usb.view(false).status.contains(QStringLiteral("is not plugged in")));
        QCOMPARE(bench.opens, 0);
        QCOMPARE(reading(usb).value("fwdpwr").toDouble(), -1.0);
        QCOMPARE(reading(usb).value("swr").toDouble(), -1.0);
    }

    void unplugIsNoReading()
    {
        Bench bench;
        bench.devices = {kMeter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        usb.select(false, kMeter.serial);
        QTRY_VERIFY(usb.reading());
        {
            QMutexLocker lock(&bench.mutex);
            bench.waiting = hundredWatts().bytes();
        }
        QTRY_VERIFY(reading(usb).value("fwdpwr").toDouble() > 0);
        {
            QMutexLocker lock(&bench.mutex);
            bench.pulled = true;
            bench.devices.clear();
        }
        QTRY_VERIFY(!usb.reading());
        for (const char* value : {"fwdpwr", "refpwr", "swr", "peakpwr"}) {
            QCOMPARE(reading(usb).value(QLatin1String(value)).toDouble(), -1.0);
        }
        QVERIFY(usb.view(false).status.contains(QStringLiteral("is not plugged in")));
    }

    void twoWaveNodes()
    {
        Bench bench;
        bench.devices = {kSecondMeter, kMeter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        usb.scan(false);
        QTRY_COMPARE(usb.view(false).devices, (QStringList{kMeter.serial, kSecondMeter.serial}));
        usb.select(false, kSecondMeter.serial);
        QTRY_VERIFY(usb.reading());
        {
            QMutexLocker lock(&bench.mutex);
            QCOMPARE(bench.opened, kSecondMeter.serial);
            // The same serial number twice: neither can be told apart.
            bench.devices = {kMeter, {kMeter.usbId, kMeter.serial, 9}};
            bench.opens = 0;
        }
        usb.select(false, kMeter.serial);
        QTRY_VERIFY(usb.view(false).status.contains(QStringLiteral("same serial number")));
        QCOMPARE(bench.opens, 0);
    }

    void plainMessages_data()
    {
        QTest::addColumn<int>("fault");
        QTest::addColumn<QString>("words");
#ifdef Q_OS_LINUX
        QTest::newRow("denied") << int(Fault::Denied) << QStringLiteral("device access rule");
#else
        QTest::newRow("denied") << int(Fault::Denied) << QStringLiteral("could not be opened");
#endif
#ifdef Q_OS_MAC
        QTest::newRow("busy") << int(Fault::Busy) << QStringLiteral("serial driver");
#else
        QTest::newRow("busy") << int(Fault::Busy) << QStringLiteral("Another program is using");
#endif
        QTest::newRow("failed") << int(Fault::Failed) << QStringLiteral("could not be set up");
    }

    void plainMessages()
    {
        QFETCH(int, fault);
        QFETCH(QString, words);
        Bench bench;
        bench.devices = {kMeter};
        bench.fault = Fault(fault);
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        usb.select(false, kMeter.serial);
        QTRY_VERIFY2(usb.view(false).status.contains(words), qPrintable(usb.view(false).status));
    }

    void captureAndReplay()
    {
        QTemporaryDir home;
        const QString path = home.filePath(QStringLiteral("meter.wvn"));
        Bench bench;
        bench.devices = {kMeter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        QVERIFY(!usb.startCapture(path));
        usb.select(false, kMeter.serial);
        QTRY_VERIFY(usb.reading());
        QVERIFY(usb.startCapture(path));
        {
            QMutexLocker lock(&bench.mutex);
            bench.waiting = "noise" + hundredWatts().bytes();
        }
        QTRY_VERIFY(reading(usb).value("fwdpwr").toDouble() > 0);
        QVERIFY(usb.finishCapture());
        usb.select(false, {});
        QVERIFY(usb.replayFile(path));
        QTRY_VERIFY(std::abs(reading(usb).value("fwdpwr").toDouble() - 100) < 0.5);
        QJsonObject sources;
        usb.addReadings(sources, 1, false);
        QCOMPARE(sources.keys(), QStringList{WaveNodeUsb::replayId()});
        // The replay ends by itself and leaves no reading behind.
        QTRY_VERIFY_WITH_TIMEOUT(reading(usb).isEmpty(), 5000);
        QCOMPARE(usb.error(), QStringLiteral("Replay finished."));
        QFile broken(home.filePath(QStringLiteral("broken.wvn")));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("Nereus-HF-AUTO-1\n0 01\n");
        broken.close();
        QVERIFY(!usb.replayFile(broken.fileName()));
    }

    void localAndRemoteWindowsShareOneReading()
    {
        Bench bench;
        bench.devices = {kMeter};
        AppSettings::instance().setValue(QStringLiteral("WaveNodeUsb/Device"), kMeter.serial);
        RadioModel model;
        WaveNodeUsb usb(&model, std::make_unique<BenchInput>(&bench));
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QTRY_VERIFY(usb.reading());
        {
            QMutexLocker lock(&bench.mutex);
            bench.waiting = hundredWatts().bytes();
        }
        QTRY_VERIFY(tools->waveNode(1).begin().value().toObject().value("fwdpwr").toDouble() > 0);

        RadioModel window(RadioModel::Role::Remote);
        auto* remote = window.findChild<AudioTools*>();
        QVERIFY(remote);
        QVERIFY(remote->beginRead(1, -2, 1));
        remote->acceptRead(1, tools->snapshot(-2, 1));
        const auto there = remote->waveNode(1, false);
        QCOMPARE(there.keys(), tools->waveNode(1).keys());
        QVERIFY(std::abs(there.begin().value().toObject().value("peakpwr").toDouble() - 200) < 0.6);

        // The same meter model read by the window's own computer is a second
        // source, never a stand-in for the Core's.
        WaveNodeUsb own(&window, nullptr);
        own.m_device = kMeter.serial;
        const auto both = remote->waveNode(1, false);
        QCOMPARE(both.size(), 2);
        remote->clearRemote();
        QCOMPARE(remote->waveNode(1, false).size(), 1);
    }

    void requestsAndReplies()
    {
        Bench bench;
        bench.devices = {kMeter};
        WaveNodeUsb core(nullptr, std::make_unique<BenchInput>(&bench));
        WaveNodeUsb window(nullptr, nullptr);
        QVERIFY(!window.available(true) && !window.available(false));
        QVERIFY(window.view(true).status.startsWith(QStringLiteral("Update the Core")));
        quint32 id = 0;
        connect(&window, &WaveNodeUsb::requestCore, &window, [&](const QString& request) {
            if (window.beginRequest(++id)) { window.acceptReply(id, core.answer(request)); }
        });
        window.scan(true);
        QCOMPARE(id, 0u);
        window.offerCore(true);
        window.scan(true);
        window.select(true, kMeter.serial);
        QCOMPARE(window.view(true).device, kMeter.serial);
        QTRY_VERIFY(core.reading());
        // The window's own meter is untouched by the Core's choice.
        QCOMPARE(window.view(false).device, QString());
        window.offerCore(false);
        QVERIFY(window.view(true).device.isEmpty());

        for (const char* bad : {"", "{}", R"({"action":"write"})", R"({"action":"read","x":1})",
                                R"({"action":"select"})", R"({"action":"select","device":1})"}) {
            QVERIFY(core.answer(QString::fromLatin1(bad)).isEmpty());
        }
        WaveNodeUsb none(nullptr, nullptr);
        QVERIFY(none.answer(QStringLiteral(R"({"action":"read"})")).isEmpty());
    }

    void panelStates()
    {
        Bench bench;
        bench.devices = {kMeter};
        WaveNodeUsb usb(nullptr, std::make_unique<BenchInput>(&bench));
        QWidget host;
        auto* panel = waveNodeUsbPanel(&usb, true, &host);
        auto* place = panel->findChild<QComboBox*>(QStringLiteral("waveNodePlace"));
        auto* list = panel->findChild<QComboBox*>(QStringLiteral("waveNodeDevice"));
        auto* capture = panel->findChild<QPushButton*>(QStringLiteral("waveNodeCapture"));
        QVERIFY(place && list && capture);
        host.show();
        // An older Core: grayed out, with the reason.
        QVERIFY(place->currentData().toBool());
        QVERIFY(!list->isEnabled() && !capture->isEnabled());
        QVERIFY(list->toolTip().startsWith(QStringLiteral("Update the Core")));
        place->setCurrentIndex(1);
        QTRY_COMPARE(list->count(), 2);
        QVERIFY(list->isEnabled() && !capture->isEnabled());
        list->setCurrentIndex(1);
        emit list->activated(1);
        QTRY_VERIFY(capture->isEnabled());
        QCOMPARE(usb.view(false).device, kMeter.serial);
    }

    // The dialog in the black look, for looking at. NEREUS_GEAR_CAPTURE_DIR
    // names the folder; run with QT_QPA_PLATFORM=windows for real fonts.
    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_GEAR_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_GEAR_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        const auto shootContainer = [&](RadioModel& model, const QString& name, QSize size) {
            ContainerContentRegistry registry;
            registerWaveNode(registry, &model);
            QWidget owner;
            auto* panel = registry.createWidget(registry.makeEntry(QStringLiteral("meter.waveNodePanel")), &owner);
            QVERIFY(panel);
            owner.resize(size);
            panel->resize(size);
            owner.show();
            QTest::qWait(700);
            QVERIFY(owner.grab().save(QDir(dir).filePath(QStringLiteral("wavenode-%1.png").arg(name))));
        };
        const auto shoot = [&](RadioModel& model, const QString& name, int sensor = 1) {
            QWidget owner;
            QMenu menu;
            registerAudioTools(&menu, &model, &owner);
            for (auto* action : menu.actions()) {
                if (action->text().contains(QStringLiteral("WaveNode"))) { action->trigger(); }
            }
            auto* dialog = owner.findChild<QDialog*>();
            QVERIFY(dialog);
            dialog->findChild<QSpinBox*>()->setValue(sensor);
            QTest::qWait(1500);
            QVERIFY(dialog->grab().save(QDir(dir).filePath(QStringLiteral("wavenode-%1.png").arg(name))));
        };
        const auto keepSending = [](Bench& bench, const Packet& packet, QTimer& timer) {
            connect(&timer, &QTimer::timeout, &timer, [&bench, packet = Packet(packet)]() mutable {
                QMutexLocker lock(&bench.mutex);
                bench.waiting += packet.bytes();
                ++packet.number;
            });
            timer.start(100);
        };
        Packet packet = hundredWatts();
        packet.forward[1] = packet.forward[0];
        packet.types = 0b1100;
        {
            Bench bench;
            RadioModel model;
            new WaveNodeUsb(&model, std::make_unique<BenchInput>(&bench));
            shoot(model, QStringLiteral("off-none-found"));
        }
        {
            Bench bench;
            bench.devices = {kMeter, kSecondMeter};
            RadioModel model;
            auto* usb = new WaveNodeUsb(&model, std::make_unique<BenchInput>(&bench));
            shoot(model, QStringLiteral("off"));
            usb->select(false, kMeter.serial);
            QTRY_VERIFY(usb->reading());
            shoot(model, QStringLiteral("waiting"));
            QTimer timer;
            keepSending(bench, packet, timer);
            shoot(model, QStringLiteral("live"));
            shoot(model, QStringLiteral("no-scale"), 2);
            shootContainer(model, QStringLiteral("container"), {360, 260});
            shootContainer(model, QStringLiteral("container-small"), {256, 171});
            QTemporaryDir home;
            QVERIFY(usb->startCapture(home.filePath(QStringLiteral("a.wvn"))));
            shoot(model, QStringLiteral("capturing"));
            timer.stop();
            {
                QMutexLocker lock(&bench.mutex);
                bench.pulled = true;
                bench.devices.clear();
            }
            shoot(model, QStringLiteral("unplugged"));
        }
        const std::pair<Fault, const char*> kFaults[] = {
            {Fault::NoDriver, "no-driver"}, {Fault::Denied, "denied"}, {Fault::Busy, "busy"}};
        for (const auto& [fault, name] : kFaults) {
            AppSettings::instance().remove(QStringLiteral("WaveNodeUsb/Device"));
            Bench bench;
            bench.devices = {kMeter};
            bench.fault = fault;
            RadioModel model;
            auto* usb = new WaveNodeUsb(&model, std::make_unique<BenchInput>(&bench));
            usb->select(false, kMeter.serial);
            shoot(model, QLatin1String(name));
        }
        AppSettings::instance().remove(QStringLiteral("WaveNodeUsb/Device"));
        {
            RadioModel window(RadioModel::Role::Remote);
            auto* usb = new WaveNodeUsb(&window, nullptr);
            shoot(window, QStringLiteral("older-core"));
            Bench bench;
            bench.devices = {{WaveNodeInput::kUsbId, QStringLiteral("WN-2 WITH A VERY LONG SERIAL NUMBER 0123456789"), 1}};
            RadioModel station;
            auto* core = new WaveNodeUsb(&station, std::make_unique<BenchInput>(&bench));
            QTimer timer;
            keepSending(bench, packet, timer);
            quint32 id = 0;
            connect(usb, &WaveNodeUsb::requestCore, usb, [&](const QString& request) {
                if (usb->beginRequest(++id)) { usb->acceptReply(id, core->answer(request)); }
            });
            auto* here = window.findChild<AudioTools*>();
            auto* there = station.findChild<AudioTools*>();
            quint32 read = 0;
            connect(here, &AudioTools::remoteRead, here, [&](int channel, int sensor) {
                if (here->beginRead(++read, channel, sensor)) { here->acceptRead(read, there->snapshot(channel, sensor)); }
            });
            core->select(false, bench.devices.first().serial);
            QTRY_VERIFY(core->reading());
            usb->offerCore(true);
            shoot(window, QStringLiteral("core-longest"));
        }
        WorkspacePreview::setEnabledForTest(false);
    }

    // The meter is read only. No accessory source for it may name a call that
    // could send, and the interface it goes through takes no bytes.
    void nothingCanWriteToTheMeter()
    {
        static const QRegularExpression kSends(QStringLiteral(
            R"(\bFT_(?!CreateDeviceInfoList|GetDeviceInfoDetail|OpenEx|Close|GetDeviceInfo\b|SetTimeouts|SetBaudRate)"
            R"((?!SetDataCharacteristics|SetFlowControl|GetQueueStatus|Read\b)\w+)"
            R"(|ftdi_(write|transfer|eeprom|set_bitmode|setdtr|setrts)\w*)"
            R"(|libusb_(bulk|interrupt|control|submit)\w*|\bWriteFile\b)"));
        for (const char* name : {"WaveNodeUsb.cpp", "WaveNodeUsb.h"}) {
            QFile source(QStringLiteral(NEREUS_ACCESSORY_SOURCE_DIR "/") + QLatin1String(name));
            QVERIFY(source.open(QIODevice::ReadOnly));
            QString code = QString::fromUtf8(source.readAll());
            code.remove(QRegularExpression(QStringLiteral("//[^\n]*")));
            const auto match = kSends.match(code);
            QVERIFY2(!match.hasMatch(), qPrintable(match.captured()));
        }
    }
};
} // namespace NereusSDR

QTEST_MAIN(NereusSDR::WaveNodeUsbTest)
#include "tst_wavenode_usb.moc"
