// =================================================================
// src/gui/containers/ButtonColours.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See ButtonColours.h.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "gui/containers/ButtonColours.h"

#include "gui/meters/NereusButtonFace.h"

#include <QAbstractButton>
#include <QChildEvent>
#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QTimer>
#include <QVariant>
#include <QWidget>

namespace NereusSDR::ButtonColours {

namespace {

constexpr const char* kOpen = "/*nereus-button-colours*/";
constexpr const char* kClose = "/*end-nereus-button-colours*/";
// The block a button carries, and the set a root hands to buttons added later.
constexpr const char* kBlockProperty = "_bcBlock";
constexpr const char* kRootBlockProperty = "_bcRootBlock";
constexpr const char* kBusy = "_bcBusy";
constexpr const char* kWatched = "_bcWatched";

QColor configColour(const QJsonObject& config, const char* key)
{
    const QJsonValue value = config.value(QLatin1String(key));
    return value.isString() ? QColor(value.toString()) : QColor();
}

QString fill(const QColor& top, const QColor& bottom)
{
    if (top.isValid() && bottom.isValid()) {
        return QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2)")
            .arg(top.name(QColor::HexRgb), bottom.name(QColor::HexRgb));
    }
    return (top.isValid() ? top : bottom).name(QColor::HexRgb);
}

QString stripped(const QString& sheet)
{
    const qsizetype open = sheet.indexOf(QLatin1String(kOpen));
    if (open < 0) { return sheet; }
    const qsizetype close = sheet.indexOf(QLatin1String(kClose), open);
    if (close < 0) { return sheet.left(open); }
    return sheet.left(open) + sheet.mid(close + qsizetype(qstrlen(kClose)));
}

void applyToButton(QWidget* button, const QString& colours)
{
    if (!button || button->property(kBusy).toBool()) { return; }
    const QString current = button->styleSheet();
    const QString want = stripped(current) + colours;
    button->setProperty(kBlockProperty, colours);
    if (want != current) {
        button->setProperty(kBusy, true);
        button->setStyleSheet(want);
        button->setProperty(kBusy, false);
    }
}

void applyToTree(QWidget* root, const QString& colours);

// Puts the block back when a button's own code restyles it (it replaces the
// whole sheet), and colours a button added to a coloured item later.
// Queued: setting a sheet from inside its own change event would recurse.
class Watcher : public QObject {
public:
    static Watcher& instance()
    {
        static Watcher* watcher = [] {
            auto* w = new Watcher;
            w->moveToThread(QCoreApplication::instance()->thread());
            return w;
        }();
        return *watcher;
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (!widget || widget->property(kBusy).toBool()) {
            return QObject::eventFilter(watched, event);
        }
        switch (event->type()) {
        case QEvent::StyleChange:
        case QEvent::FontChange: {
            const QString colours = widget->property(kBlockProperty).toString();
            if (!colours.isEmpty() && !widget->styleSheet().endsWith(colours)) {
                const QPointer<QWidget> guarded(widget);
                QTimer::singleShot(0, widget, [guarded] {
                    if (guarded) { applyToButton(guarded, guarded->property(kBlockProperty).toString()); }
                });
            }
            break;
        }
        case QEvent::ChildAdded: {
            const QString colours = widget->property(kRootBlockProperty).toString();
            auto* child = qobject_cast<QWidget*>(static_cast<QChildEvent*>(event)->child());
            if (!colours.isEmpty() && child) {
                const QPointer<QWidget> guarded(child);
                const QPointer<QWidget> root(widget);
                QTimer::singleShot(0, widget, [guarded, root] {
                    if (guarded && root) {
                        applyToTree(guarded, root->property(kRootBlockProperty).toString());
                    }
                });
            }
            break;
        }
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }
};

void watch(QWidget* widget)
{
    if (!widget->property(kWatched).toBool()) {
        widget->installEventFilter(&Watcher::instance());
        widget->setProperty(kWatched, true);
    }
}

void applyToTree(QWidget* root, const QString& colours)
{
    QList<QWidget*> all{root};
    all += root->findChildren<QWidget*>();
    for (QWidget* w : all) {
        if (qobject_cast<QAbstractButton*>(w)) {
            applyToButton(w, colours);
            if (!colours.isEmpty()) { watch(w); }
        } else if (w->property(kRootBlockProperty).isValid() || !colours.isEmpty()) {
            // A container of buttons: buttons added to it later are coloured.
            w->setProperty(kRootBlockProperty, colours);
            if (!colours.isEmpty()) { watch(w); }
        }
    }
}

} // namespace

Set fromConfig(const QJsonObject& config)
{
    Set set;
    set.text = configColour(config, "buttonText");
    set.restingTop = configColour(config, "backgroundTop");
    set.restingBottom = configColour(config, "backgroundBottom");
    set.selectedTop = configColour(config, "selectedTop");
    set.selectedBottom = configColour(config, "selectedBottom");
    return set;
}

QVector<ContentProperty> properties()
{
    const auto colour = [](const char* key, const QString& label, const char* hex) {
        ContentProperty property;
        property.key = QLatin1String(key);
        property.label = label;
        property.kind = ContentProperty::Kind::Color;
        property.defaultValue = QString::fromLatin1(hex);
        return property;
    };
    return {colour("buttonText", QStringLiteral("Button text"), NereusButtonFace::kText),
            colour("backgroundTop", QStringLiteral("Background top"), NereusButtonFace::kRestingTop),
            colour("backgroundBottom", QStringLiteral("Background bottom"), NereusButtonFace::kRestingBottom),
            colour("selectedTop", QStringLiteral("Selected top"), NereusButtonFace::kSelectedTop),
            colour("selectedBottom", QStringLiteral("Selected bottom"), NereusButtonFace::kSelectedBottom)};
}

QString block(const Set& colours)
{
    if (colours.isEmpty()) { return {}; }
    QString rules;
    QString resting;
    if (colours.restingTop.isValid() || colours.restingBottom.isValid()) {
        resting += QStringLiteral(" background: %1;").arg(fill(colours.restingTop, colours.restingBottom));
    }
    if (colours.text.isValid()) {
        resting += QStringLiteral(" color: %1;").arg(colours.text.name(QColor::HexRgb));
    }
    if (!resting.isEmpty()) {
        rules += QStringLiteral(" QPushButton, QToolButton {%1 }").arg(resting);
    }
    if (colours.selectedTop.isValid() || colours.selectedBottom.isValid()) {
        rules += QStringLiteral(" QPushButton:checked, QToolButton:checked { background: %1; }")
                     .arg(fill(colours.selectedTop, colours.selectedBottom));
    }
    return QLatin1String(kOpen) + rules + QLatin1Char(' ') + QLatin1String(kClose);
}

void apply(QWidget* root, const Set& colours)
{
    if (!root) { return; }
    const QString colourBlock = block(colours);
    // Nothing to take off a tree that was never coloured.
    if (colourBlock.isEmpty() && !root->property(kRootBlockProperty).isValid()
        && !root->property(kBlockProperty).isValid()) {
        return;
    }
    root->setProperty(kRootBlockProperty, colourBlock);
    applyToTree(root, colourBlock);
}

} // namespace NereusSDR::ButtonColours
