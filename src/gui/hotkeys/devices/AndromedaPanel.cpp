// SPDX-License-Identifier: GPL-3.0-or-later
#include "AndromedaPanel.h"
#include "core/AppSettings.h"
#include "core/StationNetwork.h"
#include "core/hotkeys/HotKeyActionList.h"
#include "models/Band.h"

#include <array>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QRegion>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStyleOptionComboBox>
#include <QStackedWidget>
#include <QSpinBox>
#include <QTcpSocket>
#include <QVBoxLayout>
#include <utility>
#ifdef HAVE_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

namespace NereusSDR {
namespace {

constexpr auto kPrefix = "Controller/Andromeda/";
// Saturn sw_projects/P2_app/g2v2panel.c:48,178-184 [@4b0b76f].
constexpr auto kRegistration = "9f2b6c5a-4d7e-4c3b-9a21-3f8d0e6b12c4";
constexpr int kBufferLimit = 4096;
constexpr int kFrameLimit = 128;
constexpr auto kLoopback = "127.0.0.1";
QPointer<AndromedaPanel> activePanel;

QString key(const char* suffix)
{
    return QLatin1String(kPrefix) + QLatin1String(suffix);
}

QString read(const char* suffix, const QString& fallback = {})
{
    return AppSettings::instance().value(key(suffix), fallback).toString();
}

QString panelPeer(const QHostAddress& radio)
{
    const QString configured = read("Peer");
    if (configured.isEmpty() || (configured == QLatin1String(kLoopback) && !radio.isLoopback() && !radio.isNull())) {
        return radio.isNull() ? QString::fromLatin1(kLoopback) : radio.toString();
    }
    return configured;
}

QString panelBind(const QHostAddress& radio)
{
    const QString configured = read("Bind");
    if (!configured.isEmpty() && (configured != QLatin1String(kLoopback) || radio.isNull() || radio.isLoopback())) {
        return configured;
    }
    const auto address = StationNetwork::addressFacing(radio, StationNetwork::localEntries());
    if (!address.isNull()) { return address.toString(); }
    return radio.isNull() || radio.isLoopback() ? QString::fromLatin1(kLoopback) : QStringLiteral("0.0.0.0");
}

QString bindingKey(int kind, int number, int gesture, const QString& transport = {})
{
    const QString prefix = transport.isEmpty() ? QString() : transport + QLatin1Char('/');
    return QStringLiteral("Controller/Andromeda/Binding/%1%2/%3/%4")
        .arg(prefix).arg(kind).arg(number).arg(gesture);
}

QString bindingFor(const QString& transport, int kind, int number, int gesture)
{
    auto& settings = AppSettings::instance();
    const auto scoped = settings.value(bindingKey(kind, number, gesture, transport));
    if (scoped.isValid()) { return scoped.toString(); }

    const auto legacy = settings.value(bindingKey(kind, number, gesture));
    if (!legacy.isValid()) { return {}; }
    QString owner = read("LegacyBindingTransport");
    if (owner.isEmpty()) {
        // Keep old assignments on the transport they were in use with before
        // USB and TCP got different control numbers. New writes are scoped.
        owner = read("Transport") == QLatin1String("TCP") ? QStringLiteral("TCP") : QStringLiteral("USB");
        settings.setValue(key("LegacyBindingTransport"), owner);
    }
    return owner == transport ? legacy.toString() : QString();
}

constexpr QSize kFaceplateSize{1535, 669};

QRectF centredCircle(const QRectF& rect, qreal diameter)
{
    const QSizeF size(diameter, diameter);
    return {rect.center() - QPointF(diameter / 2, diameter / 2), size};
}
const QColor kPanelSurface(0x08, 0x08, 0x0a);
const QColor kControlSurface(0x1a, 0x1b, 0x1f);
const QColor kControlBorder(0x29, 0x2a, 0x30);
const QColor kControlText(0xc8, 0xd8, 0xe8);
const QColor kSelectedSurface(0x2e, 0x59, 0x85);
const QColor kSelectedBorder(0x48, 0x77, 0x9e);

class Rev5fFaceplate final : public QWidget {
public:
    explicit Rev5fFaceplate(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("andromedaRev5f"));
        // The outer scroll area can allocate more height than heightForWidth
        // asks for on macOS. Cap the artwork at its current aspect ratio.
        QSizePolicy sizing(QSizePolicy::Expanding, QSizePolicy::Preferred);
        sizing.setHeightForWidth(true);
        setSizePolicy(sizing);
    }

    QSize sizeHint() const override { return {1000, heightForWidth(1000)}; }
    QSize minimumSizeHint() const override { return {0, 0}; }
    int heightForWidth(int width) const override
    {
        return qRound(qreal(width) * kFaceplateSize.height() / kFaceplateSize.width());
    }

    void place(QWidget* widget, const QRect& designRect)
    {
        m_items.append({widget, designRect});
    }

protected:
    void resizeEvent(QResizeEvent*) override
    {
        if (width() > 0 && maximumHeight() != heightForWidth(width())) {
            setMaximumHeight(heightForWidth(width()));
        }
        for (const auto& item : std::as_const(m_items)) {
            item.first->setGeometry(mapped(item.second).toAlignedRect());
            if (auto* label = qobject_cast<QLabel*>(item.first)) {
                auto font = label->font();
                font.setPixelSize(qBound(5, label->height() - 1, 11));
                label->setFont(font);
            }
        }
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto panel = mapped({20, 15, 1490, 627});
        painter.setPen(kControlBorder);
        painter.setBrush(kPanelSurface);
        painter.drawRoundedRect(panel.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    }

private:
    QRectF mapped(const QRect& rect) const
    {
        const qreal factor = qMin(qreal(width()) / kFaceplateSize.width(),
                                  qreal(height()) / kFaceplateSize.height());
        const QPointF origin((width() - factor * kFaceplateSize.width()) / 2,
                             (height() - factor * kFaceplateSize.height()) / 2);
        return {origin + QPointF(rect.topLeft()) * factor, QSizeF(rect.size()) * factor};
    }

    QList<QPair<QWidget*, QRect>> m_items;
};

// Masks leave the centre available to the next shaft or push switch. Each
// segment is independently clickable and focusable, including by keyboard.
class FaceplateControl final : public QAbstractButton {
public:
    enum class Shape { Key, Vfo, Outer, Inner, Push };

