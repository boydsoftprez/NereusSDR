// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "LogbookWindow.h"

#include "FlowLayout.h"
#include "LogMenus.h"
#include "LogWorkBar.h"
#include "LogbookLayouts.h"
#include "LogbookLinks.h"
#include "LogbookLook.h"
#include "LogbookPanel.h"
#include "PanelArea.h"
#include "ProblemStrip.h"
#include "RunningBar.h"
#include "SentPanels.h"
#include "ServiceStates.h"
#include "core/AppSettings.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "core/recordings/RecordingNames.h"
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/styles/WorkspaceStyle.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/StationPlaces.h"

#include <QButtonGroup>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

#include <algorithm>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kLayoutKey = "Logbook/Layout";
constexpr auto kLayoutsKey = "Logbook/Layouts/";
constexpr auto kGeometryKey = "Logbook/WindowGeometry";
constexpr int kSettleMs = 250;
constexpr int kCountries = 100; // For the DXCC award.
constexpr int kStates = 50;
constexpr int kZones = 40;

QString dash() { return QStringLiteral("–"); }

} // namespace

// Words that say less when there is less room: the first of their forms that
// fits. The last one always does.
class LogbookWindow::Words final : public QLabel {
public:
    explicit Words(QWidget* parent) : QLabel(parent) {}
    void show(const QStringList& forms)
    {
        if (forms == m_forms) { return; }
        m_forms = forms;
        setText(forms.first());
        updateGeometry();
    }
    QSize sizeHint() const override
    {
        return m_forms.isEmpty() ? QLabel::sizeHint() : QSize(widthOf(m_forms.first()), QLabel::sizeHint().height());
    }
    QSize minimumSizeHint() const override
    {
        return m_forms.isEmpty() ? QLabel::minimumSizeHint() : QSize(widthOf(m_forms.last()), QLabel::minimumSizeHint().height());
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_forms.isEmpty()) { return; }
        const auto fits = std::find_if(m_forms.cbegin(), m_forms.cend(),
                                       [this](const QString& form) { return widthOf(form) <= width(); });
        QPainter p(this);
        p.setPen(palette().color(foregroundRole()));
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, fits == m_forms.cend() ? m_forms.last() : *fits);
    }

private:
    int widthOf(const QString& form) const { return fontMetrics().horizontalAdvance(form) + 1; }
    QStringList m_forms;
};

// One name in the status trail with its light. What the light means is in the
// words too, for whoever cannot tell the colors apart.
class LogbookWindow::Mark final : public QWidget {
public:
    Mark(const QString& name, const QString& title, QWidget* parent) : QWidget(parent), m_title(title)
    {
        setObjectName(name);
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(11, 0, 0, 0);
        m_words = new Words(this);
        dressLabel(m_words, name + QStringLiteral("Words"), 12, Style::kTextPrimary);
        row->addWidget(m_words);
        show(Service{}, {});
    }
    using QWidget::show;
    void show(const Service& service, const QString& means)
    {
        m_state = service.state;
        const QString count = QLocale().toString(service.waiting);
        const QString all = tr("%1 %2 waiting").arg(m_title, count);
        const bool waits = service.waiting > 0;
        m_words->show(waits ? QStringList{all, tr("%1 %2").arg(m_title, count), m_title} : QStringList{m_title});
        const QString words = tr("%1: %2").arg(m_title, means.isEmpty() ? tr("not known") : means);
        const QString full = waits ? tr("%1 (%2 waiting)").arg(words, count) : words;
        setToolTip(full.toHtmlEscaped()); // Some of it comes from a service.
        setAccessibleName(full);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF dot(0.75, height() / 2.0 - 3, 6, 6);
        const bool lit = m_state == "ok" || m_state == "waiting" || m_state == "broken";
        const QColor light = m_state == "ok" ? WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok")
            : m_state == "waiting" ? WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured")
            : m_state == "broken"  ? WorkspacePreview::statusColour(QColor(QLatin1String(Style::kRedBorder)), "danger")
                                   : colour(Style::kTextTertiary, "text-tertiary");
        p.setPen(lit ? QPen(Qt::NoPen) : QPen(light, 1.2));
        p.setBrush(lit ? QBrush(light) : QBrush(Qt::NoBrush));
        p.drawEllipse(dot);
    }

private:
    const QString m_title;
    QString m_state;
    Words* m_words;
};

