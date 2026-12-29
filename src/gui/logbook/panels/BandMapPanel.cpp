// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "BandMapPanel.h"

#include "core/AppSettings.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"

#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kSpanKey = "Logbook/BandMap/Span";
constexpr int kSpans[] = {12, 25, 60, 125, 250, 500}; // kHz to each side.
constexpr int kUsualSpan = 60;
constexpr int kLine = 17;
constexpr int kNames = 88; // Where the callsigns begin.
constexpr int kDetails = 170;

// A station that is on in two modes has a line for each.
QString lineOf(const RankedSpot& spot) { return spot.call + u' ' + spot.band + u' ' + spot.modeGroup; }

} // namespace

class BandMapPanel::Scale final : public QWidget {
public:
    Scale(BandMapPanel* panel, GoToSpot go, Tune tune) : QWidget(panel), m_go(std::move(go)), m_tune(std::move(tune))
    {
        setObjectName(QStringLiteral("bandMapScale"));
        setAccessibleName(BandMapPanel::tr("Callsigns around the radio's frequency"));
        setAccessibleDescription(BandMapPanel::tr("Up and Down choose a callsign, Enter tunes to it"));
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
    }
    struct Row {
        RankedSpot spot;
        double y{0}, line{0}; // Where the station is, and where its name is.
    };
    void put(const QVector<RankedSpot>& spots, const RadioNow& radio, int span)
    {
        m_all = spots;
        m_hz = radio.known ? radio.hz : 0;
        m_lowHz = radio.lowHz;
        m_highHz = radio.highHz;
        m_span = span;
        place();
    }
    void wheel(std::function<void(int)> turned) { m_turned = std::move(turned); }
    void resized(std::function<void()> then) { m_resized = std::move(then); }
    void answers(std::function<void(QString)> said) { m_said = std::move(said); }
    int leftOut() const { return m_leftOut; }
    const QVector<Row>& rows() const { return m_rows; }

protected:
    void resizeEvent(QResizeEvent*) override
    {
        place();
        if (m_resized) { m_resized(); }
    }
    void focusInEvent(QFocusEvent*) override { update(); }
    void focusOutEvent(QFocusEvent*) override { update(); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), colour(Style::kInsetBg, "inset"));
        if (m_hz <= 0) { return; }
        const QColor quiet = colour(Style::kTextSecondary, "text-secondary");
        const QFont digits = Workspace::monoFont(font(), 11);
        p.setFont(digits);
        const double kHz = static_cast<double>(m_hz) / 1e3;
        constexpr int kSteps[] = {1, 2, 5, 10, 25, 50, 100, 250};
        int step = kSteps[0];
        for (const int each : kSteps) {
            step = each;
            if (height() * each / (2.0 * m_span) >= 20) { break; }
        }
        const double here = yOf(static_cast<double>(m_hz));
        // The line of the tuned frequency goes on between the words, through none.
        QRegion clear(rect());
        const auto keepOff = [&clear, here](double left, double y, double wide) {
            if (std::abs(y - here) < kLine / 2.0 + 2) {
                clear -= QRectF(left - 4, y - kLine / 2.0, wide + 8, kLine).toAlignedRect();
            }
        };
        for (double at = std::ceil((kHz - m_span) / step) * step; at < kHz + m_span; at += step) {
            const double y = yOf(at * 1e3);
            p.fillRect(QRectF(0, y, 10, 1), colour(Style::kBorder, "border"));
            p.setPen(quiet);
            const QString mhz = QString::number(at / 1e3, 'f', 3);
            p.drawText(QRectF(14, y - 8, 54, 16), Qt::AlignLeft | Qt::AlignVCenter, mhz);
            keepOff(14, y, p.fontMetrics().horizontalAdvance(mhz));
        }
        for (const Row& row : std::as_const(m_rows)) {
            const RowWords words = wordsOf(row);
            keepOff(kNames, row.line, (words.rest.isEmpty() ? QFontMetrics(nameFont()).horizontalAdvance(words.name)
                                                            : kDetails - kNames + QFontMetrics(detailFont()).horizontalAdvance(words.rest)));
        }
        p.setClipRegion(clear);
        QColor band = QColor::fromString(QLatin1String(kCallColour));
        p.fillRect(QRectF(0, here - 0.5, width(), 1), band);
        band.setAlpha(45);
        if (m_highHz > m_lowHz) {
            // The slice's filter, and never too thin to see.
            const double middle = yOf((m_lowHz + m_highHz) / 2);
            const double tall = std::max(3.0, yOf(m_highHz) - yOf(m_lowHz));
            p.fillRect(QRectF(0, middle - tall / 2, width(), tall), band);
        }
        p.setClipping(false);

        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < m_rows.size(); ++i) {
            const Row& row = m_rows.at(i);
            if (i == m_over || (hasFocus() && lineOf(row.spot) == m_chosen)) {
                QColor under = colour(Style::kAccent, "accent");
                under.setAlpha(60);
                p.fillRect(QRectF(kNames - 4, row.line - kLine / 2.0, width() - kNames + 4, kLine), under);
            }
            p.setPen(QPen(colour(Style::kBorder, "border"), 1));
            p.drawLine(QPointF(70, row.y), QPointF(kNames - 5, row.line));
            const RowWords words = wordsOf(row);
            const QRectF name(kNames, row.line - kLine / 2.0, width() - kNames, kLine);
            p.setFont(nameFont());
            p.setPen(needColour(row.spot.need));
            p.drawText(name, Qt::AlignLeft | Qt::AlignVCenter, words.name);
            p.setFont(detailFont());
            p.setPen(quiet);
            p.drawText(name.adjusted(kDetails - kNames, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, words.rest);
        }
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        const int over = rowAt(event->position());
        if (over != m_over) {
            m_over = over;
            setCursor(over >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        }
    }
    void leaveEvent(QEvent*) override
    {
        m_over = -1;
        update();
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) { return; }
        const int row = rowAt(event->position());
        m_pressed = row >= 0 ? lineOf(m_rows.at(row).spot) : QString();
        m_pressedAt = event->position();
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton || m_hz <= 0 || !rect().contains(event->position().toPoint())) { return; }
        const int row = rowAt(event->position());
        // The spots may have moved in the meantime.
        if ((row >= 0 ? lineOf(m_rows.at(row).spot) : QString()) != m_pressed) { return; }
        if (row >= 0) {
            choose(row);
        } else if ((event->position() - m_pressedAt).manhattanLength() < 4 && m_tune) {
            const double khz = static_cast<double>(m_hz) / 1e3 + (event->position().y() / height() * 2 - 1) * m_span;
            say(m_tune(std::round(khz * 10) * 100)); // To 100 Hz.
        }
    }
    void wheelEvent(QWheelEvent* event) override
    {
        m_wheel += event->angleDelta().y();
        constexpr int kNotch = 120;
        if (std::abs(m_wheel) >= kNotch && m_turned) { m_turned(m_wheel > 0 ? -1 : 1); }
        if (std::abs(m_wheel) >= kNotch) { m_wheel = 0; }
        event->accept();
    }
    void keyPressEvent(QKeyEvent* event) override
    {
        const bool up = event->key() == Qt::Key_Up;
        const auto at = std::find_if(m_rows.cbegin(), m_rows.cend(), [this](const Row& row) { return lineOf(row.spot) == m_chosen; });
        if (up || event->key() == Qt::Key_Down) {
            if (m_rows.isEmpty()) { return; }
            const qsizetype last = m_rows.size() - 1;
            const qsizetype now = at == m_rows.cend() ? (up ? last : 0)
                                                      : std::clamp<qsizetype>(at - m_rows.cbegin() + (up ? -1 : 1), 0, last);
            m_chosen = lineOf(m_rows.at(now).spot);
            update();
        } else if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && at != m_rows.cend()) {
            if (!event->isAutoRepeat()) { choose(static_cast<int>(at - m_rows.cbegin())); }
        } else {
            QWidget::keyPressEvent(event);
        }
    }
    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::ToolTip) {
            const auto* const help = static_cast<QHelpEvent*>(event);
            const int row = rowAt(help->pos());
            if (row >= 0) {
                const RankedSpot& spot = m_rows.at(row).spot;
                const QString words = BandMapPanel::tr("%1  %2 %3\n%4. %5")
                                          .arg(spot.call, spotMhz(spot.hz), spot.mode, spot.country, SpotRanking::words(spot));
                // What a cluster sends is not to be read as a page.
                QToolTip::showText(help->globalPos(), words.toHtmlEscaped().replace(u'\n', QStringLiteral("<br>")), this);
            } else {
                QToolTip::hideText();
            }
            return true;
        }
        return QWidget::event(event);
    }