    FaceplateControl(Shape shape, QWidget* parent) : QAbstractButton(parent), m_shape(shape)
    {
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
    }

    void setEncoderArtwork(QWidget* artwork)
    {
        m_encoderArtwork = artwork;
        connect(this, &QAbstractButton::toggled, artwork, qOverload<>(&QWidget::update));
    }

protected:
    void resizeEvent(QResizeEvent*) override
    {
        if (!isShaft()) { return; }
        const qreal size = qMin(width(), height());
        QRegion area(centredCircle(rect(), size).toAlignedRect(), QRegion::Ellipse);
        if (holeRatio() > 0) {
            area -= QRegion(centredCircle(rect(), size * holeRatio()).toAlignedRect(), QRegion::Ellipse);
        }
        setMask(area);
    }

    bool event(QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::HoverEnter:
        case QEvent::HoverLeave:
        case QEvent::FocusIn:
        case QEvent::FocusOut:
            update();
            if (m_encoderArtwork) { m_encoderArtwork->update(); }
            break;
        default: break;
        }
        return QAbstractButton::event(event);
    }

    bool hitButton(const QPoint& pos) const override
    {
        if (m_shape != Shape::Vfo) { return QAbstractButton::hitButton(pos); }
        const auto offset = QPointF(pos) - QRectF(rect()).center();
        const qreal radius = qMin(width(), height()) / 2.0;
        return QPointF::dotProduct(offset, offset) <= radius * radius;
    }

    void paintEvent(QPaintEvent*) override
    {
        if (isShaft()) { return; }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF box = m_shape == Shape::Vfo
            ? centredCircle(rect(), qMin(width(), height()) - 2.0)
            : QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const bool highlighted = hasFocus() || isChecked() || underMouse();
        painter.setPen(highlighted ? kSelectedBorder : kControlBorder);
        painter.setBrush(isChecked() ? kSelectedSurface : kControlSurface);
        if (m_shape == Shape::Key) {
            painter.drawRoundedRect(box, 4, 4);
        } else {
            painter.drawEllipse(box);
            const qreal rim = qMin(width(), height()) * 0.041;
            painter.setBrush(Qt::NoBrush);
            painter.setPen(isChecked() ? kSelectedBorder : QColor(0x34, 0x36, 0x3d));
            painter.drawEllipse(box.adjusted(rim, rim, -rim, -rim));
        }

        painter.setPen(kControlText);
        auto font = painter.font();
        font.setPixelSize(m_shape == Shape::Key ? qBound(4, height() / 2, 11)
                                               : qBound(6, height() / 6, 11));
        const int textWidth = QFontMetrics(font).horizontalAdvance(text());
        if (textWidth > width() - 3 && width() > 3) {
            font.setPixelSize(qMax(1, font.pixelSize() * (width() - 3) / textWidth));
        }
        painter.setFont(font);
        painter.drawText(rect(), Qt::AlignCenter, text());
    }

private:
    qreal holeRatio() const
    {
        if (m_shape == Shape::Outer) { return 2.0 / 3; }
        return m_shape == Shape::Inner ? 0.5 : 0;
    }

    bool isShaft() const { return m_shape == Shape::Outer || m_shape == Shape::Inner || m_shape == Shape::Push; }

    const Shape m_shape;
    QPointer<QWidget> m_encoderArtwork;
};

// The three input widgets retain keyboard focus and their native hit masks.
// This single widget paints the complete encoder independently of those masks.
class EncoderArtwork final : public QWidget {
public:
    EncoderArtwork(QWidget* parent, FaceplateControl* outer, FaceplateControl* inner, FaceplateControl* push)
        : QWidget(parent), m_controls{outer, inner, push}
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        for (auto* control : m_controls) { control->setEncoderArtwork(this); }
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal diameter = qMin(width(), height()) - 2.0;
        if (diameter <= 0) { return; }
        const std::array faces{kControlSurface, QColor(0x2a, 0x2c, 0x31), QColor(0x10, 0x11, 0x15)};
        const std::array edges{QColor(0x34, 0x36, 0x3d), QColor(0x41, 0x44, 0x4d), QColor(0x49, 0x4c, 0x55)};
        for (std::size_t ring = 0; ring < m_controls.size(); ++ring) {
            const auto* control = m_controls[ring];
            const bool checked = control->isChecked();
            painter.setBrush(checked ? kSelectedSurface : faces[ring]);
            painter.setPen(checked || control->hasFocus() || control->underMouse() ? kSelectedBorder : edges[ring]);
            painter.drawEllipse(centredCircle(rect(), diameter * qreal(3 - ring) / 3));
        }
    }

private:
    const std::array<FaceplateControl*, 3> m_controls;
};

class AssignmentScroll final : public QScrollArea {
public:
    explicit AssignmentScroll(QWidget* parent) : QScrollArea(parent) {}

    QLabel* fieldLabel(const QString& full, const QString& compact, QWidget* parent)
    {
        auto* label = new QLabel(full, parent);
        label->setToolTip(full);
        label->setAccessibleName(full);
        m_labels.append({label, full, compact});
        return label;
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QScrollArea::resizeEvent(event);
        for (const auto& entry : std::as_const(m_labels)) {
            entry.label->setText(viewport()->width() < 250 ? entry.compact : entry.full);
        }
    }

private:
    struct Label { QLabel* label; QString full; QString compact; };
    QList<Label> m_labels;
};

struct PanelSwitch {
    int printedNumber;
    int catNumber;
    QPoint position;
};

