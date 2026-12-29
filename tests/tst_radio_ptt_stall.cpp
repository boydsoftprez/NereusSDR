// no-port-check: NereusSDR-original test of the radio's PTT across a main
// thread that is held (JJ's decision, 2026-12-25): a tap in an ordinary short
// delay keys, and after a stall only the newest level counts. The levels come
// out of real Protocol 1 and Protocol 2 frames and go through the production
// wiring; no radio is involved. How long a level has waited is told by a clock
// the test sets, so a busy machine changes nothing.
#include <QtTest/QtTest>
#include <QSignalSpy>

#include <chrono>
#include <memory>
#include <thread>

#include "core/HpsdrModel.h"
#include "core/MoxController.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/TxChannel.h"
#include "fakes/QuietRadioConnection.h"
#include "core/ProgramStopWatch.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

// Under and over the wait past which old levels are not replayed (250 ms).
constexpr int kShortDelayMs = 60;
constexpr int kStallMs = 500;

// The clock of the waiting levels. It moves only in hold(). Read and set on
// the main thread, which also parses the frames here.
std::chrono::steady_clock::time_point g_now{std::chrono::hours(1)};
std::chrono::steady_clock::time_point testNow() { return g_now; }

// The main thread is held this long: no event of it runs, and the time passes.
void hold(int ms) { g_now += std::chrono::milliseconds(ms); }

struct Bench {
    explicit Bench(int protocolNumber) : protocol(protocolNumber)
    {
        p1.init();
        p2.init();
        QObject::connect(&p1, &RadioConnection::micPttFromRadio,
                         &link, &RadioConnection::micPttFromRadio);
        QObject::connect(&p2, &RadioConnection::micPttFromRadio,
                         &link, &RadioConnection::micPttFromRadio);
        model.setBoardForTest(HPSDRHW::HermesLite);
        RadioInfo info;
        info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:42");
        info.name = QStringLiteral("Bench");
        info.boardType = HPSDRHW::HermesLite;
        model.setLastRadioInfoForTest(info);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.addSlice(QStringLiteral("pan-0"));
        model.injectConnectionForTest(&link);
        model.wireRadioStatusForwardsForTest(&testNow);
        frame(false);
        QTest::qWait(20);
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }

    // One status frame from the radio. Nothing of the main thread's event
    // list runs here: until settle() the main thread is held.
    void frame(bool pressed)
    {
        if (protocol == 1) {
            QByteArray packet(1032, '\0');
            auto* p = reinterpret_cast<quint8*>(packet.data());
            p[0] = 0xEF; p[1] = 0xFE; p[2] = 0x01; p[3] = 0x06;
            for (int start : {8, 520}) {
                p[start] = p[start + 1] = p[start + 2] = 0x7F;
                p[start + 3] = pressed ? 0x01 : 0x00;
            }
            p1.parseEp6FrameForTest(packet);
        } else {
            QByteArray packet(60, '\0');
            auto* p = reinterpret_cast<quint8*>(packet.data());
            ++sequence;
            p[2] = quint8(sequence >> 8);
            p[3] = quint8(sequence);
            p[4] = pressed ? 0x01 : 0x00;
            p2.processHighPriorityStatusForTest(packet);
        }
    }
    static void settle() { QTest::qWait(150); }

    // Declared before the model, which holds the link.
    int protocol;
    quint32 sequence{0};
    P1RadioConnection p1;
    P2RadioConnection p2;
    Test::QuietRadioConnection link;
    RadioModel model;
};

int keyings(const QSignalSpy& modes, PttMode source = PttMode::Mic)
{
    int count = 0;
    for (const auto& change : modes) {
        if (change.at(0).value<PttMode>() == source) { ++count; }
    }
    return count;
}