private:
    double yOf(double hz) const { return height() / 2.0 * (1 + (hz - static_cast<double>(m_hz)) / (m_span * 1e3)); }
    QFont nameFont() const
    {
        QFont out = font();
        out.setPixelSize(13);
        out.setWeight(QFont::DemiBold);
        return out;
    }
    QFont detailFont() const
    {
        QFont out = font();
        out.setPixelSize(11);
        return out;
    }
    // As they fit: the callsign, and the mode and country when there is room.
    struct RowWords {
        QString name;
        QString rest;
    };
    RowWords wordsOf(const Row& row) const
    {
        const bool roomy = width() > kDetails + 30;
        const QString rest = !roomy ? QString()
            : width() > 250         ? row.spot.mode + QStringLiteral("  ") + row.spot.country
                                    : row.spot.mode;
        return {QFontMetrics(nameFont()).elidedText(row.spot.call, Qt::ElideRight, (roomy ? kDetails - 6 : width() - 4) - kNames),
                QFontMetrics(detailFont()).elidedText(rest, Qt::ElideRight, width() - kDetails - 4)};
    }
    void place()
    {
        m_rows.clear();
        m_leftOut = 0;
        m_over = -1;
        if (m_hz > 0) {
            for (const RankedSpot& spot : std::as_const(m_all)) {
                if (std::abs(spot.hz - m_hz) < m_span * 1000LL) { m_rows.append({spot, yOf(static_cast<double>(spot.hz)), 0}); }
            }
            // The best come first. The others are in On the air.
            const qsizetype room = std::max(1, height() / kLine);
            m_leftOut = static_cast<int>(std::max<qsizetype>(0, m_rows.size() - room));
            if (m_leftOut > 0) { m_rows.resize(room); }
            std::stable_sort(m_rows.begin(), m_rows.end(), [](const Row& a, const Row& b) { return a.y < b.y; });
            double next = kLine / 2.0;
            for (Row& row : m_rows) {
                row.line = std::max(row.y, next);
                next = row.line + kLine;
            }
            double most = height() - kLine / 2.0;
            for (auto row = m_rows.rbegin(); row != m_rows.rend(); ++row) {
                row->line = std::min(row->line, most);
                most = row->line - kLine;
            }
        }
        update();
    }
    int rowAt(const QPointF& at) const
    {
        if (at.x() < 66) { return -1; }
        for (int i = 0; i < m_rows.size(); ++i) {
            if (std::abs(m_rows.at(i).line - at.y()) <= kLine / 2.0) { return i; }
        }
        return -1;
    }
    void choose(int row)
    {
        m_chosen = lineOf(m_rows.at(row).spot);
        if (m_go) { say(m_go(m_rows.at(row).spot.index)); }
    }
    void say(const QString& words)
    {
        if (m_said) { m_said(words); }
    }

    const GoToSpot m_go;
    const Tune m_tune;
    std::function<void(int)> m_turned;
    std::function<void(QString)> m_said;
    std::function<void()> m_resized;
    QVector<RankedSpot> m_all;
    QVector<Row> m_rows;
    qint64 m_hz{0};
    double m_lowHz{0}, m_highHz{0}; // The filter's edges.
    int m_span{kUsualSpan};
    int m_leftOut{0};
    int m_over{-1};
    int m_wheel{0};
    QString m_chosen, m_pressed;
    QPointF m_pressedAt;
};