// How far an award is. The first thing to give way in a narrow window, where
// the numbers are enough.
class LogbookWindow::Dial final : public QWidget {
public:
    explicit Dial(QWidget* parent) : QWidget(parent)
    {
        setMinimumSize(0, kHeight);
        setMaximumSize(kWidth, kHeight);
    }
    QSize sizeHint() const override { return {kWidth, kHeight}; }
    void show(double part)
    {
        m_part = std::clamp(part, 0.0, 1.0);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (width() < kWidth) { return; }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF arc(4, 4, width() - 8, width() - 8);
        const auto draw = [&](double part, const QColor& tone) {
            p.setPen(QPen(tone, 5, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(arc, 180 * 16, -static_cast<int>(part * 180 * 16));
        };
        draw(1, colour(Style::kBorder, "border"));
        draw(m_part, WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok"));
    }

private:
    static constexpr int kWidth = 42;
    static constexpr int kHeight = 25;
    double m_part{0};
};

LogbookWindow::LogbookWindow(LogbookAccess* logbook, WavelogSync::Reader radio, QWidget* parent,
                             std::function<QDateTime()> now, LogbookLinks* links)
    : QWidget(parent, Qt::Window)
    , m_logbook(logbook)
    , m_radio(std::move(radio))
    , m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); })
    , m_links(links ? links : new LogbookLinks(this))
{
    setObjectName(QStringLiteral("logbookWindow"));
    setWindowTitle(tr("Logbook"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#logbookWindow { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(makeHeader());
    m_trouble = new ProblemStrip(this, [this] { return m_now().toLocalTime(); });
    connect(m_trouble, &ProblemStrip::fixRequested, this, &LogbookWindow::fix);
    column->addWidget(m_trouble);
    column->addWidget(new LogWorkBar(logbook, this));
    m_panels = new PanelArea(this);
    connect(m_panels, &PanelArea::panelMade, m_links, &LogbookLinks::join);
    connect(m_links, &LogbookLinks::logWanted, this, [this] { m_panels->show(QStringLiteral("log")); });
    connect(m_links, &LogbookLinks::mapWanted, this, [this] { m_panels->show(QStringLiteral("map")); });
    column->addWidget(makeButtons());
    auto* around = new QVBoxLayout;
    around->setContentsMargins(8, 0, 8, 8);
    around->addWidget(m_panels);
    column->addLayout(around, 1);
    connect(m_panels, &PanelArea::arrangementChanged, this, &LogbookWindow::saveArrangement);

    m_radioTimer.setInterval(kRadioMs);
    m_radioTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_radioTimer, &QTimer::timeout, this, &LogbookWindow::showRadio);
    m_totalsTimer.setInterval(kSettleMs);
    m_totalsTimer.setSingleShot(true);
    connect(&m_totalsTimer, &QTimer::timeout, this, &LogbookWindow::readTotals);
    m_geometryTimer.setInterval(kSettleMs);
    m_geometryTimer.setSingleShot(true);
    connect(&m_geometryTimer, &QTimer::timeout, this, [this] {
        AppSettings::instance().setValue(QLatin1String(kGeometryKey), QString::fromLatin1(saveGeometry().toBase64()));
    });

    m_services = new ServiceStates(logbook, {QStringLiteral("qrz"), QStringLiteral("qrzLogbook"), QStringLiteral("eqsl"),
                                             QStringLiteral("lotw"), QStringLiteral("cluster")}, this);
    connect(m_services, &ServiceStates::changed, this, &LogbookWindow::showTrail);
    if (logbook) {
        connect(logbook, &LogbookAccess::changed, this, [this] {
            if (isVisible() && !m_totalsTimer.isActive()) { m_totalsTimer.start(); }
        });
        connect(logbook, &LogbookAccess::stateChanged, this, [this] {
            if (!isVisible()) { return; }
            readTotals();
        });
    }
    showRadio();
    showTotals(std::nullopt);
    showTrail();
    showPlace();
    showLayout(AppSettings::instance().value(QLatin1String(kLayoutKey)).toString());
    restoreGeometryOrDefault();
    m_geometryTimer.stop();
}

LogbookWindow::~LogbookWindow() = default;

// ---- what it is made of ---------------------------------------------------

QWidget* LogbookWindow::makeHeader()
{
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("logbookHeader"));
    header->setAttribute(Qt::WA_StyledBackground);
    header->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#logbookHeader { background: %1; border-bottom: 1px solid %2; }")
            .arg(Style::kPanelBg, Style::kBorder), header));
    auto* row = new QHBoxLayout(header);
    row->setContentsMargins(14, 6, 14, 7);
    row->setSpacing(18);
    const auto pair = [row](QWidget* top, QLayout* below) {
        auto* column = new QVBoxLayout;
        column->setSpacing(3);
        column->addWidget(top);
        column->addLayout(below);
        row->addLayout(column);
        return column;
    };
    const auto line = [](std::initializer_list<QWidget*> parts, int spacing) {
        auto* out = new QHBoxLayout;
        out->setSpacing(spacing);
        for (QWidget* part : parts) { out->addWidget(part); }
        out->addStretch();
        return out;
    };

    m_frequency = makeLabel(QStringLiteral("logbookFrequency"), 26, kCallColour, header, true, true);
    m_band = makeLabel(QStringLiteral("logbookBand"), 13, Style::kGreenText, header, true);
    m_mode = makeLabel(QStringLiteral("logbookMode"), 13, Style::kTextPrimary, header, true);
    m_slice = makeLabel(QStringLiteral("logbookSlice"), 13, Style::kTextSecondary, header);
    m_frequency->setAccessibleName(tr("Transmit frequency"));
    // The digits do not push the rest about when they change.
    m_frequency->setMinimumWidth(m_frequency->fontMetrics().horizontalAdvance(QStringLiteral("144.250.300")));
    m_mode->setMinimumWidth(1); // See fitMode().
    m_radioLine = line({m_band, m_mode, m_slice}, 8);
    m_radioColumn = pair(m_frequency, m_radioLine);

    m_clock = makeLabel(QStringLiteral("logbookClock"), 18, Style::kAmberText, header, true, true);
    m_here = new Mark(QStringLiteral("logbookHere"), tr("This computer"), header);
    m_core = new Mark(QStringLiteral("logbookCore"), tr("Core"), header);
    m_wavelog = new Mark(QStringLiteral("logbookWavelog"), tr("Wavelog"), header);
    m_qrzMark = new Mark(QStringLiteral("logbookQrz"), tr("QRZ"), header);
    pair(m_clock, line({m_here, m_core, m_wavelog, m_qrzMark}, 9));

    QLabel* const from = makeLabel(QStringLiteral("logbookLocationTitle"), 12, Style::kTextSecondary, header);
    from->setText(tr("Logging from"));
    m_location = makeButton(QStringLiteral("logbookLocation"), dash(), header);
    m_placesMenu = new QMenu(m_location);
    m_placesMenu->setObjectName(QStringLiteral("logbookLocationMenu"));
    connect(m_placesMenu, &QMenu::aboutToShow, this, &LogbookWindow::fillPlaces);
    m_location->setMenu(m_placesMenu);
    m_location->setMinimumWidth(90);
    pair(from, line({m_location}, 0));
    row->addStretch(1);

    m_countries = makeTotal(row, QStringLiteral("logbookDxcc"), tr("DXCC"), kCountries);
    m_states = makeTotal(row, QStringLiteral("logbookStates"), tr("States"), kStates);
    m_zones = makeTotal(row, QStringLiteral("logbookZones"), tr("Zones"), kZones);
    QLabel* const inLog = makeLabel(QStringLiteral("logbookContactsTitle"), 12, Style::kTextSecondary, header);
    inLog->setText(tr("In your log"));
    m_contacts = makeLabel(QStringLiteral("logbookContacts"), 18, kCallColour, header, true, true);
    pair(inLog, line({m_contacts}, 0));
    return header;
}