// VOX, with the transmit worker's thread played by a thread of its own.
struct VoxBench : Bench {
    VoxBench() : Bench(2)
    {
        model.injectTxChannelForTest(&tx);
        model.wireVoxKeyingForTest(&testNow, [this] { return sound; });
        model.activeSlice()->setDspMode(DSPMode::USB);
        model.transmitModel().setVoxEnabled(true);
        Bench::settle();
    }
    ~VoxBench() { model.injectTxChannelForTest(nullptr); }
    void vox(bool active)
    {
        std::thread([this, active] { emit tx.voxActiveChanged(active); }).join();
    }

    TxChannel tx{/*channelId=*/1};
    bool sound{false};
};

void protocols()
{
    QTest::addColumn<int>("protocol");
    QTest::newRow("Protocol 1") << 1;
    QTest::newRow("Protocol 2") << 2;
}

} // namespace

class TestRadioPttStall : public QObject {
    Q_OBJECT

private slots:
    void aQuickTapInAShortDelayKeys_data()
    {
        QTest::addColumn<int>("protocol");
        QTest::addColumn<int>("realPauseMs");
        QTest::newRow("Protocol 1") << 1 << 0;
        QTest::newRow("Protocol 2") << 2 << 0;
        // The test machine itself pauses for longer than the limit.
        QTest::newRow("Protocol 1, busy machine") << 1 << kStallMs;
        QTest::newRow("Protocol 2, busy machine") << 2 << kStallMs;
    }
    void aQuickTapInAShortDelayKeys()
    {
        QFETCH(int, protocol);
        QFETCH(int, realPauseMs);
        Bench bench(protocol);
        QSignalSpy modes(bench.model.moxController(), &MoxController::pttModeChanged);
        bench.frame(true);
        bench.frame(false);
        hold(kShortDelayMs);
        QThread::msleep(realPauseMs);
        Bench::settle();
        QCOMPARE(keyings(modes), 1);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    void aTapInsideALongStallKeysNothing_data() { protocols(); }
    void aTapInsideALongStallKeysNothing()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        QSignalSpy modes(mox, &MoxController::pttModeChanged);
        QSignalSpy walks(mox, &MoxController::moxStateChanged);
        bench.frame(true);
        bench.frame(false);
        hold(kStallMs);
        // A second tap just before the stall ends is not replayed either.
        bench.frame(true);
        bench.frame(false);
        Bench::settle();
        QCOMPARE(modes.size(), 0);
        QCOMPARE(walks.size(), 0);
        QVERIFY(!bench.model.isTransmitting());

        // The next real press keys as ever.
        bench.frame(true);
        QTRY_VERIFY(bench.model.isTransmitting());
        QCOMPARE(keyings(modes), 1);
        bench.frame(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    // It still ends what a tap made now would end, here a PA gain calibration.
    void aTapInAStallEndsACalibration_data() { protocols(); }
    void aTapInAStallEndsACalibration()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        bench.frame(false);
        Bench::settle();
        int ended = 0;
        mox->setKeyIntercept([&ended]() { return ++ended == 1; });
        QSignalSpy walks(mox, &MoxController::moxStateChanged);
        bench.frame(true);
        bench.frame(false);
        hold(300);
        Bench::settle();
        QCOMPARE(ended, 1);
        QCOMPARE(walks.size(), 0);
        // A stall with no press in it ends nothing.
        bench.frame(false);
        hold(300);
        Bench::settle();
        QCOMPARE(ended, 1);
    }

    void aLongStallEndingPressedKeysOnce_data() { protocols(); }
    void aLongStallEndingPressedKeysOnce()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        QSignalSpy modes(mox, &MoxController::pttModeChanged);
        QSignalSpy walks(mox, &MoxController::moxStateChanged);
        for (bool pressed : {true, false, true, false, true}) { bench.frame(pressed); }
        hold(kStallMs);
        QTRY_VERIFY(bench.model.isTransmitting());
        Bench::settle();
        QCOMPARE(keyings(modes), 1);
        QCOMPARE(walks.size(), 1);
        QVERIFY(bench.model.isTransmitting());
        bench.frame(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    void aReleaseInAStallWhileTransmittingUnkeys_data() { protocols(); }
    void aReleaseInAStallWhileTransmittingUnkeys()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        bench.frame(true);
        QTRY_VERIFY(bench.model.isTransmitting());
        Bench::settle();
        QSignalSpy modes(mox, &MoxController::pttModeChanged);
        for (bool pressed : {false, true, false}) { bench.frame(pressed); }
        hold(kStallMs);
        // At once: with the first events after the stall.
        QCoreApplication::processEvents();
        QVERIFY(!mox->isMicPttHeld());
        QCOMPARE(mox->pttMode(), PttMode::None);
        QTRY_VERIFY(!bench.model.isTransmitting());
        Bench::settle();
        QCOMPARE(keyings(modes), 0);
        QVERIFY(!bench.model.isTransmitting());
    }

    void voxKeysAsEverAfterAShortDelay()
    {
        VoxBench bench;
        QSignalSpy modes(bench.model.moxController(), &MoxController::pttModeChanged);
        bench.vox(true);
        hold(kShortDelayMs);
        QTRY_VERIFY(bench.model.isTransmitting());
        QCOMPARE(keyings(modes, PttMode::Vox), 1);
        bench.vox(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    // Sound that came and went, or whose hang time is still running.
    void voxDoesNotKeyOnSoundFromAStall_data()
    {
        QTest::addColumn<bool>("hanging");
        QTest::newRow("over") << false;
        QTest::newRow("in the hang time") << true;
    }
    void voxDoesNotKeyOnSoundFromAStall()
    {
        QFETCH(bool, hanging);
        VoxBench bench;
        QSignalSpy modes(bench.model.moxController(), &MoxController::pttModeChanged);
        bench.vox(true);
        if (!hanging) { bench.vox(false); }
        hold(kStallMs);
        QTest::qWait(300);
        if (hanging) { bench.vox(false); }
        Bench::settle();
        bench.sound = true;     // no look for sound goes on after it ended
        QTest::qWait(200);
        QCOMPARE(keyings(modes, PttMode::Vox), 0);
        QVERIFY(!bench.model.isTransmitting());
        // A sound made now keys as ever.
        bench.vox(true);
        QTRY_VERIFY(bench.model.isTransmitting());
        bench.vox(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    // The whole program is stopped, so its threads read the radio's frames and
    // the microphone's sound late and stamp them with the time it went on.
    void aStopOfTheWholeProgram_data() { protocols(); }
    void aStopOfTheWholeProgram()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        ProgramStopWatch program(&testNow);
        program.becomeThePrograms();
        program.beat();
        const auto caughtUp = [&] { program.beat(); hold(200); program.beat(); hold(100); program.beat(); };
        QSignalSpy modes(bench.model.moxController(), &MoxController::pttModeChanged);
        // A press that is over.
        hold(kStallMs);
        for (bool pressed : {true, true, false}) { bench.frame(pressed); }
        Bench::settle();
        caughtUp();
        Bench::settle();
        QCOMPARE(modes.size(), 0);
        QVERIFY(!bench.model.isTransmitting());
        // One still held keys once the program has caught up.
        hold(kStallMs);
        bench.frame(true);
        Bench::settle();
        QCOMPARE(modes.size(), 0);
        caughtUp();
        QTRY_VERIFY(bench.model.isTransmitting());
        // A release from the next stop unkeys at once.
        hold(kStallMs);
        bench.frame(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    void voxAfterAStopOfTheWholeProgram()
    {
        VoxBench bench;
        ProgramStopWatch program(&testNow);
        program.becomeThePrograms();
        program.beat();
        const auto caughtUp = [&] { program.beat(); hold(200); program.beat(); hold(100); program.beat(); };
        QSignalSpy modes(bench.model.moxController(), &MoxController::pttModeChanged);
        hold(kStallMs);
        bench.sound = true;
        bench.vox(true);
        Bench::settle();
        QCOMPARE(modes.size(), 0);
        // The old sound ends.
        bench.sound = false;
        bench.vox(false);
        caughtUp();
        QTest::qWait(300);
        QCOMPARE(modes.size(), 0);
        // One that goes on keys.
        hold(kStallMs);
        bench.vox(true);
        bench.sound = true;
        caughtUp();
        QTRY_VERIFY(bench.model.isTransmitting());
        bench.vox(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    // A voice that goes on after the stall says nothing new, and keys.
    void voxKeysOnSoundThatIsThereAfterAStall()
    {
        VoxBench bench;
        bench.sound = true;
        bench.vox(true);
        hold(kStallMs);
        QCoreApplication::processEvents();
        QVERIFY(!bench.model.isTransmitting());
        QTRY_VERIFY(bench.model.isTransmitting());
        // Its end inside a later stall unkeys at once.
        bench.vox(false);
        hold(kStallMs);
        QTRY_VERIFY(!bench.model.isTransmitting());
        // With VOX off the look for sound ends.
        bench.vox(true);
        hold(kStallMs);
        QCoreApplication::processEvents();
        bench.model.transmitModel().setVoxEnabled(false);
        Bench::settle();
        QTest::qWait(100);
        QVERIFY(!bench.model.isTransmitting());
    }

    // The TX Audio Check's block and the old-press rule together.
    void theAudioCheckAndAStall_data() { protocols(); }
    void theAudioCheckAndAStall()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        QSignalSpy modes(mox, &MoxController::pttModeChanged);
        QSignalSpy refused(mox, &MoxController::moxRejected);
        QVERIFY(mox->setAudioCheckBlocked(true));
        bench.frame(true);
        Bench::settle();
        QCOMPARE(refused.size(), 1);
        bench.frame(false);
        Bench::settle();
        QCOMPARE(keyings(modes), 0);

        // A tap in a stall that the end of the check comes out of.
        bench.frame(true);
        bench.frame(false);
        hold(kStallMs);
        QVERIFY(mox->setAudioCheckBlocked(false));
        Bench::settle();
        QCOMPARE(keyings(modes), 0);
        QVERIFY(!bench.model.isTransmitting());

        // Pressed during the check and still held after a stall: keys once.
        QVERIFY(mox->setAudioCheckBlocked(true));
        bench.frame(true);
        Bench::settle();
        QCOMPARE(refused.size(), 2);
        QCOMPARE(keyings(modes), 0);
        QVERIFY(mox->setAudioCheckBlocked(false));
        for (int i = 0; i < 3; ++i) {
            bench.frame(true);   // the radio repeats its level
            hold(kStallMs);
            Bench::settle();
        }
        QTRY_VERIFY(bench.model.isTransmitting());
        QCOMPARE(keyings(modes), 1);
        bench.frame(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }

    void aReleaseAndNewPressInAStallStaysKeyed_data() { protocols(); }
    void aReleaseAndNewPressInAStallStaysKeyed()
    {
        QFETCH(int, protocol);
        Bench bench(protocol);
        MoxController* const mox = bench.model.moxController();
        bench.frame(true);
        QTRY_VERIFY(bench.model.isTransmitting());
        Bench::settle();
        QSignalSpy modes(mox, &MoxController::pttModeChanged);
        QSignalSpy walks(mox, &MoxController::moxStateChanged);
        bench.frame(false);
        bench.frame(true);
        hold(kStallMs);
        Bench::settle();
        QCOMPARE(modes.size(), 0);
        QCOMPARE(walks.size(), 0);
        QVERIFY(bench.model.isTransmitting());
        bench.frame(false);
        QTRY_VERIFY(!bench.model.isTransmitting());
    }
};

QTEST_MAIN(TestRadioPttStall)
#include "tst_radio_ptt_stall.moc"
