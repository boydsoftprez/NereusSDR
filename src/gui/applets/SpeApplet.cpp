// =================================================================
// src/gui/applets/SpeApplet.cpp  (NereusSDR-native)
// =================================================================
// See SpeApplet.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#include "SpeApplet.h"

#include "SpeLcdWidget.h"
#include "core/AppSettings.h"
#include "core/accessories/SpeAmpConnection.h"
#include "gui/StyleConstants.h"
#include "models/RadioModel.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {

const QString kPortKey = QStringLiteral("SpeAmpPort");
const QString kLinkKey = QStringLiteral("SpeAmpLink");
const QString kBaudKey = QStringLiteral("SpeAmpBaud");

using Button = SpeApplet::Button;

struct KeySpec {
    Button button;
    const char* label;
    int row;
    int column;
    Spe::Key key;
    const char* tip;
};

// Grouped as on spe-term, reflowed to four columns for the side panel.
constexpr const char* kLatchTip = "Right-click to hold it for a key combination.";
const KeySpec kKeys[] = {
    {Button::Input, "INPUT", 0, 0, Spe::Key::Input, nullptr},
    {Button::Antenna, "ANT", 0, 1, Spe::Key::Antenna, nullptr},
    {Button::BandDown, "BAND \u25C0", 0, 2, Spe::Key::BandDown, nullptr},
    {Button::BandUp, "BAND \u25B6", 0, 3, Spe::Key::BandUp, nullptr},
    {Button::LDown, "\u25C0 L", 1, 0, Spe::Key::LDown, nullptr},
    {Button::LUp, "L \u25B6", 1, 1, Spe::Key::LUp, nullptr},
    {Button::CDown, "\u25C0 C", 1, 2, Spe::Key::CDown, nullptr},
    {Button::CUp, "C \u25B6", 1, 3, Spe::Key::CUp, nullptr},
    {Button::Left, "\u25C0 \u25B2", 2, 0, Spe::Key::Left, nullptr},
    {Button::Right, "\u25BC \u25B6", 2, 1, Spe::Key::Right, nullptr},
    {Button::Set, "SET", 2, 2, Spe::Key::Set, nullptr},
    {Button::Display, "DISPLAY", 2, 3, Spe::Key::Display, kLatchTip},
    {Button::Tune, "TUNE", 3, 0, Spe::Key::Tune, nullptr},
    {Button::Cat, "CAT", 3, 1, Spe::Key::Cat, kLatchTip},
    {Button::Operate, "OPERATE", 3, 2, Spe::Key::Operate, kLatchTip},
    {Button::Power, "POWER", 3, 3, Spe::Key::Power, kLatchTip},
    {Button::On, "ON", 4, 0, Spe::Key::RemoteOn, "Switch the amplifier on."},
    {Button::Off, "OFF", 4, 1, Spe::Key::Off, "Switch the amplifier off."},
};

bool canLatch(Button b)
{
    return b == Button::Display || b == Button::Power || b == Button::Cat || b == Button::Operate;
}

struct LampSpec {
    const char* name;
    uint8_t mask;
    const char* colour;
};

const LampSpec kLamps[] = {
    {"AL", Spe::kLedAlarm, Style::kRedBorder}, {"TUNE", Spe::kLedTune, Style::kAmberText},
    {"SET", Spe::kLedSet, Style::kGreenText}, {"OP", Spe::kLedOperate, Style::kAmberText},
    {"TX", Spe::kLedTransmit, Style::kRedBorder}, {"ON", Spe::kLedOn, Style::kGreenText},
};

QString lampStyle(bool on, const char* colour)
{
    return QStringLiteral("QLabel { background: %1; color: %2; border-radius: 3px;"
                          " font-size: 9px; font-weight: bold; padding: 1px 2px; }")
        .arg(QString::fromLatin1(on ? colour : Style::kDisabledBg),
             QString::fromLatin1(on ? Style::kAppBg : Style::kDisabledText));
}

QString keyStyle(bool latched)
{
    QString style = Style::buttonBaseStyle()
        + QStringLiteral("QPushButton:disabled { color: %1; background: %2;"
                         " border-color: %3; }")
              .arg(QString::fromLatin1(Style::kDisabledText),
                   QString::fromLatin1(Style::kDisabledBg),
                   QString::fromLatin1(Style::kDisabledBorder));
    if (latched) {
        style += QStringLiteral("QPushButton { background: %1; color: %2; border-color: %3; }")
                     .arg(QString::fromLatin1(Style::kAmberBg),
                          QString::fromLatin1(Style::kAmberText),
                          QString::fromLatin1(Style::kAmberBorder));
    }
    return style;
}

} // namespace