LogbookWindow::Total LogbookWindow::makeTotal(QHBoxLayout* row, const QString& name, const QString& title, int goal)
{
    QWidget* const header = row->parentWidget();
    Total total{};
    total.dial = new Dial(header);
    total.number = makeLabel(name, 14, Style::kTextPrimary, header, true);
    total.goal = makeLabel(name + QStringLiteral("Goal"), 12, Style::kTextSecondary, header);
    total.goal->setText(tr("/ %1").arg(goal));
    QLabel* const words = makeLabel(name + QStringLiteral("Title"), 12, Style::kTextSecondary, header);
    words->setText(title);
    auto* numbers = new QHBoxLayout;
    numbers->setSpacing(4);
    numbers->addWidget(total.number);
    numbers->addWidget(total.goal);
    numbers->addStretch();
    auto* column = new QVBoxLayout;
    column->setSpacing(3);
    column->addWidget(words);
    column->addLayout(numbers);
    auto* both = new QHBoxLayout;
    both->setSpacing(7);
    both->addWidget(total.dial);
    both->addLayout(column);
    row->addLayout(both);
    return total;
}

QWidget* LogbookWindow::makeButtons()
{
    auto* bar = new QWidget(this);
    auto* row = new FlowLayout(bar, 4);
    m_buttons = row;
    row->setContentsMargins(8, 7, 8, 7);
    auto* group = new QButtonGroup(this);
    const QStringList names = LogbookLayouts::names();
    for (const QString& name : names) {
        QPushButton* const button = makeButton(QStringLiteral("logbookLayout_") + name, name, bar);
        button->setCheckable(true);
        group->addButton(button);
        connect(button, &QPushButton::clicked, this, [this, name] { showLayout(name); });
        m_layoutButtons.insert(name, button);
        row->addWidget(button);
    }
    row->setRightFrom(row->count());
    QPushButton* const panels = makeButton(QStringLiteral("logbookPanels"), tr("Panels"), bar);
    m_panelsMenu = new QMenu(panels);
    m_panelsMenu->setObjectName(QStringLiteral("logbookPanelsMenu"));
    connect(m_panelsMenu, &QMenu::aboutToShow, this, &LogbookWindow::fillPanelsMenu);
    panels->setMenu(m_panelsMenu);
    row->addWidget(panels);
    m_logMenus = new LogMenus(m_logbook, m_panels, m_links, bar);
    QPushButton* const setup = makeButton(QStringLiteral("logbookSetup"), tr("Setup…"), bar);
    connect(setup, &QPushButton::clicked, this, &LogbookWindow::setupWanted);
    row->addWidget(setup);
    return bar;
}

