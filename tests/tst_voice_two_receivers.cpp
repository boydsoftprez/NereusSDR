// no-port-check: NereusSDR-original unit-test file.
// =================================================================
// tests/tst_voice_two_receivers.cpp  (NereusSDR)
// =================================================================
//
// R-DV-02: receivers of NORA V2, PACE V1 and MONDRIAN on threads of their
// own, at the same time, each report the callsign of their own over and no
// other. The work is in voice/two_receivers.cpp, which has no Qt.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - Written by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include "core/ModelPaths.h"
#include "voice/two_receivers.h"

using namespace NereusSDR;
using voicetest::Library;

class TestVoiceTwoReceivers : public QObject {
    Q_OBJECT

private slots:
    void eachHearsOnlyItsOwnOver_data()
    {
        QTest::addColumn<QList<int>>("libraries");
        QTest::newRow("two of MONDRIAN") << QList<int>{int(Library::Mondrian), int(Library::Mondrian)};
        QTest::newRow("two of NORA V2") << QList<int>{int(Library::Nora), int(Library::Nora)};
        QTest::newRow("two of PACE V1") << QList<int>{int(Library::Pace), int(Library::Pace)};
        QTest::newRow("one of each") << QList<int>{int(Library::Nora), int(Library::Pace),
                                                   int(Library::Mondrian)};
    }

    void eachHearsOnlyItsOwnOver()
    {
        QFETCH(QList<int>, libraries);
        const voicetest::Files files{
            ModelPaths::fopenPath(ModelPaths::nora2Bin()).toStdString(),
            ModelPaths::fopenPath(ModelPaths::paceBin()).toStdString(),
            ModelPaths::fopenPath(ModelPaths::mondrianBin()).toStdString(),
            ModelPaths::fopenPath(QStringLiteral(NEREUS_VOICE_TEST_DATA "/pace/speech.wav")).toStdString()};
        const std::vector<std::string> callsigns{"W1AW", "K1JT", "N4IP"};
        std::vector<voicetest::Receiver> receivers;
        for (qsizetype i = 0; i < libraries.size(); ++i) {
            receivers.push_back({Library(libraries[i]), callsigns[size_t(i)]});
        }
        const std::string wrong = voicetest::receiveTogether(files, receivers);
        QVERIFY2(wrong.empty(), wrong.c_str());
    }
};

QTEST_GUILESS_MAIN(TestVoiceTwoReceivers)
#include "tst_voice_two_receivers.moc"