SpeApplet::SpeApplet(RadioModel* model, QWidget* parent, SpeAmpConnection* connection)
    : AppletWidget(model, parent)
    , m_amp(connection ? connection : new SpeAmpConnection(nullptr, this))
{
    m_amp->setParent(this);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 4, 6, 6);
    root->setSpacing(3);

    auto& settings = AppSettings::instance();

    auto* portRow = new QHBoxLayout;
    m_port = new QComboBox(this);
    m_port->setAccessibleName(QStringLiteral("SPE serial port"));
    // Long by-id names must not widen the panel.
    m_port->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_port->setMinimumContentsLength(8);
    portRow->addWidget(m_port, 1);
    auto* refresh = new QPushButton(QStringLiteral("\u21BB"), this);
    refresh->setToolTip(QStringLiteral("Look for serial ports again"));
    refresh->setStyleSheet(keyStyle(false));
    connect(refresh, &QPushButton::clicked, this, &SpeApplet::refreshPorts);
    portRow->addWidget(refresh);
    root->addLayout(portRow);

    auto* linkRow = new QHBoxLayout;
    m_link = new QComboBox(this);
    m_link->addItems({QStringLiteral("USB"), QStringLiteral("RS-232")});
    m_link->setAccessibleName(QStringLiteral("SPE cable type"));
    m_link->setCurrentText(settings.value(kLinkKey, QStringLiteral("USB")).toString());
    linkRow->addWidget(m_link);
    m_baud = new QComboBox(this);
    m_baud->addItems({QStringLiteral("115200"), QStringLiteral("57600"),
                      QStringLiteral("38400"), QStringLiteral("19200"), QStringLiteral("9600")});
    m_baud->setAccessibleName(QStringLiteral("SPE baud rate"));
    m_baud->setCurrentText(settings.value(kBaudKey, QStringLiteral("115200")).toString());
    linkRow->addWidget(m_baud);
    m_connect = new QPushButton(QStringLiteral("Connect"), this);
    m_connect->setStyleSheet(keyStyle(false));
    connect(m_connect, &QPushButton::clicked, this, &SpeApplet::connectOrDisconnect);
    linkRow->addWidget(m_connect, 1);
    root->addLayout(linkRow);

    m_lcd = new SpeLcdWidget(this);
    root->addWidget(m_lcd);

    auto* lampRow = new QHBoxLayout;
    lampRow->setSpacing(3);
    for (const LampSpec& spec : kLamps) {
        auto* lamp = new QLabel(QString::fromLatin1(spec.name), this);
        lamp->setAlignment(Qt::AlignCenter);
        lamp->setStyleSheet(lampStyle(false, spec.colour));
        lampRow->addWidget(lamp, 1);
        m_lamps.append(lamp);
    }
    root->addLayout(lampRow);

    auto* grid = new QGridLayout;
    grid->setSpacing(3);
    for (const KeySpec& spec : kKeys) {
        auto* key = new QPushButton(QString::fromUtf8(spec.label), this);
        key->setStyleSheet(keyStyle(false));
        key->setMinimumWidth(0);
        key->setFixedHeight(Style::kButtonH);
        key->setFocusPolicy(Qt::TabFocus);
        key->setEnabled(false);
        if (spec.tip) {
            key->setToolTip(QString::fromLatin1(spec.tip));
        }
        if (canLatch(spec.button)) {
            key->installEventFilter(this);
        }
        const Button button = spec.button;
        connect(key, &QPushButton::clicked, this, [this, button]() { press(button); });
        grid->addWidget(key, spec.row, spec.column);
        m_buttons.insert(button, key);
    }
    m_freeze = new QPushButton(QStringLiteral("Freeze"), this);
    m_freeze->setCheckable(true);
    m_freeze->setToolTip(QStringLiteral("Hold the screen and lamps as they are."));
    m_freeze->setStyleSheet(keyStyle(false) + Style::amberCheckedStyle());
    m_freeze->setFixedHeight(Style::kButtonH);
    connect(m_freeze, &QPushButton::toggled, this, [this](bool on) {
        if (!on) { updateDisplay(); }
    });
    grid->addWidget(m_freeze, 4, 2);
    auto* save = new QPushButton(QStringLiteral("Save"), this);
    save->setToolTip(QStringLiteral("Save a picture of the amplifier screen."));
    save->setStyleSheet(keyStyle(false));
    save->setFixedHeight(Style::kButtonH);
    connect(save, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("Save amplifier screen"),
            QDir::home().filePath(QStringLiteral("spe-screen.png")),
            QStringLiteral("PNG image (*.png)"));
        if (!path.isEmpty() && !m_lcd->grab().save(path, "PNG")) {
            m_status->setText(QStringLiteral("Could not save %1").arg(path));
        }
    });
    grid->addWidget(save, 4, 3);
    root->addLayout(grid);

    m_status = new QLabel(m_amp->status(), this);
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QStringLiteral("color: %1; font-size: 10px;")
                                .arg(QString::fromLatin1(Style::kTextSecondary)));
    root->addWidget(m_status);
    root->addStretch();

    auto* copy = new QAction(QStringLiteral("Copy screen data"), this);
    connect(copy, &QAction::triggered, this, &SpeApplet::copyScreen);
    addAction(copy);
    setContextMenuPolicy(Qt::ActionsContextMenu);

    connect(m_amp, &SpeAmpConnection::statusChanged, m_status, &QLabel::setText);
    connect(m_amp, &SpeAmpConnection::openChanged, this, &SpeApplet::updateOpenState);
    connect(m_amp, &SpeAmpConnection::displayChanged, this, &SpeApplet::updateDisplay);

    refreshPorts();
    if (!SpeAmpConnection::serialSupported() && !connection) {
        m_connect->setEnabled(false);
        m_status->setText(QStringLiteral("This build has no serial port support."));
    }
}