void LogbookWindow::addStrip(QWidget* strip)
{
    auto* const column = static_cast<QVBoxLayout*>(layout());
    column->insertWidget(column->indexOf(m_trouble) + 1, strip);
}

void LogbookWindow::fillPanelsMenu()
{
    m_panelsMenu->clear();
    const QStringList ids = LogbookLayouts::panelIds();
    for (const QString& id : ids) {
        const bool here = m_panels->hasKind(id);
        const QString title = LogbookLayouts::panelTitle(id);
        if (here && m_sent && m_sent->isAway(id)) {
            QAction* const back = m_panelsMenu->addAction(tr("%1 (in the main window)").arg(title));
            back->setObjectName(id);
            back->setCheckable(true);
            connect(back, &QAction::triggered, this, [this, id] { bringBack(id); });
            continue;
        }
        QAction* const action = m_panelsMenu->addAction(here ? title : tr("%1 (not in this version)").arg(title));
        action->setObjectName(id);
        action->setEnabled(here);
        action->setCheckable(true);
        action->setChecked(m_panels->isInUse(id));
        connect(action, &QAction::triggered, m_panels, [panels = m_panels, id](bool on) {
            if (on) {
                panels->show(id);
            } else {
                panels->close(id);
            }
        });
    }
    m_panelsMenu->addSeparator();
    QAction* const reset = m_panelsMenu->addAction(tr("Reset this layout"));
    reset->setObjectName(QStringLiteral("resetLayout"));
    connect(reset, &QAction::triggered, this, &LogbookWindow::resetLayout);
}

// ---- layouts --------------------------------------------------------------

