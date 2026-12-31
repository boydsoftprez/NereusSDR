// tests/tst_mondrian_model_choice.cpp  (NereusSDR)
//
// R-DV-17: the Core times the full MONDRIAN receiver once and picks the full
// or the small model. A stand-in receiver moves a counted clock; the last case
// is the real receiver on this computer.

#include <QtTest>

#include "core/AppSettings.h"
#include "core/ModelPaths.h"
#include "core/settings/SettingsScope.h"
#include "core/voice/MondrianModelChoice.h"
#include "core/voice/VoiceCodec.h"

#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>

#include <atomic>

using namespace NereusSDR;
using Model = MondrianModelChoice::Model;

namespace {

const QString kModelKey = QStringLiteral("MondrianModel");
const QString kVersionKey = QStringLiteral("MondrianModelVersion");

constexpr int kStepsInClip = 25;  // 3 s in steps of 120 ms

// A computer whose receiver takes a set time for each step.
struct Computer {
    QString full{QStringLiteral("full.bin")};
    QString lite{QStringLiteral("lite.bin")};
    bool opens{true};
    bool hasClock{true};
    bool speaks{true};
    int stepMs{0};
    QSemaphore* hold{nullptr};  // each step takes one

    std::atomic<int> opened{0};
    std::atomic<int> steps{0};
    std::atomic<qint64> clockMs{0};
    std::atomic<QThread*> thread{nullptr};

    MondrianModelChoice::Sources sources();
};

class StandInCodec final : public VoiceCodec {
public:
    explicit StandInCodec(Computer& computer) : m_computer(computer) {}
    bool setTxId(const QString&, const QString&) override { return true; }
    void resetTx() override {}
    void encode(const float*, int, std::vector<float>&) override {}
    void encodeEnd(std::vector<float>&) override {}
    void resetRx() override {}
    void decode(const float*, int n, std::vector<float>& speech16k) override
    {
        if (m_computer.hold != nullptr) {
            m_computer.hold->acquire();
        }
        // The warm-up pass is slow, and must not count.
        const bool warmUp = m_computer.steps++ < kStepsInClip;
        m_computer.clockMs += warmUp ? 1000 : m_computer.stepMs;
        speech16k.assign(m_computer.speaks ? size_t(2 * n) : 0, 0.0f);
    }
    VoiceStatus status() const override { return {}; }

private:
    Computer& m_computer;
};

MondrianModelChoice::Sources Computer::sources()
{
    return {[this] { return full; }, [this] { return lite; },
            [this](const QString& path) -> std::unique_ptr<VoiceCodec> {
                ++opened;
                thread = QThread::currentThread();
                if (!opens || path != full) {
                    return nullptr;
                }
                return std::make_unique<StandInCodec>(*this);
            },
            [this]() -> std::optional<double> {
                if (!hasClock) {
                    return std::nullopt;
                }
                return double(clockMs.load()) / 1000.0;
            }};
}

std::optional<Model> ask(MondrianModelChoice& choice)
{
    std::optional<Model> answer;
    choice.request([&answer](Model model) { answer = model; });
    (void)QTest::qWaitFor([&answer] { return answer.has_value(); }, 60000);
    return answer;
}

}  // namespace