// Rev 5f switch matrix matched to the Nano Every firmware's ReportCodeLookup.
// SW30 is wired to the power circuit and has no CAT event.
constexpr int kRightShaftColumn = 1443;
constexpr int kRev5fSwitchWidth = 63;
constexpr int kRightSwitchColumn = kRightShaftColumn - kRev5fSwitchWidth / 2;
constexpr PanelSwitch kPanelSwitches[] = {
    {1, 46, {58, 96}}, {2, 47, {182, 158}}, {3, 48, {182, 228}},
    {4, 49, {182, 298}}, {5, 50, {182, 368}},
    {6, 21, {342, 542}}, {7, 22, {435, 542}}, {8, 23, {528, 542}},
    {9, 24, {621, 542}}, {10, 25, {714, 542}}, {11, 26, {807, 542}},
    {12, 27, {900, 542}}, {13, 28, {993, 542}}, {14, 45, {1106, 571}},
    {15, 30, {1157, 62}}, {16, 33, {1157, 125}}, {17, 36, {1157, 187}},
    {18, 39, {1157, 249}}, {19, 31, {1237, 62}}, {20, 34, {1237, 125}},
    {21, 37, {1237, 187}}, {22, 40, {1237, 249}}, {23, 32, {1317, 62}},
    {24, 35, {1317, 125}}, {25, 38, {1317, 187}}, {26, 41, {1317, 249}},
    {27, 42, {kRightSwitchColumn, 415}}, {28, 43, {kRightSwitchColumn, 493}}, {29, 44, {kRightSwitchColumn, 571}},
    {30, 0, {103, 36}}, {31, 29, {1157, 312}},
};

// Rev 5f facing controls share rows for both their artwork and their labels.
constexpr int kTopShaftRow = 91;
constexpr int kMiddleShaftRow = 215;
constexpr int kBottomShaftRow = 374;
constexpr QPoint kShaftCentres[] = {
    {88, kBottomShaftRow}, {88, kMiddleShaftRow}, {kRightShaftColumn, kTopShaftRow},
    {kRightShaftColumn, kMiddleShaftRow}, {kRightShaftColumn, kBottomShaftRow}, {215, kTopShaftRow}
};

// Translate only the factory actions. User bindings always use the raw CAT
// number of their panel, including the firmware's alternative banks.
int saturnEncoderDefault(int number)
{
    switch (number) {
    case 1: case 2: case 3: case 4: return number;
    case 5: return 11; // multifunction
    case 6: return 12; // drive
    case 7: return 9;  // RIT
    case 9: return 5;  // filter high
    case 10: return 6; // filter low
    default: return 0;
    }
}

int saturnButtonDefault(int number)
{
    switch (number) {
    case 1: return 1;    // RX1 mute
    case 2: return 3;    // RX2 mute
    case 3: return 11;   // multifunction
    case 6: return 48;   // Tune
    case 7: return 47;   // MOX
    case 8: return 45;   // CTUN
    case 9: return 44;   // lock
    case 10: return 43;  // A/B
    case 13: return 5;   // filter reset
    case 14: return 31;  // Mode+
    case 15: return 32;  // Filter+
    case 16: return 30;  // Band+
    case 17: return 34;  // Mode-
    case 18: return 35;  // Filter-
    case 19: return 33;  // Band-
    case 20: return 36;  // A>B
    case 21: return 37;  // B>A
    case 23: case 24: case 25: return number - 2; // F1–F3
    default: return 0;
    }
}

QString standardAssignment(bool saturn, int kind, int number, int gesture)
{
    using Panel = AndromedaPanel;
    const auto noAction = Panel::tr("No action");
    const auto direction = [gesture](const QString& clockwise, const QString& counterclockwise) {
        return gesture > 0 ? clockwise : counterclockwise;
    };
    if (kind == 0) { return direction(Panel::tr("Tune up"), Panel::tr("Tune down")); }
    if (saturn && kind == 2 && number >= 27 && number <= 38) {
        const Band band = Panel::saturnBand(number);
        return gesture == 1 && band != Band::GEN ? Panel::tr("Select %1").arg(bandLabel(band)) : noAction;
    }

    const int control = Panel::standardControlNumber(saturn, kind, number);
    if (kind == 1) {
        switch (control) {
        case 1: case 3: return control == 1
            ? direction(Panel::tr("RX1 volume up"), Panel::tr("RX1 volume down"))
            : direction(Panel::tr("RX2 volume up"), Panel::tr("RX2 volume down"));
        case 2: case 4: return control == 2
            ? direction(Panel::tr("Raise RX1 AGC threshold"), Panel::tr("Lower RX1 AGC threshold"))
            : direction(Panel::tr("Raise RX2 AGC threshold"), Panel::tr("Lower RX2 AGC threshold"));
        case 5: return direction(Panel::tr("Raise high filter edge"), Panel::tr("Lower high filter edge"));
        case 6: return direction(Panel::tr("Raise low filter edge"), Panel::tr("Lower low filter edge"));
        case 7: return direction(Panel::tr("Increase diversity gain"), Panel::tr("Decrease diversity gain"));
        case 8: return direction(Panel::tr("Increase diversity phase"), Panel::tr("Decrease diversity phase"));
        case 9: return direction(Panel::tr("Increase RIT"), Panel::tr("Decrease RIT"));
        case 10: return direction(Panel::tr("Increase XIT"), Panel::tr("Decrease XIT"));
        case 11: return Panel::tr("Multifunction (volume, tuning or zoom)");
        case 12: return direction(Panel::tr("Increase drive"), Panel::tr("Decrease drive"));
        default: return noAction;
        }
    }
    if (gesture == 2) {
        if (control == 31 || control == 34) { return Panel::tr("Open mode selection"); }
        if (control == 32 || control == 35) { return Panel::tr("Open filter selection"); }
        return noAction;
    }
    if (control == 21) { return Panel::tr("Next softkey menu"); }
    if (control >= 22 && control <= 28) { return Panel::tr("F%1 in the current softkey menu").arg(control - 20); }

    QString result;
    switch (control) {
    case 1: return Panel::tr("Toggle RX1 mute");
    case 3: return Panel::tr("Toggle RX2 mute");
    case 5: return Panel::tr("Reset receive filter");
    case 7: return Panel::tr("Toggle diversity");
    case 9: return Panel::tr("Clear RIT and XIT");
    case 11: return Panel::tr("Toggle multifunction selection mode");
    case 29: return Panel::tr("Toggle band shift");
    case 30: result = Panel::tr("Next band"); break;
    case 31: result = Panel::tr("Next mode"); break;
    case 32: result = Panel::tr("Next filter"); break;
    case 33: result = Panel::tr("Previous band"); break;
    case 34: result = Panel::tr("Previous mode"); break;
    case 35: result = Panel::tr("Previous filter"); break;
    case 36: result = Panel::tr("Copy VFO A to B"); break;
    case 37: result = Panel::tr("Copy VFO B to A"); break;
    case 38: result = Panel::tr("Toggle split TX slice"); break;
    case 42: return Panel::tr("Cycle RIT / XIT / Off");
    case 43: return Panel::tr("Switch receiver A/B");
    case 44: return Panel::tr("Toggle VFO lock");
    case 45: return Panel::tr("Toggle CTUN");
    case 46: return Panel::tr("Start / stop radio");
    case 47: return Panel::tr("Toggle MOX");
    case 48: return Panel::tr("Toggle Tune");
    case 49: return Panel::tr("Toggle PureSignal");
    case 50: return Panel::tr("Toggle two-tone test");
    default: break;
    }
    if (!saturn && control >= 30 && control <= 41) {
        const Band band = bandFromUiIndex(control - 30);
        if (hamBandRangeHz(band) || band == Band::GEN) {
            return result.isEmpty() ? Panel::tr("Shift: select %1").arg(bandLabel(band))
                : Panel::tr("%1 (Shift: %2)").arg(result, bandLabel(band));
        }
    }
    return result.isEmpty() ? noAction : result;
}

} // namespace