void SpeApplet::refreshPorts()
{
    QString wanted = m_port->currentText();
    if (wanted.isEmpty()) {
        wanted = AppSettings::instance().value(kPortKey).toString();
    }
    m_port->clear();
    m_port->addItems(SpeAmpConnection::availablePorts());
    if (!wanted.isEmpty()) {
        if (m_port->findText(wanted) < 0) {
            m_port->addItem(wanted);
        }
        m_port->setCurrentText(wanted);
    }
    m_port->setToolTip(m_port->currentText());
}

void SpeApplet::connectOrDisconnect()
{
    if (m_amp->isOpen()) {
        m_amp->close();
        return;
    }
    const auto link = m_link->currentIndex() == 0 ? SpeAmpConnection::Link::Usb
                                                  : SpeAmpConnection::Link::Rs232;
    if (m_amp->open(m_port->currentText(), link, m_baud->currentText().toInt())) {
        auto& settings = AppSettings::instance();
        settings.setValue(kPortKey, m_port->currentText());
        settings.setValue(kLinkKey, m_link->currentText());
        settings.setValue(kBaudKey, m_baud->currentText());
    }
}

void SpeApplet::updateOpenState(bool open)
{
    m_connect->setText(open ? QStringLiteral("Disconnect") : QStringLiteral("Connect"));
    for (QWidget* w : {static_cast<QWidget*>(m_port), static_cast<QWidget*>(m_link),
                       static_cast<QWidget*>(m_baud)}) {
        w->setEnabled(!open);
    }
    for (auto it = m_buttons.cbegin(); it != m_buttons.cend(); ++it) {
        it.value()->setEnabled(open);
        if (!open && canLatch(it.key())) {
            setLatch(it.key(), false);
        }
    }
}

void SpeApplet::updateDisplay()
{
    if (m_freeze->isChecked() && m_amp->hasDisplay()) {
        return;
    }
    const bool live = m_amp->hasDisplay();
    if (live) {
        m_lcd->setFrame(m_amp->frame());
    } else {
        m_lcd->clear();
    }
    for (int i = 0; i < m_lamps.size(); ++i) {
        const bool on = live && m_amp->frame().ledOn(kLamps[i].mask);
        const QString style = lampStyle(on, kLamps[i].colour);
        if (m_lamps[i]->styleSheet() != style) {
            m_lamps[i]->setStyleSheet(style);
        }
    }
}

