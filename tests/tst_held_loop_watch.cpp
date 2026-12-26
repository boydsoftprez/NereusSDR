// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of HeldLoopWatch under Qt's real
// event dispatchers: whichever handler blocks the loop, a press that waited
// meanwhile is an old one.
#include <QtTest/QtTest>

#include <QNetworkDatagram>
#include <QThread>
#include <QTimer>
#include <QUdpSocket>

#include <atomic>
#include <functional>

#include "core/HeldLoopWatch.h"

using namespace NereusSDR;

namespace {

constexpr int kHoldMs = 400;   // over EventBacklog.h's kOldPressLimit

std::chrono::steady_clock::time_point g_now{std::chrono::hours(1)};
std::chrono::steady_clock::time_point testNow() { return g_now; }

// Sets variables for one test and puts them back.
class Environment {
public:
    void set(const char* name, const QByteArray& value)
    {
        m_before.append({name, qEnvironmentVariableIsSet(name), qgetenv(name)});
        qputenv(name, value);
    }
    ~Environment()
    {
        for (const Variable& variable : m_before) {
            if (variable.wasSet) {
                qputenv(variable.name, variable.value);
            } else {
                qunsetenv(variable.name);
            }
        }
    }

private:
    struct Variable {
        const char* name;
        bool wasSet;
        QByteArray value;
    };
    QList<Variable> m_before;
};

} // namespace

class TestHeldLoopWatch : public QObject {
    Q_OBJECT
private slots:
    void aBlockingHandlerIsAHoldUp_data()
    {
        QTest::addColumn<QString>("dispatcher");
        QTest::addColumn<QString>("handler");
        QStringList dispatchers{QStringLiteral("usual")};
#if defined(Q_OS_LINUX)
        dispatchers << QStringLiteral("QEventDispatcherUNIX");      // the usual one is GLib
#elif defined(Q_OS_MACOS)
        dispatchers << QStringLiteral("QEventDispatcherCoreFoundation");  // the usual one is Unix
#endif
        for (const QString& dispatcher : std::as_const(dispatchers)) {
            for (const char* const handler : {"timer", "socket", "posted call"}) {
                QTest::addRow("%s, %s", qPrintable(dispatcher), handler)
                    << dispatcher << QString::fromLatin1(handler);
            }
        }
    }
    void aBlockingHandlerIsAHoldUp()
    {
        QFETCH(QString, dispatcher);
        QFETCH(QString, handler);
        Environment environment;
        // Read where a thread makes its dispatcher (qthread_unix.cpp).
        if (dispatcher == QLatin1String("QEventDispatcherUNIX")) {
            environment.set("QT_NO_GLIB", "1");
        } else if (dispatcher == QLatin1String("QEventDispatcherCoreFoundation")) {
            environment.set("QT_EVENT_DISPATCHER_CORE_FOUNDATION", "1");
        }

        QThread thread;
        QObject inThread;
        inThread.moveToThread(&thread);
        thread.start();
        const auto stop = qScopeGuard([&thread] { thread.quit(); thread.wait(); });
        const auto call = [&inThread](const std::function<void()>& what) {
            QMetaObject::invokeMethod(&inThread, what, Qt::BlockingQueuedConnection);
        };

        std::unique_ptr<HeldLoopWatch> watch;
        std::unique_ptr<QUdpSocket> socket;
        QString className;
        std::atomic_bool blocked{false};
        const auto block = [&blocked] {
            blocked = true;
            QThread::msleep(kHoldMs);
        };
        call([&] {
            className = QString::fromLatin1(QAbstractEventDispatcher::instance()->metaObject()->className());
            watch = std::make_unique<HeldLoopWatch>();
            watch->start();
            socket = std::make_unique<QUdpSocket>();
            socket->bind(QHostAddress::LocalHost, 0);
        });
        const auto gone = qScopeGuard([&] { call([&] { watch.reset(); socket.reset(); }); });
        qInfo() << "dispatcher" << className;
        if (dispatcher != QLatin1String("usual")) {
            QCOMPARE(className, dispatcher);
        }
        const auto pressMayBeOld = [&] {
            bool old = false;
            call([&] { old = watch->pressMayBeOld(); });
            return old;
        };
        QTest::qWait(150);
        QTRY_VERIFY(!pressMayBeOld());

        if (handler == QLatin1String("timer")) {
            call([&] { QTimer::singleShot(20, &inThread, block); });
        } else if (handler == QLatin1String("socket")) {
            quint16 port = 0;
            call([&] {
                port = socket->localPort();
                connect(socket.get(), &QUdpSocket::readyRead, socket.get(), [&] {
                    socket->receiveDatagram();
                    block();
                });
            });
            QUdpSocket sender;
            QCOMPARE(sender.writeDatagram("x", 1, QHostAddress::LocalHost, port), qint64(1));
        } else {
            QMetaObject::invokeMethod(&inThread, block, Qt::QueuedConnection);
        }
        QTRY_VERIFY(blocked.load());
        // Posted while the handler blocks, as a key press is.
        QVERIFY(pressMayBeOld());
        // It catches up, and presses count again.
        QTRY_VERIFY(!pressMayBeOld());
    }

    // Without sleep taken off, as on Linux and macOS: a computer that is only
    // slow, and beats late, still takes presses.
    void aSlowLoopIsNoHoldUp()
    {
        g_now = std::chrono::steady_clock::time_point{std::chrono::hours(1)};
        HeldLoopWatch watch(nullptr, &testNow);
        watch.onBeat();
        for (int i = 0; i < 20; ++i) {
            g_now += std::chrono::milliseconds(i % 2 == 0 ? 200 : 120);
            QVERIFY(!watch.pressMayBeOld());
            watch.onBeat();
            QVERIFY(!watch.pressMayBeOld());
        }
    }

    // The Core and the window ask for the main loop's from elsewhere.
    void theMainLoopsWatchIsTheProgramsUntilItGoes()
    {
        QVERIFY(!HeldLoopWatch::programPressMayBeOld());
        {
            HeldLoopWatch watch;
            watch.start();
            QTest::qWait(150);
            QTRY_VERIFY(!HeldLoopWatch::programPressMayBeOld());
            QThread::msleep(kHoldMs);
            QVERIFY(HeldLoopWatch::programPressMayBeOld());
        }
        QVERIFY(!HeldLoopWatch::programPressMayBeOld());
    }
};

QTEST_GUILESS_MAIN(TestHeldLoopWatch)
#include "tst_held_loop_watch.moc"
