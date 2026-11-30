#include "gui/StartupSplash.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFrame>
#include <QGuiApplication>
#include <QLabel>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>

namespace NereusSDR {
namespace {

class SplashWindow : public QWidget {
public:
    SplashWindow()
        : QWidget(nullptr, Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setStyleSheet(QStringLiteral("background: #000000;"));

        QPixmap source(QStringLiteral(":/icons/NereusSDR.png"));
        const qreal dpr = devicePixelRatioF();
        constexpr int kEdge = 640;
        QPixmap photo = source.scaled(qRound(kEdge * dpr), qRound(kEdge * dpr),
                                      Qt::KeepAspectRatio, Qt::SmoothTransformation);
        photo.setDevicePixelRatio(dpr);

        auto* frame = new QFrame(this);
        frame->setObjectName(QStringLiteral("splashFrame"));
        frame->setStyleSheet(QStringLiteral(
            "QFrame#splashFrame { border: 4px solid #7ef6ff; background: #000000; }"));
        auto* frameLayout = new QVBoxLayout(frame);
        frameLayout->setContentsMargins(4, 4, 4, 4);
        auto* image = new QLabel(frame);
        image->setPixmap(photo);
        image->setAlignment(Qt::AlignCenter);
        frameLayout->addWidget(image);

        m_status = new QLabel(QStringLiteral("Loading"), this);
        m_status->setAlignment(Qt::AlignCenter);
        m_status->setFixedHeight(72);
        m_status->setStyleSheet(QStringLiteral(
            "QLabel { color: #e7fbff; background: #000000; font-size: 22px; }"));

        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(0);
        column->addWidget(frame);
        column->addWidget(m_status);

        adjustSize();
        if (QScreen* screen = QGuiApplication::primaryScreen()) {
            const QRect avail = screen->availableGeometry();
            move(avail.center() - QPoint(width() / 2, height() / 2));
        }

        m_clock.start();
        m_timer = new QTimer(this);
        m_timer->setInterval(400);
        connect(m_timer, &QTimer::timeout, this, [this] { refresh(); });
        m_timer->start();
    }

    void refresh()
    {
        static const QString kText[] = {
            QStringLiteral("Loading"),
            QStringLiteral("Loading."),
            QStringLiteral("Loading.."),
            QStringLiteral("Loading..."),
        };
        const int phase = int((m_clock.elapsed() / 400) % 4);
        if (phase == m_phase) {
            return;
        }
        m_phase = phase;
        m_status->setText(kText[phase]);
        repaint();
    }

private:
    QLabel* m_status = nullptr;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;
    int m_phase = 0;
};

SplashWindow* g_splash = nullptr;

} // namespace

void StartupSplash::begin()
{
    if (g_splash != nullptr) {
        return;
    }
    g_splash = new SplashWindow();
    g_splash->show();
    g_splash->raise();
    g_splash->repaint();
}

void StartupSplash::pulse()
{
    if (g_splash == nullptr) {
        return;
    }
    g_splash->refresh();
    // Lets the splash timer paint the next Loading frame while the main
    // window is still hidden. Sockets and clicks stay queued.
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents
                                | QEventLoop::ExcludeSocketNotifiers);
}

void StartupSplash::finish()
{
    if (g_splash == nullptr) {
        return;
    }
    SplashWindow* splash = g_splash;
    g_splash = nullptr;
    splash->close();
}

} // namespace NereusSDR