void LogbookWindow::showLayout(const QString& name)
{
    const QStringList names = LogbookLayouts::names();
    m_layout = names.contains(name) ? name : names.first();
    m_layoutButtons.value(m_layout)->setChecked(true);
    AppSettings::instance().setValue(QLatin1String(kLayoutKey), m_layout);
    const QString saved = AppSettings::instance().value(QLatin1String(kLayoutsKey) + m_layout).toString();
    if (!m_panels->setArrangement(QJsonDocument::fromJson(saved.toUtf8()).object())) {
        m_panels->setArrangement(LogbookLayouts::arrangement(m_layout));
    }
}

void LogbookWindow::setSentPanels(SentPanels* sent)
{
    m_sent = sent;
    m_panels->setMainWindowTakesPanels(sent != nullptr);
    if (!sent) { return; }
    const auto follow = [this] { m_panels->setAway(m_sent ? m_sent->ids() : QSet<QString>()); };
    connect(sent, &SentPanels::sent, this, follow);
    connect(sent, &SentPanels::returned, this, follow);
    connect(m_panels, &PanelArea::sendToMainWindow, sent, [this](const QString& id) {
        if (m_sent) { m_sent->send(id, m_layout); }
    });
    follow();
}

void LogbookWindow::bringBack(const QString& id)
{
    if (!m_sent || !m_sent->isAway(id)) { return; }
    const QString layout = m_sent->layoutOf(id);
    m_sent->takeBack(id);
    if (layout != m_layout) { showLayout(layout); }
    m_panels->show(id);
}

void LogbookWindow::resetLayout()
{
    AppSettings::instance().remove(QLatin1String(kLayoutsKey) + m_layout);
    m_panels->setArrangement(LogbookLayouts::arrangement(m_layout));
}

void LogbookWindow::saveArrangement()
{
    AppSettings::instance().setValue(
        QLatin1String(kLayoutsKey) + m_layout,
        QString::fromUtf8(QJsonDocument(m_panels->arrangement()).toJson(QJsonDocument::Compact)));
}

void LogbookWindow::showInLog(const LogFilter& filter) { m_links->showInLog(filter); }

// ---- the window -----------------------------------------------------------

void LogbookWindow::restoreGeometryOrDefault()
{
    const QByteArray saved = QByteArray::fromBase64(
        AppSettings::instance().value(QLatin1String(kGeometryKey)).toString().toLatin1());
    // restoreGeometry() brings a window back that was on a screen now gone.
    if (!saved.isEmpty() && restoreGeometry(saved)) { return; }
    const QScreen* const on = parentWidget() ? parentWidget()->screen() : QGuiApplication::primaryScreen();
    const QSize room = on ? on->availableGeometry().size() : QSize(1440, 860);
    resize(QSize(1440, 860).boundedTo(room * 0.95));
}

void LogbookWindow::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_radioTimer.start();
    showRadio();
    readTotals();
    m_services->watch(true);
    showTrail();
}

void LogbookWindow::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_radioTimer.stop();
    m_services->watch(false);
}

void LogbookWindow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fitPlace();
    fitMode();
    m_geometryTimer.start();
}

void LogbookWindow::moveEvent(QMoveEvent* event)
{
    QWidget::moveEvent(event);
    m_geometryTimer.start();
}

void LogbookWindow::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    // The services do not say by themselves when a sign-in is another one.
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && isVisible()) { m_services->refresh(); }
}

// ---- the header -----------------------------------------------------------

void LogbookWindow::showRadio()
{
    setWords(m_clock, m_now().toUTC().toString(QStringLiteral("HH:mm:ss")) + QStringLiteral(" UTC"));
    const std::optional<WavelogRadio> radio = m_radio ? m_radio() : std::nullopt;
    const bool on = radio && radio->tx.hz > 0;
    const auto orDash = [](const QString& words) { return words.isEmpty() ? dash() : words; };
    setWords(m_frequency, on ? recordingFrequencyText(radio->tx.hz) : dash());
    setWords(m_band, on ? orDash(ContactFields::bandOf(static_cast<double>(radio->tx.hz) / 1e6)) : dash());
    const RadioNow now = RadioNow::from(radio);
    setWords(m_mode, orDash(ContactFields::modeWords(now.mode, now.submode)));
    setWords(m_slice, on && radio->tx.letter.isLetter() ? tr("TX Slice %1").arg(radio->tx.letter) : dash());
    fitMode();
}