AndromedaPanel::AndromedaPanel(QObject* parent) : QObject(parent)
{
    m_retry.setInterval(3000);
    connect(&m_retry, &QTimer::timeout, this, &AndromedaPanel::refresh);
    m_retry.start();
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        while (auto* peer = m_server.nextPendingConnection()) {
            if (m_peer || peer->peerAddress() != m_expectedPeer) {
                peer->abort();
                peer->deleteLater();
                continue;
            }
            m_peer = peer;
            peer->setReadBufferSize(kBufferLimit + 1);
            connect(peer, &QTcpSocket::readyRead, this, [this, peer] { receive(peer); });
            connect(peer, &QTcpSocket::disconnected, this, [this, peer] {
                if (m_peer == peer) { closePeer(); }
            });
            QTimer::singleShot(5000, peer, [this, peer] {
                if (m_peer == peer && !m_identified) { closePeer(); }
            });
            setStatus(tr("Waiting for G2-V2 registration"));
        }
    });
}

AndromedaPanel::~AndromedaPanel() { stop(); }

void AndromedaPanel::setStatus(const QString& status)
{
    if (m_status == status) { return; }
    m_status = status;
    emit statusChanged(m_status);
}

void AndromedaPanel::setRadioAddress(const QHostAddress& address)
{
    if (address != m_radioAddress) {
        const bool endpointChanged = panelBind(m_radioAddress) != panelBind(address)
            || panelPeer(m_radioAddress) != panelPeer(address);
        if (endpointChanged && m_server.isListening()) { stop(); }
        m_radioAddress = address;
        emit radioChanged();
    }
    refresh();
}

void AndromedaPanel::resetIdentity()
{
    const bool wasIdentified = std::exchange(m_identified, false);
    m_registered = false;
    m_pendingTcpIdentity = 0;
    m_buffer.clear();
    m_sentIndicators.clear();
    if (wasIdentified) {
        emit connectedChanged(false);
        emit panelLost();
    }
}

void AndromedaPanel::closePeer()
{
    resetIdentity();
    if (m_peer) {
        auto* peer = m_peer.data();
        m_peer.clear();
        peer->disconnect(this);
        peer->abort();
        peer->deleteLater();
    }
    if (m_server.isListening()) { setStatus(tr("Listening for the G2-V2 panel")); }
}

void AndromedaPanel::stop()
{
    if (m_server.isListening()) {
        m_server.close();
        emit tcpListeningPortChanged(0);
    }
    closePeer();
    if (m_serial) {
        m_serial->disconnect(this);
        m_serial->close();
        m_serial.release()->deleteLater();
    }
    if (activePanel == this) { activePanel.clear(); }
}

void AndromedaPanel::refresh()
{
    if (read("Enabled") != QLatin1String("True")) {
        stop();
        setStatus(tr("Controller disabled"));
        return;
    }
    const bool tcp = read("Transport") == QLatin1String("TCP");
    if (activePanel && activePanel != this) {
        setStatus(tr("The panel is in use by another radio window"));
        return;
    }
    activePanel = this;
    if (tcp) {
        if (m_server.isListening()) { return; }
        m_expectedPeer = QHostAddress(panelPeer(m_radioAddress));
        const QHostAddress bind(panelBind(m_radioAddress));
        const int port = read("Port", QStringLiteral("31001")).toInt();
        if (bind.isNull() || m_expectedPeer.isNull() || m_expectedPeer == QHostAddress::Any
            || m_expectedPeer == QHostAddress::AnyIPv4 || m_expectedPeer == QHostAddress::AnyIPv6
            || port < 1 || port > 65535) {
            setStatus(tr("Invalid TCP panel address or port"));
        } else if (m_server.listen(bind, static_cast<quint16>(port))) {
            setStatus(tr("Listening for the G2-V2 panel on %1:%2").arg(bind.toString()).arg(port));
            emit tcpListeningPortChanged(m_server.serverPort());
        } else {
            setStatus(m_server.errorString());
        }
        return;
    }
#ifdef HAVE_SERIALPORT
    if (m_serial && m_serial->isOpen()) {
        if (!m_identified) { send("ZZZS;"); }
        return;
    }
    const QString port = read("SerialPort").trimmed();
    if (port.isEmpty()) { setStatus(tr("Select the panel serial port")); return; }
    auto serial = std::make_unique<QSerialPort>();
    serial->setPortName(port);
    // Andromeda 9600 8N1, no flow control. deskHPSDR src/rigctl_menu.c:206-209
    // and src/rigctl.c:5379-5395 [@f3d857c].
    serial->setBaudRate(9600);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::OneStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);
    serial->setReadBufferSize(kBufferLimit + 1);
    if (!serial->open(QIODevice::ReadWrite) || !serial->setDataTerminalReady(true)
        || !serial->setRequestToSend(true)) {
        setStatus(serial->errorString());
        return;
    }
    serial->clear();
    auto* device = serial.get();
    m_serial = std::move(serial);
    connect(device, &QSerialPort::readyRead, this, [this, device] { receive(device); });
    connect(device, &QSerialPort::errorOccurred, this, [this, device](QSerialPort::SerialPortError error) {
        if (m_serial.get() == device && error != QSerialPort::NoError && error != QSerialPort::TimeoutError) {
            setStatus(device->errorString());
            stop();
        }
    }, Qt::QueuedConnection);
    setStatus(tr("Waiting for USB Andromeda identity"));
    send("ZZZS;");
