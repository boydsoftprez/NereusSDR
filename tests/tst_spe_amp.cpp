// =================================================================
// tests/tst_spe_amp.cpp  (NereusSDR-native)
// =================================================================
// SPE Expert 1.5K-FA: frame parsing, serial behaviour and the panel, against
// a fake port. No amplifier needed.
//
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest>

#include "core/accessories/SpeAmpConnection.h"
#include "gui/applets/SpeApplet.h"
#include "gui/applets/SpeLcdWidget.h"
#include "models/RadioModel.h"

#include <QPushButton>

using namespace NereusSDR;

namespace {

struct Log {
    QList<QByteArray> writes;
    QList<QPair<bool, bool>> lines; // dtr, rts
    QByteArray incoming;
    bool closed = false;
};

class FakeDevice : public SpeSerialDevice {
public:
    explicit FakeDevice(Log* log) : m_log(log) {}
    bool open(const QString&, int, QString&) override { return true; }
    void close() override { m_log->closed = true; }
    bool write(const QByteArray& b) override { m_log->writes << b; return true; }
    QByteArray read() override { return std::exchange(m_log->incoming, {}); }
    void drain() override {}
    bool setLines(bool dtr, bool rts) override { m_log->lines << qMakePair(dtr, rts); return true; }

private:
    Log* m_log;
};

// A display frame as the amplifier sends it.
QByteArray makeFrame(uint8_t leds, const QString& firstLine)
{
    QByteArray body;
    body.append(char(1));
    body.append(char(leds));
    QByteArray data(Spe::kDataBytes, 0);
    for (int i = 0; i < firstLine.size(); ++i) {
        data[i] = char(firstLine.at(i).toLatin1() - 32);
    }
    body.append(data);
    const int length = body.size(); // the type byte, lamps and data
    unsigned sum = 0;
    for (char c : body) { sum += static_cast<uint8_t>(c); }
    QByteArray out("\xAA\xAA\xAA", 3);
    out.append(char(length & 0xFF)).append(char(length >> 8));
    out.append(char(~length & 0xFF)).append(char((~length >> 8) & 0xFF));
    out.append(body);
    out.append(char(sum & 0xFF)).append(char((sum >> 8) & 0xFF));
    return out;
}

QByteArray code(Spe::Key key) { return Spe::command(key); }

} // namespace

class TestSpeAmp : public QObject {
    Q_OBJECT
private slots:
    void commandBytes()
    {
        QCOMPARE(Spe::command(Spe::Key::Operate), QByteArray("\x55\x55\x55\x01\x0D\x0D", 6));
        QCOMPARE(Spe::command(Spe::Key::RemoteOn), QByteArray("\x55\x55\x55\x01\x80\x80", 6));
    }

    void parsesFrameSplitAfterNoise()
    {
        const QByteArray bytes = QByteArray("junk\xAA") + makeFrame(0xFE, "HELLO");
        Spe::Parser parser;
        Spe::Frame frame;
        parser.feed(bytes.left(100));
        QVERIFY(!parser.next(frame));
        parser.feed(bytes.mid(100));
        QVERIFY(parser.next(frame));
        QVERIFY(frame.ledOn(Spe::kLedOn));
        QVERIFY(!frame.ledOn(Spe::kLedTransmit));
        QCOMPARE(SpeLcdWidget::character(Spe::cellAt(frame, 0, 0).glyph), QChar('H'));
        QVERIFY(!parser.next(frame));
    }

    void rejectsBadChecksum()
    {
        QByteArray bytes = makeFrame(0xFF, "X");
        bytes[20] = bytes[20] + 1;
        Spe::Parser parser;
        Spe::Frame frame;
        parser.feed(bytes);
        QVERIFY(!parser.next(frame));
        parser.feed(makeFrame(0xFF, "Y"));
        QVERIFY(parser.next(frame));
    }

    void pollsShowsAndDisconnects()
    {
        Log log;
        auto device = std::make_unique<FakeDevice>(&log);
        FakeDevice* raw = device.get();
        SpeAmpConnection amp(std::move(device));
        QVERIFY(amp.open("fake", SpeAmpConnection::Link::Usb, 115200));
        QCOMPARE(log.lines.last(), qMakePair(true, false)); // USB idle
        QTRY_VERIFY(log.writes.contains(code(Spe::Key::RemoteOn)));
        log.incoming = makeFrame(0xFE, "READY");
        emit raw->readyRead();
        QVERIFY(amp.hasDisplay());
        amp.close();
        QCOMPARE(log.writes.last(), code(Spe::Key::RemoteOff));
        QVERIFY(log.closed);
        QVERIFY(!amp.hasDisplay());
    }

    void powerPulsePerCableType()
    {
        for (auto link : {SpeAmpConnection::Link::Usb, SpeAmpConnection::Link::Rs232}) {
            const bool usb = link == SpeAmpConnection::Link::Usb;
            Log log;
            SpeAmpConnection amp(std::make_unique<FakeDevice>(&log));
            QVERIFY(amp.open("fake", link, 115200));
            amp.powerOn();
            QCOMPARE(log.lines.last(), qMakePair(!usb, usb));
            QTRY_COMPARE_WITH_TIMEOUT(log.lines.last(), qMakePair(usb, false), 4000);
        }
    }

    void keysAndCombinations()
    {
        RadioModel model;
        Log log;
        auto* amp = new SpeAmpConnection(std::make_unique<FakeDevice>(&log));
        SpeApplet applet(&model, nullptr, amp);
        using B = SpeApplet::Button;
        QVERIFY(!applet.buttonForTesting(B::Operate)->isEnabled());
        QVERIFY(amp->open("fake", SpeAmpConnection::Link::Usb, 115200));
        QVERIFY(applet.buttonForTesting(B::Operate)->isEnabled());

        applet.pressForTesting(B::Operate);
        QCOMPARE(log.writes.last(), code(Spe::Key::Operate));
        applet.latchForTesting(B::Display);
        applet.pressForTesting(B::Input);
        QCOMPARE(log.writes.last(), code(Spe::Key::InputWithDisplay));
        applet.pressForTesting(B::Input); // the latch was used up
        QCOMPARE(log.writes.last(), code(Spe::Key::Input));
        applet.latchForTesting(B::Power);
        applet.pressForTesting(B::LUp);
        applet.pressForTesting(B::CDown); // POWER stays held
        QCOMPARE(log.writes.last(), code(Spe::Key::CDownWithPower));

        amp->close();
        QVERIFY(!applet.buttonForTesting(B::Operate)->isEnabled());
    }

    void switchingWaitsWhileOnAir()
    {
        RadioModel model;
        model.transmitModel().setMox(true);
        Log log;
        auto* amp = new SpeAmpConnection(std::make_unique<FakeDevice>(&log));
        SpeApplet applet(&model, nullptr, amp);
        QVERIFY(amp->open("fake", SpeAmpConnection::Link::Usb, 115200));
        using B = SpeApplet::Button;
        for (B b : {B::Input, B::Antenna, B::BandUp, B::BandDown, B::Operate}) {
            const int before = log.writes.size();
            applet.pressForTesting(b);
            QCOMPARE(log.writes.size(), before);
        }
        applet.pressForTesting(B::Tune); // not a switching key
        QCOMPARE(log.writes.last(), code(Spe::Key::Tune));
    }
};

QTEST_MAIN(TestSpeAmp)
#include "tst_spe_amp.moc"