// A narrow window has no room for a long mode between the band and the
// slice, so it gets a line of its own.
void LogbookWindow::fitMode()
{
    const int needed = m_band->sizeHint().width() + m_mode->sizeHint().width() + m_slice->sizeHint().width() + 2 * m_radioLine->spacing();
    const bool own = width() < 1300 && needed > m_frequency->minimumWidth();
    if (own == (m_radioLine->indexOf(m_mode) < 0)) { return; }
    if (own) {
        m_radioLine->removeWidget(m_mode);
        m_radioColumn->addWidget(m_mode);
        m_mode->setMinimumWidth(0);
    } else {
        m_radioColumn->removeWidget(m_mode);
        m_radioLine->insertWidget(1, m_mode);
        m_mode->setMinimumWidth(1); // So that the window can still be made narrow in one step.
    }
}

void LogbookWindow::setLocation(const QString& words)
{
    m_place = words.trimmed().isEmpty() ? dash() : words.trimmed();
    m_location->setAccessibleName(tr("Logging from %1").arg(m_place));
    m_location->setToolTip(m_place.toHtmlEscaped());
    fitPlace();
}

// At its least the window has no room for a long name.
void LogbookWindow::fitPlace()
{
    const bool narrow = width() < 1050;
    const QString words = narrow ? m_place.section(QStringLiteral(" · "), 0, 0) : m_place;
    const QString fits = m_location->fontMetrics().elidedText(words, Qt::ElideRight, narrow ? 54 : 170);
    m_location->setText(QString(fits).replace(u'&', QStringLiteral("&&")));
}

void LogbookWindow::readTotals()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        showTotals(std::nullopt);
        return;
    }
    if (m_asked == log) { // One count at a time, and one more for what changes meanwhile.
        m_countAgain = true;
        return;
    }
    m_asked = log;
    using Answer = std::optional<LogTotals>;
    log->ask<Answer>(this, [](LogbookStore& store) {
        const LogTotals totals = store.totals();
        return store.error().isEmpty() ? Answer(totals) : Answer();
    }, [this, log](const Answer& totals) {
        if (m_asked != log) { return; }
        m_asked = nullptr;
        showTotals(totals);
        if (m_countAgain) {
            m_countAgain = false;
            readTotals();
        }
    });
}

void LogbookWindow::showTotals(const std::optional<LogTotals>& totals)
{
    const auto show = [&totals](const Total& total, int confirmed, int goal) {
        setWords(total.number, totals ? QLocale().toString(confirmed) : dash());
        total.goal->setVisible(confirmed <= goal);
        total.dial->show(static_cast<double>(confirmed) / goal);
    };
    const LogTotals known = totals.value_or(LogTotals{});
    show(m_countries, known.countriesConfirmed, kCountries);
    show(m_states, known.statesConfirmed, kStates);
    show(m_zones, known.zonesConfirmed, kZones);
    setWords(m_contacts, totals ? QLocale().toString(known.contacts) : dash());
    const auto explain = [&totals](const Total& total, const QString& words) {
        total.number->setToolTip(totals ? words : QString());
        total.number->setAccessibleName(totals ? words : QString());
    };
    explain(m_countries, tr("%1 countries confirmed, %2 worked").arg(known.countriesConfirmed).arg(known.countries));
    explain(m_states, tr("%1 states confirmed, %2 worked").arg(known.statesConfirmed).arg(known.states));
    explain(m_zones, tr("%1 zones confirmed, %2 worked").arg(known.zonesConfirmed).arg(known.zones));
}