BandMapPanel::BandMapPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, Tune tune, QWidget* parent)
    : LogbookPanel(parent), m_spots(spots), m_contact(contact)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto* row = new QHBoxLayout;
    row->setContentsMargins(8, 5, 8, 5);
    row->setSpacing(4);
    m_words = makeLabel(QStringLiteral("bandMapWords"), 12, Style::kTextSecondary, this);
    m_words->setWordWrap(true);
    row->addWidget(m_words, 1);
    const auto button = [this, row](const QString& name, const QString& words, const QString& tip) {
        QPushButton* const out = makeButton(name, words, this);
        out->setToolTip(tip);
        out->setAccessibleName(tip);
        out->setFixedWidth(28);
        row->addWidget(out);
        return out;
    };
    m_closer = button(QStringLiteral("bandMapCloser"), QStringLiteral("+"), tr("Show less of the band"));
    m_wider = button(QStringLiteral("bandMapWider"), QStringLiteral("−"), tr("Show more of the band"));
    column->addLayout(row);
    m_scale = new Scale(this, std::move(go), std::move(tune));
    column->addWidget(m_scale, 1);

    const auto step = [this](int by) {
        const int now = AppSettings::instance().value(QLatin1String(kSpanKey), kUsualSpan).toInt();
        const auto* const at = std::lower_bound(std::begin(kSpans), std::end(kSpans), now);
        const auto next = std::clamp<qsizetype>(at - std::begin(kSpans) + by, 0, std::ssize(kSpans) - 1);
        setSpan(kSpans[next]);
    };
    connect(m_closer, &QPushButton::clicked, this, [step] { step(-1); });
    connect(m_wider, &QPushButton::clicked, this, [step] { step(1); });
    m_scale->wheel(step);
    m_scale->resized([this] { sayCount(); });
    m_scale->answers([this](const QString& refused) {
        refresh();
        if (!refused.isEmpty()) { setWords(m_words, refused); }
    });
    connect(spots, &LiveSpots::changed, this, &BandMapPanel::refresh);
    connect(contact, &ContactInProgress::changed, this, &BandMapPanel::refresh);
    refresh();
}