bool SpeApplet::eventFilter(QObject* watched, QEvent* event)
{
    const Button button = m_buttons.key(qobject_cast<QPushButton*>(watched), Button::On);
    if (canLatch(button)) {
        if (event->type() == QEvent::MouseButtonPress
            && static_cast<QMouseEvent*>(event)->button() == Qt::RightButton) {
            toggleLatch(button);
            return true;
        }
        if (event->type() == QEvent::ContextMenu) {
            return true;
        }
    }
    return AppletWidget::eventFilter(watched, event);
}

void SpeApplet::toggleLatch(Button button)
{
    if (canLatch(button) && m_buttons.value(button)->isEnabled()) {
        setLatch(button, !m_latched.value(button));
    }
}

void SpeApplet::setLatch(Button button, bool on)
{
    m_latched[button] = on;
    m_buttons.value(button)->setStyleSheet(keyStyle(on));
}

Spe::Key SpeApplet::resolve(Button button)
{
    auto use = [this](Button held, Spe::Key key) {
        setLatch(held, false);
        return key;
    };
    if (button == Button::Input && m_latched.value(Button::Display)) {
        return use(Button::Display, Spe::Key::InputWithDisplay);
    }
    if (button == Button::Tune && m_latched.value(Button::Operate)) {
        return use(Button::Operate, Spe::Key::TuneWithOperate);
    }
    if (button == Button::CUp && m_latched.value(Button::Display)) {
        return use(Button::Display, Spe::Key::CUpWithDisplay);
    }
    // L and C keys under a held POWER or CAT stay held, as in spe-term.
    struct Row { Button button; Spe::Key power; Spe::Key cat; };
    static const Row rows[] = {
        {Button::LDown, Spe::Key::LDownWithPower, Spe::Key::LDownWithCat},
        {Button::LUp, Spe::Key::LUpWithPower, Spe::Key::LUpWithCat},
        {Button::CDown, Spe::Key::CDownWithPower, Spe::Key::CDownWithCat},
        {Button::CUp, Spe::Key::CUpWithPower, Spe::Key::CUpWithCat},
    };
    for (const Row& row : rows) {
        if (row.button == button) {
            if (m_latched.value(Button::Power)) { return row.power; }
            if (m_latched.value(Button::Cat)) { return row.cat; }
        }
    }
    for (const KeySpec& spec : kKeys) {
        if (spec.button == button) {
            return spec.key;
        }
    }
    return Spe::Key::RemoteOn;
}

bool SpeApplet::refusedOnAir(Button button)
{
    // Switching an amplifier's input, antenna, band or operate state on the
    // air can damage it; the other accessories wait too.
    const bool switches = button == Button::Input || button == Button::Antenna
        || button == Button::BandDown || button == Button::BandUp
        || button == Button::Operate || button == Button::Off;
    QString reason;
    if (!switches || !m_model || !m_model->stationOnAirRefusal(&reason)) {
        return false;
    }
    m_status->setText(reason);
    return true;
}

void SpeApplet::press(Button button)
{
    if (!m_amp->isOpen() || refusedOnAir(button)) {
        return;
    }
    if (button == Button::On) {
        m_amp->powerOn();
        return;
    }
    if (button == Button::Off) {
        // A guard: the panel can go away while the question is open.
        QPointer<SpeApplet> self(this);
        const auto answer = QMessageBox::question(
            this, QStringLiteral("SPE Expert 1.5K-FA"),
            QStringLiteral("Do you wish to switch the EXPERT linear off?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        // Checked again: the radio may have keyed while the question was up.
        if (self && answer == QMessageBox::Yes && !refusedOnAir(button)) {
            m_amp->sendKey(Spe::Key::Off);
        }
        return;
    }
    m_amp->sendKey(resolve(button));
}

// The screen as text and raw bytes, for reporting a drawing problem.
void SpeApplet::copyScreen()
{
    if (!m_amp->hasDisplay()) {
        m_status->setText(QStringLiteral("No screen to copy yet."));
        return;
    }
    const Spe::Frame& frame = m_amp->frame();
    const QByteArray raw(reinterpret_cast<const char*>(frame.data.data()),
                         static_cast<int>(frame.data.size()));
    QApplication::clipboard()->setText(
        QStringLiteral("%1\nleds=%2\ndata=%3\n")
            .arg(m_lcd->text())
            .arg(frame.leds, 2, 16, QLatin1Char('0'))
            .arg(QString::fromLatin1(raw.toHex())));
}

} // namespace NereusSDR