void LogbookWindow::showTrail()
{
    const bool log = m_logbook && m_logbook->log();
    const QJsonObject document = m_logbook ? m_logbook->document() : QJsonObject();
    const QString problem = document.value("problem").toString();
    m_here->show({!log ? QString() : problem.isEmpty() ? QStringLiteral("ok") : QStringLiteral("broken"), problem, 0},
                 !log ? tr("there is no log here") : problem.isEmpty() ? tr("the log is ready") : problem);

    Service core;
    QString coreWords = tr("not connected");
    if (m_logbook) {
        core.waiting = m_logbook->waiting();
        const bool ready = m_logbook->state() == LogbookAccess::State::Ready;
        core.state = !ready || core.waiting > 0 ? QStringLiteral("waiting") : QStringLiteral("ok");
        coreWords = ready ? (core.waiting > 0 ? tr("sending your changes") : tr("up to date")) : m_logbook->unavailableReason();
    }
    m_core->show(core, coreWords);

    const auto words = [](const Service& service) {
        if (!service.problem.isEmpty()) { return service.problem; }
        return service.state == "ok"      ? tr("working")
            : service.state == "off"      ? tr("not set up")
            : service.state == "waiting"  ? tr("waiting to send")
            : service.state == "broken"   ? tr("not working")
                                          : QString();
    };
    const auto known = [this](const char* id) {
        const QJsonObject json = m_services->of(QLatin1StringView(id));
        return Service{json.value("state").toString(), json.value("problem").toString(), json.value("waiting").toInt()};
    };
    const Service wavelog = known("wavelog");
    const Service qrz = known("qrz");
    m_wavelog->show(wavelog, words(wavelog));
    m_qrzMark->show(qrz, words(qrz));

    const int questions = document.value("questions").toInt();
    QAbstractButton* const sync = m_layoutButtons.value(QStringLiteral("Sync"));
    sync->setText(questions > 0 ? tr("Sync %1").arg(QLocale().toString(questions)) : tr("Sync"));
    sync->setToolTip(questions == 1 ? tr("1 question waits for your answer")
                     : questions > 1 ? tr("%1 questions wait for your answer").arg(QLocale().toString(questions)) : QString());
    m_trouble->setProblems(logbookProblems(m_logbook, *m_services, m_local.values()));
}

void LogbookWindow::setLocalProblem(const LogbookProblem& problem)
{
    m_local.insert(problem.service, problem);
    showTrail();
}

void LogbookWindow::showPanel(const QString& id)
{
    if (m_sent && m_sent->isAway(id)) {
        emit sentPanelWanted(id);
    } else {
        m_panels->show(id);
    }
}

void LogbookWindow::fix(const QString& service)
{
    // The backups are what puts the log itself right.
    if ((service == "log" || service == "backup") && m_panels->hasKind(QStringLiteral("backups"))) {
        showPanel(QStringLiteral("backups"));
        return;
    }
    emit fixRequested(service);
}

void LogbookWindow::setContact(ContactInProgress* contact)
{
    // After the layouts, where a narrow window has room for it too.
    m_buttons->insertWidget(static_cast<int>(m_layoutButtons.size()), new RunningBar(contact, true, m_buttons->parentWidget()));
}

// ---- station locations ----------------------------------------------------

void LogbookWindow::setPlaces(StationPlaces* places)
{
    m_places = places;
    connect(places, &StationPlaces::changed, this, &LogbookWindow::showPlace);
    showPlace();
}

void LogbookWindow::showPlace()
{
    const QJsonObject place = m_places ? m_places->current() : QJsonObject();
    // Without one, contacts only have the grid of this computer's settings.
    setLocation(place.isEmpty() ? AppSettings::instance().value(QStringLiteral("User/GridSquare")).toString()
                                : StationPlaces::inWords(place, QStringLiteral(" · ")));
}

void LogbookWindow::fillPlaces()
{
    m_placesMenu->clear();
    if (m_places) { m_places->refresh(); }
    const QVector<QJsonObject> all = m_places ? m_places->all() : QVector<QJsonObject>();
    for (const QJsonObject& place : all) {
        const QString id = place.value("id").toString();
        QAction* const action = m_placesMenu->addAction(StationPlaces::inWords(place).replace(u'&', QStringLiteral("&&")));
        action->setCheckable(true);
        action->setChecked(id == m_places->inUse());
        connect(action, &QAction::triggered, this, [this, id] { m_places->use(id); });
    }
    if (all.isEmpty()) { m_placesMenu->addAction(tr("No locations saved"))->setEnabled(false); }
    m_placesMenu->addSeparator();
    QAction* const open = m_placesMenu->addAction(tr("Your station locations…"));
    open->setObjectName(QStringLiteral("openLocations"));
    open->setEnabled(m_panels->hasKind(QStringLiteral("locations")));
    connect(open, &QAction::triggered, this, [this] { showPanel(QStringLiteral("locations")); });
}

} // namespace NereusSDR