class TstMondrianModelChoice : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppSettings> m_settings;

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_settings = std::make_unique<AppSettings>(m_dir->filePath(QStringLiteral("core.settings")));
    }
    void cleanup()
    {
        m_settings.reset();
        m_dir.reset();
    }

    void halfACoreIsTheLimit()
    {
        QCOMPARE(MondrianModelChoice::decide(0.50), Model::Full);
        QCOMPARE(MondrianModelChoice::decide(0.501), Model::Lite);
    }

    void theMeasuredShareDecidesAndIsSaved_data()
    {
        QTest::addColumn<int>("stepMs");  // for 120 ms of speech
        QTest::addColumn<Model>("model");
        QTest::addColumn<QString>("saved");
        QTest::addColumn<int>("passes");  // the warm-up included
        QTest::newRow("half") << 60 << Model::Full << QStringLiteral("Full") << 2;
        QTest::newRow("more than half") << 61 << Model::Lite << QStringLiteral("Lite") << 2;
        // 150 ms a pass is too close to Windows' step, so four are timed.
        QTest::newRow("a fast computer") << 6 << Model::Full << QStringLiteral("Full") << 5;
    }
    void theMeasuredShareDecidesAndIsSaved()
    {
        QFETCH(int, stepMs);
        QFETCH(Model, model);
        QFETCH(QString, saved);
        QFETCH(int, passes);
        Computer computer;
        computer.stepMs = stepMs;
        {
            MondrianModelChoice choice(*m_settings, computer.sources());
            QVERIFY(!choice.known());
            QCOMPARE(ask(choice), std::optional(model));
            QCOMPARE(choice.known(), std::optional(model));
        }
        QCOMPARE(computer.steps.load(), passes * kStepsInClip);
        QCOMPARE(m_settings->value(kModelKey).toString(), saved);
        QCOMPARE(m_settings->value(kVersionKey).toString(), QStringLiteral(NEREUSSDR_VERSION));

        // The next start of the Core does not measure again.
        MondrianModelChoice next(*m_settings, computer.sources());
        QCOMPARE(next.known(), std::optional(model));
        QCOMPARE(ask(next), std::optional(model));
        QCOMPARE(computer.opened.load(), 1);
    }

    void twoRequestsGetOneMeasurementInTheBackground()
    {
        QSemaphore hold;
        Computer computer;
        computer.stepMs = 40;
        computer.hold = &hold;
        MondrianModelChoice choice(*m_settings, computer.sources());
        std::vector<Model> answers;
        QThread* answeredOn = nullptr;
        for (int i = 0; i < 2; ++i) {
            choice.request([&](Model model) {
                answers.push_back(model);
                answeredOn = QThread::currentThread();
            });
        }
        // The receiver cannot take a step yet, and both calls are back.
        QVERIFY(answers.empty());
        QVERIFY(!choice.known());
        hold.release(10 * kStepsInClip);
        QTRY_COMPARE(answers.size(), size_t(2));
        QCOMPARE(answers, (std::vector<Model>{Model::Full, Model::Full}));
        QCOMPARE(answeredOn, QThread::currentThread());
        QCOMPARE(computer.opened.load(), 1);
        QVERIFY(computer.thread.load() != QThread::currentThread());
    }

    void anUpdateMeasuresAgain()
    {
        m_settings->setValue(kModelKey, QStringLiteral("Lite"));
        m_settings->setValue(kVersionKey, QStringLiteral("2026.1.0"));
        Computer computer;
        computer.stepMs = 40;
        MondrianModelChoice choice(*m_settings, computer.sources());
        QVERIFY(!choice.known());
        QCOMPARE(ask(choice), std::optional(Model::Full));
        QCOMPARE(m_settings->value(kModelKey).toString(), QStringLiteral("Full"));
        QCOMPARE(m_settings->value(kVersionKey).toString(), QStringLiteral(NEREUSSDR_VERSION));
    }

    void aMissingFileLeavesTheOther_data()
    {
        QTest::addColumn<QString>("full");
        QTest::addColumn<QString>("lite");
        QTest::addColumn<Model>("model");
        const QString there = QStringLiteral("there.bin");
        QTest::newRow("no full") << QString() << there << Model::Lite;
        QTest::newRow("no small") << there << QString() << Model::Full;
        QTest::newRow("neither") << QString() << QString() << Model::Full;
    }
    void aMissingFileLeavesTheOther()
    {
        QFETCH(QString, full);
        QFETCH(QString, lite);
        QFETCH(Model, model);
        // Whatever was saved when both were there.
        const QString other = model == Model::Full ? QStringLiteral("Lite") : QStringLiteral("Full");
        m_settings->setValue(kModelKey, other);
        m_settings->setValue(kVersionKey, QStringLiteral(NEREUSSDR_VERSION));
        Computer computer;
        computer.full = full;
        computer.lite = lite;
        MondrianModelChoice choice(*m_settings, computer.sources());
        QCOMPARE(choice.known(), std::optional(model));
        QCOMPARE(ask(choice), std::optional(model));
        QCOMPARE(computer.opened.load(), 0);
        QCOMPARE(m_settings->value(kModelKey).toString(), other);
    }

    void withoutAMeasurementNothingIsSaved_data()
    {
        QTest::addColumn<bool>("opens");
        QTest::addColumn<bool>("hasClock");
        QTest::addColumn<bool>("speaks");
        QTest::addColumn<Model>("model");
        QTest::addColumn<QString>("warning");
        const QString untimed = QStringLiteral(
            "The full MONDRIAN receiver could not be timed; using the full model for now");
        QTest::newRow("no clock") << true << false << true << Model::Full << untimed;
        QTest::newRow("no speech") << true << true << false << Model::Full << untimed;
        QTest::newRow("damaged") << false << true << true << Model::Lite
                                 << QStringLiteral(
                                        "The full MONDRIAN model does not open; using the small one");
    }
    void withoutAMeasurementNothingIsSaved()
    {
        QFETCH(bool, opens);
        QFETCH(bool, hasClock);
        QFETCH(bool, speaks);
        QFETCH(Model, model);
        QFETCH(QString, warning);
        Computer computer;
        computer.opens = opens;
        computer.hasClock = hasClock;
        computer.speaks = speaks;
        computer.stepMs = 100;
        MondrianModelChoice choice(*m_settings, computer.sources());
        QTest::ignoreMessage(QtWarningMsg, qPrintable(warning));
        QCOMPARE(ask(choice), std::optional(model));
        QVERIFY(!m_settings->contains(kModelKey));
        QVERIFY(!m_settings->contains(kVersionKey));
        // Good until the program ends.
        QCOMPARE(choice.known(), std::optional(model));
    }

    void closingGivesTheMeasurementUp()
    {
        QSemaphore hold;
        Computer computer;
        computer.stepMs = 40;
        computer.hold = &hold;
        bool answered = false;
        auto choice = std::make_unique<MondrianModelChoice>(*m_settings, computer.sources());
        choice->request([&answered](Model) { answered = true; });
        QTRY_COMPARE(computer.opened.load(), 1);
        hold.release(10 * kStepsInClip);
        choice.reset();
        QCoreApplication::processEvents();
        QVERIFY(!answered);
        QVERIFY(!m_settings->contains(kModelKey));
    }

    void anotherComputerCannotSetIt()
    {
        for (const QString& key : {kModelKey, kVersionKey}) {
            QCOMPARE(classifySettingsKey(key), SettingsScope::Station);
            QVERIFY(isModelOwnedDspSettingsKey(key));
        }
    }

    // Whichever model this computer gets, the clip must be one the real
    // receiver follows, or no answer would be saved. The share is logged.
    void theRealReceiverIsTimed()
    {
        QVERIFY(!ModelPaths::mondrianBin().isEmpty());
        QVERIFY(!ModelPaths::mondrianLiteBin().isEmpty());
        MondrianModelChoice choice(*m_settings);
        const std::optional<Model> model = ask(choice);
        QVERIFY(model);
        QCOMPARE(m_settings->value(kModelKey).toString(),
                 *model == Model::Full ? QStringLiteral("Full") : QStringLiteral("Lite"));
    }
};

QTEST_GUILESS_MAIN(TstMondrianModelChoice)
#include "tst_mondrian_model_choice.moc"
