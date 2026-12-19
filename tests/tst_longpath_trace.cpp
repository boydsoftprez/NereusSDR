// no-port-check: NereusSDR-original. Offline capture integrity and bounds.
#include "gui/widgets/LongPathTrace.h"
#include <QBuffer>
#include <QTemporaryDir>
#include <QtTest>
#include <limits>

using namespace NereusSDR::LongPathTrace;

class LongPathTraceTest : public QObject {
    Q_OBJECT
private:
    static QByteArray encode(const QVector<Frame>& frames)
    {
        QBuffer data;
        data.open(QIODevice::WriteOnly);
        NereusSDR::LongPathTrace::write(data, frames);
        return data.data();
    }

    static QVector<Frame> decode(QByteArray data)
    {
        QBuffer device(&data);
        device.open(QIODevice::ReadOnly);
        return NereusSDR::LongPathTrace::read(device);
    }
private slots:
    void duplicateTimestampsAndGaps()
    {
        Frame f{0, 10000, -3000, -130, {-123.75f, -98.f}};
        QVector<Frame> source{f, f, f};
        source.last().us = 190001;
        source.last().bins[1] = -73.5f;
        const auto result = decode(encode(source));
        QCOMPARE(result.size(), 3);
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(result[i].us, source[i].us);
            QCOMPARE(result[i].span, source[i].span);
            QCOMPARE(result[i].low, source[i].low);
            QCOMPARE(result[i].high, source[i].high);
            QCOMPARE(result[i].bins, source[i].bins);
        }
    }

    void queueStagesPreserveBatchesAndRejectImpossibleWaits()
    {
        const Frame first{0, 20027, -3000, -130, {-103.f, -80.f}, 50000, -5000};
        Frame next{33000, 20027, -3000, -130, {-120.f, -74.f}, 50000, 120000};
        const auto frames = decode(encode({first, next}));
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames.first().dueUs, first.dueUs);
        QCOMPARE(frames.last().ownerUs, first.ownerUs);
        QCOMPARE(frames.last().us, next.us);
        QCOMPARE(frames.last().dueUs, next.dueUs);
        next.ownerUs = 40000;
        QVERIFY(decode(encode({first, next})).isEmpty());
        next.us = 70000;
        next.ownerUs = 60000;
        QVERIFY(decode(encode({first, next})).isEmpty());
        next.ownerUs = 70000;
        next.dueUs = std::numeric_limits<qint64>::max();
        QVERIFY(decode(encode({first, next})).isEmpty());
    }

    void invalidFiles()
    {
        Frame f{0, 10000, -3000, -130, {-120.f, -98.f}};
        const auto valid = encode({f, f});
        for (int i = 0; i < valid.size(); ++i) {
            QVERIFY(decode(valid.left(i)).isEmpty());
        }
        QVERIFY(decode(valid + "x").isEmpty());
        QVERIFY(decode(encode(QVector<Frame>(kMaxFrames + 1, f))).isEmpty());
        Frame bad = f;
        bad.us = 3;
        QVERIFY(decode(encode({f, bad, f})).isEmpty());
        bad.us = kMaxTimeUs + 1;
        QVERIFY(decode(encode({f, bad})).isEmpty());
        bad = f;
        bad.bins[1] = qQNaN();
        QVERIFY(decode(encode({f, bad})).isEmpty());
        bad.bins.fill(0, kMaxBins + 1);
        QVERIFY(decode(encode({f, bad})).isEmpty());
    }

    void boundedOnceAndNoOverwrite()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath("frames.lpt"));
        for (int pass = 0; pass < 2; ++pass) {
            Recorder capture(file.fileName());
            for (int i = 0; i < kMaxFrames; ++i) {
                QVERIFY(capture.active());
                QCOMPARE(capture.append(10000, -3000, -130, {-100.f, float(pass)}),
                         pass == 0 || i < kMaxFrames - 1);
            }
            QVERIFY(!capture.active());
        }
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto frames = NereusSDR::LongPathTrace::read(file);
        QCOMPARE(frames.size(), kMaxFrames);
        QCOMPARE(frames.last().bins.last(), 0.f);
    }
};

QTEST_GUILESS_MAIN(LongPathTraceTest)
#include "tst_longpath_trace.moc"