#else
    setStatus(tr("SerialPort support is unavailable in this build"));
#endif
}

void AndromedaPanel::send(const QByteArray& frame)
{
    QIODevice* device = m_peer ? static_cast<QIODevice*>(m_peer.data()) : m_serial.get();
    if (device && device->isOpen() && device->bytesToWrite() < kBufferLimit) { device->write(frame); }
}

void AndromedaPanel::receive(QIODevice* device)
{
    const QByteArray input = device->read(kBufferLimit + 1);
    if (m_buffer.size() + input.size() > kBufferLimit) {
        stop();
        setStatus(tr("Panel input exceeded the buffer limit"));
        return;
    }
    m_buffer.append(input);
    while (true) {
        const qsizetype end = m_buffer.indexOf(';');
        if (end < 0 && m_buffer.size() <= kFrameLimit) { return; }
        if (end < 0 || end > kFrameLimit) {
            stop();
            setStatus(tr("Invalid panel frame length"));
            return;
        }
        const QByteArray frame = m_buffer.first(end).trimmed().toUpper();
        m_buffer.remove(0, end + 1);
        const auto op = frame.first(qMin<qsizetype>(4, frame.size()));
        const auto data = frame.mid(4);
        if (m_peer && (op == "ZZGA" || op == "ZZGR") && data.toLower() == kRegistration) {
            if (op == "ZZGR") { closePeer(); return; }
            const auto candidate = std::exchange(m_pendingTcpIdentity, 0);
            m_registered = true;
            send(QByteArray("ZZGA") + kRegistration + ';');
            if (candidate) {
                identify(candidate);
            } else if (!m_identified) {
                send("ZZZS;");
            }
            continue;
        }
        if (data.isEmpty() || data.size() > 7) { continue; }
        bool digits = true;
        for (const char ch : data) { digits = digits && ch >= '0' && ch <= '9'; }
        if (!digits) { continue; }
        const int value = data.toInt();
        // Saturn sw_projects/P2_app/catmessages.c:109-120,234-244 [@4b0b76f]
        // defines the version fields and widths. Panel identities follow
        // g2v2panel.c:335-351 [@4b0b76f] and deskHPSDR src/rigctl.c:3710-3726
        // [@f3d857c] for the original USB console.
        if (op == "ZZZS" && data.size() == 7) {
            const int product = value / 100000;
            // Saturn sw_projects/P2_app/GanymedePAControl.c:83-89,168-178
            // [@4b0b76f]. This accessory announces itself on the same socket.
            // Its version cannot register, replace or disconnect the panel.
            constexpr int kGanymedeProduct = 3;
            if (m_peer && product == kGanymedeProduct) {
                continue;
            }
            const bool valid = m_peer ? product == 5 || product == 4 : product == 1;
            if (!valid) {
                setStatus(tr("Panel identity does not match the selected transport"));
                if (m_peer) { closePeer(); } else { resetIdentity(); }
                return;
            }
            if (m_peer && !m_registered) {
                // Saturn sw_projects/P2_app/g2v2panel.c:183-184 [@4b0b76f].
                // p2app sends the version before the registration frame.
                m_pendingTcpIdentity = value;
            } else {
                identify(value);
            }
        } else if (m_identified) {
            // Saturn sw_projects/P2_app/andromedacatmessages.c:45-91 [@4b0b76f].
            if ((op == "ZZZU" || op == "ZZZD") && data.size() <= 3) {
                emit control(0, 0, op == "ZZZU" ? value : -value);
            } else if (op == "ZZZE" && data.size() == 3) {
                const int encoder = value / 10;
                if (encoder >= 1 && encoder <= 20) { emit control(1, encoder, value % 10); }
                if (encoder >= 51 && encoder <= 70) { emit control(1, encoder - 50, -(value % 10)); }
            } else if (op == "ZZZP" && data.size() == 3 && value >= 10 && value % 10 <= 2) {
                emit control(2, value / 10, value % 10);
            }
        }
    }
}

void AndromedaPanel::identify(int version)
{
    if (!std::exchange(m_identified, true)) { emit connectedChanged(true); }
    m_sentIndicators.clear();
    setStatus(tr("Panel identified · hardware %1 · firmware %2")
        .arg((version % 100000) / 1000).arg(version % 1000));
    const auto states = m_indicators;
    for (auto it = states.cbegin(); it != states.cend(); ++it) { setIndicator(it.key(), it.value()); }
}

void AndromedaPanel::setIndicator(int number, bool on)
{
    m_indicators.insert(number, on);
    if (!m_identified) { return; }
    if (isSaturnPanel()) {
        // The firmware manages the G2's Band and Encoder Shift LEDs itself.
        // Leave those alone when replaying the Andromeda indicator state.
        switch (number) {
        case 1: break;      // MOX
        case 3: number = 2; break; // Tune
        case 8: number = 7; break; // RIT
        case 9: number = 6; break; // XIT
        case 10: number = 8; break; // A/B
        case 11: number = 9; break; // Lock
        default: return;
        }
    }
    if (m_sentIndicators.contains(number) && m_sentIndicators.value(number) == on) { return; }
    m_sentIndicators.insert(number, on);
    send(QStringLiteral("ZZZI%1%2;").arg(number, 2, 10, QLatin1Char('0')).arg(int(on)).toLatin1());
}

bool AndromedaPanel::isSaturnPanel() const
{
    return !m_peer.isNull();
}

int AndromedaPanel::standardControlNumber(bool saturn, int kind, int number)
{
    if (!saturn) { return number; }
    if (kind == 1) { return saturnEncoderDefault(number); }
    if (kind == 2) { return saturnButtonDefault(number); }
    return number;
}

