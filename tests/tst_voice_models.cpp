// no-port-check: NereusSDR-original unit-test file.
// =================================================================
// tests/tst_voice_models.cpp  (NereusSDR)
// =================================================================
//
// R-DV-02: the model files of NORA V2, PACE V1 and MONDRIAN are the author's
// byte for byte, in the source tree and where the running app finds them, and
// each library opens its own, also from a folder with a non-ASCII name.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - Written by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include <QCryptographicHash>
#include <QTemporaryDir>

#include "core/ModelPaths.h"

#include "mondrian.h"
#include "nora2.h"
#include "pace.h"

using namespace NereusSDR;

namespace {

struct Model {
    const char* name;
    QString (*find)();
    const char* source; // under third_party/
    const char* sha256; // docs/architecture/2026-12-30-digital-voice-modes-design.md, 6.1
    bool (*opens)(const char* path);
};

template<auto Open, auto Close>
bool opens(const char* path)
{
    auto* modem = Open(path);
    if (!modem) {
        return false;
    }
    Close(modem);
    return true;
}

const Model kModels[] = {
    {"nora2.bin", &ModelPaths::nora2Bin, "nora/models/nora2.bin",
     "f0582a627f22b99bd21629b6e9443be68f3c33dcb920acb25cd5d50af082ffe6",
     &opens<nora2_open, nora2_close>},
    {"pace.bin", &ModelPaths::paceBin, "pace/models/pace.bin",
     "e0d55215878d84804e43a9c984a0eeec13f6f1acd302c83b6b6980dfecbfdbae",
     &opens<pace_open, pace_close>},
    {"mondrian.bin", &ModelPaths::mondrianBin, "mondrian/models/mondrian.bin",
     "0ed4159a40a8af90926457c9a92584faaeaee7702bd1ce63cf22bf018a75a9aa",
     &opens<mondrian_open, mondrian_close>},
    {"mondrian_lite.bin", &ModelPaths::mondrianLiteBin, "mondrian/models/mondrian_lite.bin",
     "95e4e54751f27fcf18aa503e65290fa2214d3f05c44efb21058c925de6a4fefc",
     &opens<mondrian_open, mondrian_close>},
};

QByteArray sha256Of(const QString& path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file)) {
        return {};
    }
    return hash.result().toHex();
}

} // namespace

class TestVoiceModels : public QObject {
    Q_OBJECT

private slots:
    void theFilesAreTheAuthors_data() { rows(); }
    void theFilesAreTheAuthors()
    {
        QFETCH(int, index);
        const Model& model = kModels[index];
        QCOMPARE(sha256Of(QStringLiteral(NEREUS_THIRD_PARTY_DIR "/") + QLatin1String(model.source)),
                 QByteArray(model.sha256));
        const QString found = model.find();
        QVERIFY2(!found.isEmpty(), "the app does not find the model");
        QCOMPARE(sha256Of(found), QByteArray(model.sha256));
    }

    void theLibraryOpensIt_data() { rows(); }
    void theLibraryOpensIt()
    {
        QFETCH(int, index);
        const Model& model = kModels[index];
        QVERIFY(model.opens(ModelPaths::fopenPath(model.find()).constData()));
    }

    void opensFromANonAsciiFolder_data() { rows(); }
    void opensFromANonAsciiFolder()
    {
        QFETCH(int, index);
        const Model& model = kModels[index];
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        // Japanese and Cyrillic together: no single Windows code page has both.
        const QString folder = temp.filePath(
            QStringLiteral("NereusSDR \u65E5\u672C\u8A9E \u043C\u043E\u0434\u0435\u043B\u044C"));
        QVERIFY(QDir().mkpath(folder));
        const QString copy = folder + QLatin1Char('/') + QLatin1String(model.name);
        QVERIFY(QFile::copy(model.find(), copy));
        const QByteArray path = ModelPaths::fopenPath(copy);
#ifdef Q_OS_WIN
        if (!QFile::exists(QString::fromLocal8Bit(path))) {
            QSKIP("this drive keeps no short (8.3) names");
        }
#endif
        QVERIFY2(model.opens(path.constData()), path.constData());
    }

private:
    static void rows()
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < int(std::size(kModels)); ++i) {
            QTest::newRow(kModels[i].name) << i;
        }
    }
};

QTEST_GUILESS_MAIN(TestVoiceModels)
#include "tst_voice_models.moc"