QString BandMapPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void BandMapPanel::setSpan(int khz)
{
    AppSettings::instance().setValue(QLatin1String(kSpanKey), khz);
    refresh();
}

void BandMapPanel::refresh()
{
    const int span = std::clamp(AppSettings::instance().value(QLatin1String(kSpanKey), kUsualSpan).toInt(),
                                kSpans[0], kSpans[std::size(kSpans) - 1]);
    m_scale->put(m_spots->spots(), m_contact->radio(), span);
    m_closer->setEnabled(span > kSpans[0]);
    m_wider->setEnabled(span < kSpans[std::size(kSpans) - 1]);
    sayCount();
}

void BandMapPanel::sayCount()
{
    const auto many = m_scale->rows().size();
    QString words = many == 1 ? tr("1 callsign") : tr("%1 callsigns").arg(many);
    if (m_scale->leftOut() > 0) { words = tr("%1, %2 more in On the air").arg(words).arg(m_scale->leftOut()); }
    const QString problem = m_spots->problem();
    setWords(m_words, !m_contact->radio().known ? tr("Connect a radio to see the band around it.") : problem.isEmpty() ? words : problem);
}

std::optional<QPoint> BandMapPanel::placeOf(const QString& call) const
{
    for (const Scale::Row& row : m_scale->rows()) {
        if (row.spot.call == call) { return m_scale->mapTo(this, QPoint(kNames + 10, qRound(row.line))); }
    }
    return std::nullopt;
}

} // namespace NereusSDR