Band AndromedaPanel::saturnBand(int button)
{
    constexpr std::array bands{
        Band::Band160m, Band::Band80m, Band::Band60m, Band::Band40m, Band::Band30m, Band::Band20m,
        Band::Band17m, Band::Band15m, Band::Band12m, Band::Band10m, Band::Band6m
    };
    return button >= 27 && button < 38 ? bands.at(button - 27) : Band::GEN;
}

QString AndromedaPanel::binding(int kind, int number, int gesture) const
{
    const auto transport = read("Transport") == QLatin1String("TCP") ? QStringLiteral("TCP") : QStringLiteral("USB");
    return bindingFor(transport, kind, number, gesture);
}

QWidget* AndromedaPanel::createSettings(QWidget* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* enabled = new QCheckBox(tr("Enable controller"), page);
    enabled->setObjectName(QStringLiteral("andromedaEnabled"));
    enabled->setChecked(read("Enabled") == QLatin1String("True"));
    layout->addWidget(enabled);
    auto* status = new QLabel(m_status, page);
    status->setWordWrap(true);
    connect(this, &AndromedaPanel::statusChanged, status, &QLabel::setText);
    layout->addWidget(status);

    auto* connection = new QGroupBox(tr("Connection"), page);
    auto* form = new QFormLayout(connection);
    layout->addWidget(connection);
    auto* transport = new QComboBox(connection);
    transport->setObjectName(QStringLiteral("andromedaTransport"));
    transport->addItems({tr("USB Andromeda"), tr("G2-V2 TCP")});
    transport->setCurrentIndex(read("Transport") == QLatin1String("TCP") ? 1 : 0);
    auto* serial = new QComboBox(connection);
    serial->setEditable(true);
#ifdef HAVE_SERIALPORT
    for (const auto& info : QSerialPortInfo::availablePorts()) { serial->addItem(info.portName()); }
#endif
    serial->setCurrentText(read("SerialPort"));
    auto* bind = new QLineEdit(connection);
    auto* peer = new QLineEdit(connection);
    const auto refreshAddresses = [this, bind, peer] {
        bind->setPlaceholderText(panelBind(m_radioAddress));
        peer->setPlaceholderText(panelPeer(m_radioAddress));
    };
    bind->setText(read("Bind") == QLatin1String(kLoopback) ? QString() : read("Bind"));
    peer->setText(read("Peer") == QLatin1String(kLoopback) ? QString() : read("Peer"));
    connect(this, &AndromedaPanel::radioChanged, page, refreshAddresses);
    refreshAddresses();
    auto* port = new QSpinBox(connection);
    port->setRange(1, 65535);
    port->setValue(read("Port", QStringLiteral("31001")).toInt());
    // Keep the connection fields a consistent compact width, including
    // enough room for the translated USB label and the combo-box arrow.
    const auto usbLabel = transport->itemText(0);
    QStyleOptionComboBox fieldStyle;
    fieldStyle.initFrom(transport);
    fieldStyle.currentText = usbLabel;
    const auto textSize = transport->fontMetrics().size(Qt::TextSingleLine, usbLabel);
    const int fieldWidth = transport->style()->sizeFromContents(
        QStyle::CT_ComboBox, &fieldStyle, textSize, transport).width();
    for (auto* field : {static_cast<QWidget*>(transport), static_cast<QWidget*>(serial),
                        static_cast<QWidget*>(bind), static_cast<QWidget*>(peer), static_cast<QWidget*>(port)}) {
        field->setFixedWidth(fieldWidth);
    }
    serial->setObjectName(QStringLiteral("andromedaSerialPort"));
    bind->setObjectName(QStringLiteral("andromedaListenAddress"));
    peer->setObjectName(QStringLiteral("andromedaPanelAddress"));
    port->setObjectName(QStringLiteral("andromedaTcpPort"));
    form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
    form->addRow(tr("Transport"), transport);
    form->addRow(tr("Serial port"), serial);
    form->addRow(tr("Listen address"), bind);
    form->addRow(tr("Panel IP address"), peer);
    form->addRow(tr("TCP port"), port);
    const auto refreshTransport = [=] {
        const bool tcp = transport->currentIndex() == 1;
        serial->setEnabled(!tcp);
        for (auto* field : {static_cast<QWidget*>(bind), static_cast<QWidget*>(peer), static_cast<QWidget*>(port)}) {
            field->setEnabled(tcp);
        }
    };
    connect(transport, &QComboBox::currentIndexChanged, page, refreshTransport);
    refreshTransport();

    const auto makeVariant = [this, page](bool tcp) {
        const QString scope = tcp ? QStringLiteral("TCP") : QStringLiteral("USB");
        auto* variant = new QWidget(page);
        auto* variantLayout = new QVBoxLayout(variant);
        variantLayout->setContentsMargins(0, 0, 0, 0);
        auto* panel = new Rev5fFaceplate(variant);
        if (tcp) { panel->setObjectName(QStringLiteral("andromedaSaturnG2V2")); }
        const auto g2Rect = [](const QRect& rect) {
            return QRect(qRound(rect.x() * 1535.0 / 660), qRound(rect.y() * 669.0 / 292),
                         qRound(rect.width() * 1535.0 / 660), qRound(rect.height() * 669.0 / 292));
        };
        auto* display = new QStackedWidget(panel);
        display->setObjectName(QStringLiteral("andromedaAssignment"));
        display->setStyleSheet(QStringLiteral(
            "QStackedWidget#andromedaAssignment { background: #1a1b1f; border: 1px solid #292a30; border-radius: 4px; }"));
        panel->place(display, tcp ? g2Rect({139, 35, 330, 210}) : QRect(312, 46, 757, 436));
        variantLayout->addWidget(panel);
        const auto editor = [this, variant, scope, tcp](QWidget* parent, int id, int gesture) {
            auto* action = new QComboBox(parent);
            const auto standard = tr("Default · %1").arg(standardAssignment(tcp, id / 100, id % 100, gesture));
            action->addItem(standard, QString());
            action->setItemData(0, standard, Qt::ToolTipRole);
            action->addItem(tr("Disabled"), QStringLiteral("none"));
            const bool button = id >= 200;
            for (const auto& entry : HotKeyActionList::all()) {
                if ((button && entry.gesture != HotKeyGesture::Hold)
                    || (!button && entry.gesture == HotKeyGesture::Turn)) {
                    action->addItem(entry.name, entry.id);
                }
            }
            const auto code = bindingKey(id / 100, id % 100, gesture, scope);
            action->setObjectName(QStringLiteral("andromedaAction:%1:%2").arg(id).arg(gesture));
            action->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            action->setMinimumContentsLength(1);
            // The popup can be wider than the display without imposing its
            // minimum width on the closed field or the form layout.
            action->setMinimumWidth(32);
            action->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            action->view()->setTextElideMode(Qt::ElideNone);
            action->view()->setMinimumWidth(action->fontMetrics().horizontalAdvance(standard) + 32);
            action->setCurrentIndex(qMax(0, action->findData(bindingFor(scope, id / 100, id % 100, gesture))));
            action->setToolTip(action->currentText());
            connect(action, &QComboBox::currentTextChanged, action, &QWidget::setToolTip);
            connect(action, &QComboBox::activated, variant, [action, code](int index) {
                AppSettings::instance().setValue(code, action->itemData(index).toString());
            });
            return action;
        };

        constexpr int powerSwitchId = -1;
        auto pages = std::make_shared<QHash<int, QWidget*>>();
        auto targets = std::make_shared<QHash<int, QAbstractButton*>>();
        const auto addAssignment = [=, this](int id, const QString& title, int shiftedId = 0) {
            auto* scroller = new AssignmentScroll(display);
            scroller->setObjectName(QStringLiteral("andromedaAssignment:%1").arg(id));
            scroller->setFrameShape(QFrame::NoFrame);
            scroller->setWidgetResizable(true);
            scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            auto* content = new QWidget;
            // Expand vertically for shifted assignments, but let the display
            // dictate the width independently of the editor's size hint.
            content->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
            scroller->setWidget(content);
            auto* details = new QVBoxLayout(content);
            details->setContentsMargins(6, 4, 6, 4);
            details->setSpacing(3);
            details->addStretch();
            auto* heading = new QLabel(title, content);
            auto font = heading->font();
            font.setBold(true);
            heading->setFont(font);
            heading->setWordWrap(true);
            details->addWidget(heading);
            if (id == powerSwitchId) {
                auto* note = new QLabel(tr("This switch is wired directly to the power circuit."), content);
                note->setWordWrap(true);
                details->addWidget(note);
            } else {
                auto* form = new QFormLayout;
                form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
                form->setHorizontalSpacing(5);
                form->setVerticalSpacing(3);
                const bool button = id >= 200;
                const auto rows = [&](int number) {
                    auto* firstLabel = scroller->fieldLabel(button ? tr("Press") : tr("Clockwise"),
                                                            button ? tr("Press") : QStringLiteral("↻"), content);
                    auto* secondLabel = scroller->fieldLabel(button ? tr("Long press") : tr("Counterclockwise"),
                                                             button ? tr("Hold") : QStringLiteral("↺"), content);
                    form->addRow(firstLabel, editor(content, number, 1));
                    form->addRow(secondLabel, editor(content, number, button ? 2 : -1));
                };
                rows(id);
                if (shiftedId != 0) {
                    const auto shifted = button ? (id == 213 ? tr("Encoder shift · PB %1") : tr("Band shift · PB %1"))
                        : tr("Encoder shift · ENC %1");
                    form->addRow(new QLabel(shifted.arg(shiftedId % 100), content));
                    rows(shiftedId);
                    pages->insert(shiftedId, scroller);
                }
                details->addLayout(form);
                if (tcp && (id == 239 || id == 240)) {
                    auto* note = new QLabel(tr("The panel normally handles this shift key internally."), content);
                    note->setWordWrap(true);
                    details->addWidget(note);
                }
            }
            details->addStretch();
            display->addWidget(scroller);
            pages->insert(id, scroller);
        };
        const auto selectControl = [display, pages, targets](int id) {
            auto* content = pages->value(id);
            if (!content) { return; }
            for (auto it = targets->cbegin(); it != targets->cend(); ++it) {
                it.value()->setChecked(it.key() == id);
            }
            display->setCurrentWidget(content);
        };
        const auto addTarget = [=](QAbstractButton* button, int id, const QString& title, const QRect& rect, int shiftedId = 0) {
            addAssignment(id, title, shiftedId);
            button->setObjectName(QStringLiteral("andromedaTarget:%1").arg(id));
            button->setAccessibleName(title);
            button->setToolTip(title);
            targets->insert(id, button);
            panel->place(button, rect);
            connect(button, &QAbstractButton::clicked, variant, [selectControl, id] { selectControl(id); });
        };
        const auto addSwitch = [&](const QString& label, int id, const QRect& rect, const QString& title, int shiftedId = 0) {
            auto* cap = new FaceplateControl(FaceplateControl::Shape::Key, panel);
            cap->setText(label);
            addTarget(cap, id, title, rect, shiftedId);
        };
        const auto addShaft = [&](int inner, int push, QPoint centre, int shift = 0) {
            const auto rectAt = [centre](int radius) { return QRect(centre - QPoint(radius, radius), QSize(radius * 2, radius * 2)); };
            const auto fit = [&](QRect rect) { return tcp ? g2Rect(rect) : rect; };
            const int radius = tcp ? 16 : 36;
            const int labelHeight = tcp ? 10 : 20;
            auto* label = new QLabel(tr("ENC %1").arg(inner), panel);
            label->setObjectName(QStringLiteral("andromedaEncoderLabel:%1").arg(inner));
            label->setAlignment(Qt::AlignCenter);
            label->setStyleSheet(QStringLiteral("color: #c8d8e8;"));
            panel->place(label, fit({centre.x() - radius - 4, centre.y() - radius - labelHeight,
                                    2 * radius + 8, labelHeight}));
            auto* outerButton = new FaceplateControl(FaceplateControl::Shape::Outer, panel);
            auto* innerButton = new FaceplateControl(FaceplateControl::Shape::Inner, panel);
            auto* pushButton = new FaceplateControl(FaceplateControl::Shape::Push, panel);
            const auto outerRect = fit(rectAt(radius));
            auto* artwork = new EncoderArtwork(panel, outerButton, innerButton, pushButton);
            artwork->setObjectName(QStringLiteral("andromedaEncoderArtwork:%1").arg(inner));
            panel->place(artwork, outerRect);
            artwork->lower();
            addTarget(outerButton, 101 + inner,
                      tr("ENC %1 · Outer shaft").arg(inner + 1), outerRect, shift ? 103 + inner : 0);
            addTarget(innerButton, 100 + inner,
                      tr("ENC %1 · Inner shaft").arg(inner), fit(rectAt(qRound(radius * 2.0 / 3))),
                      shift ? 102 + inner : 0);
            addTarget(pushButton, 200 + push,
                      tr("ENC %1 · Push switch (PB %2)").arg(inner).arg(push),
                      fit(rectAt(qRound(radius / 3.0))), shift);
        };
        auto* vfo = new FaceplateControl(FaceplateControl::Shape::Vfo, panel);
        vfo->setText(tr("VFO"));
        addTarget(vfo, 0, tr("VFO"), tcp ? g2Rect({520, 174, 87, 87}) : QRect(1197, 405, 168, 168));
        if (!tcp) {
            for (const auto& sw : kPanelSwitches) {
                const auto title = tr("SW %1").arg(sw.printedNumber);
                addSwitch(title, sw.catNumber == 0 ? powerSwitchId : 200 + sw.catNumber,
                          QRect(sw.position, QSize(kRev5fSwitchWidth, 39)), sw.catNumber == 0 ? tr("SW 30 · Power") : title);
            }
            for (int i = 0; i < 6; ++i) { addShaft(2 * i + 1, 2 * i + 1, kShaftCentres[i]); }
        } else {
            struct SaturnSwitch { int number; QPoint position; const char* label; };
            const SaturnSwitch switches[] = {
                {4, {73, 176}, QT_TR_NOOP("ATU")}, {5, {73, 149}, QT_TR_NOOP("Two tone")},
                {6, {73, 122}, QT_TR_NOOP("Tune")}, {7, {73, 94}, QT_TR_NOOP("MOX")},
                {8, {519, 266}, QT_TR_NOOP("CTUN")}, {9, {599, 266}, QT_TR_NOOP("Lock")},
                {10, {610, 201}, QT_TR_NOOP("A / B")}, {11, {610, 161}, QT_TR_NOOP("RIT / XIT")},
                {39, {524, 144}, QT_TR_NOOP("Band shift")}, {40, {611, 72}, QT_TR_NOOP("Encoder shift")},
            };
            for (const auto& sw : switches) {
                const auto name = tr("PB %1").arg(sw.number);
                addSwitch(name, 200 + sw.number, g2Rect(QRect(sw.position, QSize(35, 14))),
                          tr("%1 · %2").arg(name, tr(sw.label)));
            }
            for (int i = 0; i < 12; ++i) {
                const int number = 14 + i;
                const QRect rect(522 + (i % 3) * 28, 12 + (i / 3) * 32, 27, 16);
                const auto name = tr("PB %1").arg(number);
                addSwitch(name, 200 + number, g2Rect(rect), name, 213 + number);
            }
            addSwitch(tr("Power"), powerSwitchId, g2Rect({38, 22, 38, 14}), tr("Power"));
            addShaft(1, 1, {34, 157});
            addShaft(3, 2, {34, 97});
            addShaft(5, 3, {108, 48});
            addShaft(7, 12, {628, 121});
            addShaft(9, 13, {628, 45}, 241);
        }

        selectControl(0);
        return variant;
    };
    auto* variants = new QStackedWidget(page);
    variants->addWidget(makeVariant(false));
    variants->addWidget(makeVariant(true));
    variants->setCurrentIndex(transport->currentIndex());
    connect(transport, &QComboBox::currentIndexChanged, variants, &QStackedWidget::setCurrentIndex);
    layout->insertWidget(1, variants);

    port->setKeyboardTracking(false);
    const auto writeConnection = [=, this] {
        const QString transportName = transport->currentIndex() == 1
            ? QStringLiteral("TCP") : QStringLiteral("USB");
        const QString bindName = bind->text().trimmed();
        const QString peerName = peer->text().trimmed();
        if (enabled->isChecked() && transportName == QLatin1String("TCP")
            && ((!bindName.isEmpty() && QHostAddress(bindName).isNull())
                || (!peerName.isEmpty() && QHostAddress(peerName).isNull()))) {
            setStatus(tr("Enter valid IP addresses for the listener and panel."));
            return;
        }
        QString serialName = serial->currentText().trimmed();
#ifdef Q_OS_WIN
        bool numeric = false;
        const int com = serialName.toInt(&numeric);
        if (numeric && com > 0) { serialName = QStringLiteral("COM%1").arg(com); }
#endif
        const QString enabledText = enabled->isChecked() ? QStringLiteral("True") : QStringLiteral("False");
        const QString portText = QString::number(port->value());
        auto& settings = AppSettings::instance();
        bool changed = false;
        const auto write = [&](const char* suffix, const QString& value) {
            if (read(suffix) == value) { return; }
            settings.setValue(key(suffix), value);
            changed = true;
        };
        write("Enabled", enabledText);
        write("Transport", transportName);
        write("SerialPort", serialName);
        write("Bind", bindName);
        write("Peer", peerName);
        write("Port", portText);
        if (changed) {
            settings.save();
            stop();
            refresh();
        }
    };
    connect(enabled, &QCheckBox::toggled, page, writeConnection);
    connect(transport, &QComboBox::currentIndexChanged, page, writeConnection);
    connect(serial, &QComboBox::activated, page, writeConnection);
    connect(serial->lineEdit(), &QLineEdit::editingFinished, page, writeConnection);
    connect(bind, &QLineEdit::editingFinished, page, writeConnection);
    connect(peer, &QLineEdit::editingFinished, page, writeConnection);
    connect(port, &QSpinBox::valueChanged, page, writeConnection);
    return page;
}

} // namespace NereusSDR
