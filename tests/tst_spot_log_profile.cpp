// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test.
//
// NereusSDR - the spot sources' logs and the profile
//
// A program run with a profile keeps its logs in the profile. Without one they
// stay where they have always been.

#include "core/AppSettings.h"
#include "core/DxClusterClient.h"
#include "core/FreeDVReporterClient.h"
#include "core/PotaClient.h"
#include "core/SpotCollectorClient.h"
#include "core/WsjtxClient.h"

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>

using namespace NereusSDR;

class TestSpotLogProfile : public QObject {
    Q_OBJECT
private:
    static QStringList paths()
    {
        return {DxClusterClient().logFilePath(), FreeDVReporterClient().logFilePath(), PotaClient().logFilePath(),
                SpotCollectorClient().logFilePath(), WsjtxClient().logFilePath()};
    }
private slots:
    void cleanup() { AppSettings::setProfileOverride({}); }

    void withoutAProfileTheyStayWhereTheyWere()
    {
        const QString usual = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QCOMPARE(paths(), (QStringList{usual + "/dxcluster.log", usual + "/freedv.log", usual + "/pota.log",
                                       usual + "/spotcollector.log", usual + "/wsjtx.log"}));
        // And a test's are not the operator's.
        QStandardPaths::setTestModeEnabled(false);
        const QString operators = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(usual != operators && !usual.startsWith(operators + u'/'));
    }

    void aProfileHasItsOwn()
    {
        AppSettings::setProfileOverride("spot-log-test");
        const QString own = AppSettings::resolveConfigDir("spot-log-test");
        QCOMPARE(paths(), (QStringList{own + "/dxcluster.log", own + "/freedv.log", own + "/pota.log",
                                       own + "/spotcollector.log", own + "/wsjtx.log"}));
    }

    // The log is emptied at each connection: another profile's is left alone.
    void connectingWithAProfileKeepsTheOtherLog()
    {
        const QString shared = DxClusterClient().logFilePath();
        QVERIFY(QDir().mkpath(QFileInfo(shared).absolutePath()));
        QFile before(shared);
        QVERIFY(before.open(QIODevice::WriteOnly | QIODevice::Truncate));
        before.write("the operator's spots");
        before.close();
        AppSettings::setProfileOverride("spot-log-test");
        const QString own = AppSettings::resolveConfigDir("spot-log-test");
        const auto tidy = qScopeGuard([&] {
            QFile::remove(shared);
            QDir(own).removeRecursively();
        });
        QTcpServer cluster;
        QVERIFY(cluster.listen(QHostAddress::LocalHost));
        DxClusterClient client;
        QSignalSpy connected(&client, &DxClusterClient::connected);
        client.connectToCluster("127.0.0.1", cluster.serverPort(), "TE5T");
        QTRY_COMPARE(connected.count(), 1);
        QVERIFY(QFile::exists(own + "/dxcluster.log"));
        QVERIFY(before.open(QIODevice::ReadOnly));
        QCOMPARE(before.readAll(), QByteArray("the operator's spots"));
    }
};

QTEST_MAIN(TestSpotLogProfile)
#include "tst_spot_log_profile.moc"
