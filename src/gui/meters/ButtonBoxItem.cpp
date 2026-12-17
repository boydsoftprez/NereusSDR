// =================================================================
// src/gui/meters/ButtonBoxItem.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-16 - A button whose buttonIconName is set draws that app icon,
//                 scaled to the button, in place of its caption, over a
//                 halo when buttonIconGlow names a colour. Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Colours at their defaults follow the workspace look when
//                 drawn (ItemColourLook.h); saved colours are unchanged.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Screenshot fix: a placeholder button (placeholderReason)
//                 is dimmed, never highlights and never acts; a click
//                 says why. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Fade on RX / TX: a faded grid is drawn under the animated
//                 veil instead of being skipped; clicks stay guarded.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-04 — Contain marked stack button ink in its allocated row by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 — Fit transient container stack grids without changing legacy
//                 geometry by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 — Preserve button-grid float precision and omit nonfinite
//                 transient cells by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Invalidate cached interaction frames by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-03 — Responsive object text and measured role fitting by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Bounded container single-control viewport sizing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-24 - R-R3-49 / R-R3-21: a button hidden until its feature is
//                 built (the saved visibility untouched), and an unavailable
//                 button whose click says why. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-10-25 - Saves and restores the grid styling (border, margin,
//                 corner radius, height ratio, fade on RX/TX) after the
//                 older fields. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-25 - Grids of more than 32 buttons: each button's grid
//                 position is cached, and a single control is one shown
//                 button rather than one mask bit. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - The fade click guard and a shown button's rectangle are
//                 open to a subclass (other buttons' reorder drag).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - columnRange (NereusSDR's range unless the grid type gives
//                 its own) and new grids get Thetis's 3 columns. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// Modification history (NereusSDR):
//   2026-10-12 - Apply the approved workspace-only 11 px text minimum.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/AppIcon.h"
#include "ButtonBoxItem.h"
#include "ItemColourLook.h"
#include "ResponsiveText.h"

#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QMouseEvent>
#include <QtMath>
#include <QVariant>
#include <algorithm>
#include <cmath>

namespace NereusSDR {
namespace {
// The alpha an unavailable button's text, and a placeholder's body, take.
constexpr int kPlaceholderAlpha = 80;
// NereusSDR-original: an icon drawn in place of a caption fills this share
// of the button's shorter side.
constexpr qreal kIconFraction = 0.9;
// The glow behind such an icon: where (as a share of its radius) it is still
// full strength, and how much darker it is at the button's corners.
// The centre is lighter than the icon so it stands out against the light.
constexpr qreal kIconGlowSolid = 0.22;
constexpr int kIconGlowCoreLighter = 118;
constexpr int kIconGlowEdgeDarker = 450;
bool hasFiniteButtonGeometry(const QRectF& rect)
{
    return std::isfinite(rect.x()) && std::isfinite(rect.y())
        && std::isfinite(rect.width()) && std::isfinite(rect.height())
        && std::isfinite(rect.right()) && std::isfinite(rect.bottom());
}
}

ButtonBoxItem::ButtonBoxItem(QObject* parent)
    : MeterItem(parent)
{
    // From Thetis clsButtonBox: 100ms click highlight timer (AutoReset=false)
    m_clickTimer.setSingleShot(true);
    m_clickTimer.setInterval(100);
    connect(&m_clickTimer, &QTimer::timeout, this, [this]() {
        m_clickedIndex = -1;
        m_interactionDirty = true;
    });
}

ButtonBoxItem::~ButtonBoxItem() = default;

std::pair<int, int> ButtonBoxItem::columnRange() const
{
    return {kDefaultMinColumns, kDefaultMaxColumns};
}

void ButtonBoxItem::applyNewItemDefaults()
{
    MeterItem::applyNewItemDefaults();
    // From Thetis MeterManager.cs:25390 [v2.10.3.15] (and its twins at
    // :25462, :25563, :25628, :25664, :25700)
    setColumns(kNewGridColumns);
}

int ButtonBoxItem::checkedButtonCount() const
{
    int checked = 0;
    for (int i = 0; i < m_buttonCount && i < m_buttons.size(); ++i) {
        if (m_buttons[i].visible) { ++checked; }
    }
    return checked;
}

bool ButtonBoxItem::advanceMeter(qint64 monotonicMs)
{
    Q_UNUSED(monotonicMs);
    const bool changed = m_interactionDirty;
    m_interactionDirty = false;
    return changed;
}

void ButtonBoxItem::setButtonCount(int count)
{
    m_buttonCount = count;
    m_buttons.resize(count);
    m_shownDirty = true;
}

ButtonBoxItem::ButtonState& ButtonBoxItem::button(int index)
{
    // The caller may change the button's visibility through the reference.
    m_shownDirty = true;
    return m_buttons[index];
}

const ButtonBoxItem::ButtonState& ButtonBoxItem::button(int index) const
{
    return m_buttons[index];
}

void ButtonBoxItem::setVisibleBits(uint32_t bits)
{
    m_visibleBits = bits;
    for (int i = 0; i < m_buttonCount && i < 32; ++i) {
        m_buttons[i].visible = (bits >> i) & 1;
    }
    m_shownDirty = true;
}

void ButtonBoxItem::setButtonHiddenUntilBuilt(int index, bool hidden)
{
    if (index < 0 || index >= m_buttonCount) { return; }
    m_buttons[index].hiddenUntilBuilt = hidden;
    m_shownDirty = true;
}

bool ButtonBoxItem::isButtonShown(int index) const
{
    if (index < 0 || index >= m_buttonCount || index >= m_buttons.size()) { return false; }
    return m_buttons[index].visible && !m_buttons[index].hiddenUntilBuilt;
}

int ButtonBoxItem::shownButtonCount() const
{
    ensureShownLayout();
    return m_shownCount;
}

void ButtonBoxItem::ensureShownLayout() const
{
    if (!m_shownDirty && m_shownOrdinal.size() == m_buttonCount) { return; }
    m_shownOrdinal.resize(m_buttonCount);
    int shown = 0;
    for (int i = 0; i < m_buttonCount; ++i) {
        m_shownOrdinal[i] = isButtonShown(i) ? shown++ : -1;
    }
    m_shownCount = shown;
    m_shownDirty = false;
}

void ButtonBoxItem::setButtonAvailable(int index, bool available, const QString& reason)
{
    if (index < 0 || index >= m_buttonCount) { return; }
    m_buttons[index].enabled = available;
    m_buttons[index].unavailableReason = available ? QString() : reason;
}

void ButtonBoxItem::setAllButtonsAvailable(bool available, const QString& reason)
{
    for (int i = 0; i < m_buttonCount; ++i) {
        setButtonAvailable(i, available, reason);
    }
}

bool ButtonBoxItem::isButtonAvailable(int index) const
{
    if (index < 0 || index >= m_buttonCount) { return false; }
    return m_buttons[index].enabled && m_buttons[index].placeholderReason.isEmpty();
}

QString ButtonBoxItem::buttonUnavailableReason(int index) const
{
    if (index < 0 || index >= m_buttonCount) { return QString(); }
    if (!m_buttons[index].placeholderReason.isEmpty()) {
        return m_buttons[index].placeholderReason;
    }
    return m_buttons[index].unavailableReason;
}

void ButtonBoxItem::setupButton(int index, const QString& text, const QColor& onColour)
{
    if (index < 0 || index >= m_buttonCount) { return; }
    m_buttons[index].text = text;
    if (onColour.isValid()) {
        m_buttons[index].onColour = onColour;
    }
}

// ============================================================================
// Layout — from Thetis clsButtonBox size calculation
// ============================================================================

QRectF ButtonBoxItem::buttonRect(int index, const QRectF& area) const
{
    if (m_columns <= 0) { return {}; }

    // Count visible buttons up to this index to determine grid position
    // (cached: an other-buttons grid has 384 slots).
    ensureShownLayout();
    int visIndex = 0;
    if (index >= 0 && index < m_shownOrdinal.size() && m_shownOrdinal[index] >= 0) {
        visIndex = m_shownOrdinal[index];
    } else {
        for (int i = 0; i < index && i < m_shownOrdinal.size(); ++i) {
            if (m_shownOrdinal[i] >= 0) { ++visIndex; }
        }
    }

    const int col = visIndex % m_columns;
    const int row = visIndex / m_columns;

    // From Thetis: button_width = ((1 - 0.04) / columns) - margin - border
    const float pad = 0.04f;
    const float cellW = (area.width() * (1.0f - pad)) / m_columns;
    // Reference: Thetis MeterManager.cs:39027-39042 [v2.10.3.15] lays out
    // native cells against available width and height. NereusSDR-original:
    // only a supported single OTHERBTNS cell marked by
    // the container factory/editor fits its viewport. Legacy groups retain
    // the upstream aspect ratio. Paint and hit testing share this rectangle.
    // One shown button (an other-buttons grid holds more than one mask).
    const bool singleControl = m_columns == 1 && m_shownCount == 1
        && property("containerSingleControl").toBool();
    // NereusSDR-original stack exception: keep saved legacy ratios intact,
    // and fit all actually shown rows only inside an explicitly marked stack.
    const bool stackGrid=!singleControl && property("containerStackGrid").toBool();
    int rows=1;
    if (stackGrid) {
        const int shown=m_shownCount;
        rows=qMax(1,shown/m_columns+int(shown%m_columns!=0));
    }
    // Keep the legacy float product and the existing viewport narrowing;
    // both selected arms stay float without a needless qreal round trip.
    const float cellH = stackGrid
        ? static_cast<float>(area.height() * (1.0f - pad) / rows) : singleControl
        ? static_cast<float>(area.height() * (1.0f - pad)) : cellW * m_heightRatio;
    // The vertical margin scales with the cell, not with the whole grid.
    // A wide box (four amplifier buttons in a short row) otherwise spends
    // almost the whole cell height on the left/right margin and leaves a
    // few-pixel-tall button whose caption is clipped.
    const float marginRef = stackGrid ? area.height() / rows
        : singleControl ? area.height() : cellW;
    const float bw = cellW - (m_margin + m_borderWidth) * area.width();
    const float bh = cellH - (m_margin + m_borderWidth) * marginRef;

    const float xOff = area.x() + (pad / 2.0f) * area.width();
    const float yOff = area.y() + (pad / 2.0f) * area.height();

    return QRectF(
        xOff + col * cellW + (m_margin * area.width() / 2.0f),
        yOff + row * cellH + (m_margin * marginRef / 2.0f),
        bw, bh
    );
}

int ButtonBoxItem::buttonAt(const QPointF& pos, int widgetW, int widgetH) const
{
    const QRectF area = pixelRect(widgetW, widgetH);
    for (int i = 0; i < m_buttonCount; ++i) {
        if (isButtonShown(i)) {
            const QRectF rect = buttonRect(i, area);
            if (hasFiniteButtonGeometry(rect) && rect.contains(pos)) {
                return i;
            }
        }
    }
    return -1;
}

// ============================================================================
// Painting
// ============================================================================

void ButtonBoxItem::paint(QPainter& p, int widgetW, int widgetH)
{
    // Fade on RX / TX: the grid is drawn and MeterWidget dims it with the
    // fade veil (Thetis covers its grids rather than skipping them); the
    // click guard below (handleMousePress) still applies.

    const QRectF area = pixelRect(widgetW, widgetH);
    // NereusSDR-original: wide outlines must not bleed into neighboring stack
    // rows sharing this painter. Keep the caller's clip and restore it afterward.
    const bool stackGrid=property("containerStackGrid").toBool();
    if (stackGrid) { p.save(); p.setClipRect(area,Qt::IntersectClip); }
    p.setRenderHint(QPainter::Antialiasing, true);

    for (int i = 0; i < m_buttonCount; ++i) {
        if (!isButtonShown(i)) { continue; }
        const QRectF rect = buttonRect(i, area);
        if (!hasFiniteButtonGeometry(rect)) { continue; }
        paintButton(p, i, rect);
    }
    if (stackGrid) { p.restore(); }
}

void ButtonBoxItem::paintButton(QPainter& p, int index, const QRectF& rect)
{
    const ButtonState& btn = m_buttons[index];
    const bool placeholder = !btn.placeholderReason.isEmpty();

    // Determine fill color: clicked > hovered > on/off
    QColor fill;
    if (index == m_clickedIndex && !placeholder) {
        fill = ItemColourLook::effective("ButtonBox.clickColour", btn.clickColour, this);
    } else if (index == m_hoveredIndex && !placeholder) {
        fill = ItemColourLook::effective("ButtonBox.hoverColour", btn.hoverColour, this);
    } else {
        fill = btn.on ? ItemColourLook::effective("ButtonBox.onColour", btn.onColour, this) : ItemColourLook::effective("ButtonBox.fillColour", btn.fillColour, this);
    }

    // Button body; a placeholder's is dimmed as an unavailable button's
    // text is.
    QColor border = ItemColourLook::effective("ButtonBox.borderColour", btn.borderColour, this);
    if (placeholder) {
        fill.setAlpha(kPlaceholderAlpha);
        border.setAlpha(kPlaceholderAlpha);
    }
    const float r = m_cornerRadius;
    p.setPen(QPen(border, m_borderWidth * rect.width()));
    p.setBrush(fill);
    p.drawRoundedRect(rect, r, r);

    // Indicator (if button is "on")
    if (btn.on) {
        paintIndicator(p, index, rect);
    }

    // NereusSDR-original: an icon in place of the caption, as large as the
    // button allows, dimmed as an unavailable button's caption is.
    const QString iconName = buttonIconName(index);
    if (!iconName.isEmpty()) {
        const int side = static_cast<int>(qMin(rect.width(), rect.height()) * kIconFraction);
        if (side > 0) {
            const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
            const QPixmap pixmap = AppIcon::pixmap(iconName, side, dpr);
            QRectF target(0, 0, side, side);
            target.moveCenter(rect.center());
            const QColor glow = buttonIconGlow(index);
            if (glow.isValid() && !placeholder) {
                // The halo fills the button out to its corners, darkening
                // there (never fading into the fill, whose colour would mix
                // in), kept inside the button's rounded shape.
                const qreal radius = std::hypot(rect.width(), rect.height()) / 2.0;
                QRadialGradient halo(rect.center(), radius);
                halo.setColorAt(0.0, glow.lighter(kIconGlowCoreLighter));
                halo.setColorAt(kIconGlowSolid, glow.lighter(kIconGlowCoreLighter));
                halo.setColorAt(1.0, glow.darker(kIconGlowEdgeDarker));
                QPainterPath shape;
                shape.addRoundedRect(rect, m_cornerRadius, m_cornerRadius);
                p.save();
                p.setPen(Qt::NoPen);
                p.setBrush(halo);
                p.drawPath(shape);
                p.restore();
            }
            const qreal opacity = p.opacity();
            if (!btn.enabled || placeholder) {
                p.setOpacity(opacity * kPlaceholderAlpha / 255.0);
            }
            p.drawPixmap(target, pixmap, QRectF(pixmap.rect()));
            p.setOpacity(opacity);
        }
        return;
    }

    // Text
    if (!btn.text.isEmpty()) {
        QColor textCol = btn.on && btn.indicatorType == IndicatorType::TextIconColour
                             ? ItemColourLook::effective("ButtonBox.onColour", btn.onColour, this) : ItemColourLook::effective("ButtonBox.textColour", btn.textColour, this);
        if (!btn.enabled || placeholder) {
            textCol.setAlpha(kPlaceholderAlpha);
        }
        QFont font = WorkspacePreview::readableFont(p.font(), p.device());
        const float textScale = std::clamp(m_textScale, 0.10f, 1.00f);
        font.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(8, static_cast<int>(rect.height() * textScale))));
        font.setBold(true);
        font=fitObjectText(font,font.pixelSize(),btn.text,rect,false,Qt::TextSingleLine,p.device());
        p.setFont(font);
        p.setPen(textCol);
        p.drawText(rect, Qt::AlignCenter, btn.text);
    }
}

QString ButtonBoxItem::buttonIconName(int /*index*/) const
{
    return {};
}

QColor ButtonBoxItem::buttonIconGlow(int /*index*/) const
{
    return {};
}

void ButtonBoxItem::paintIndicator(QPainter& p, int index, const QRectF& rect)
{
    const ButtonState& btn = m_buttons[index];
    if (btn.indicatorType == IndicatorType::TextIconColour) { return; }

    const float iw = btn.indicatorWidth * rect.width();
    p.setPen(Qt::NoPen);
    p.setBrush(ItemColourLook::effective("ButtonBox.onColour", btn.onColour, this));

    switch (btn.indicatorType) {
    case IndicatorType::Ring:
        p.setPen(QPen(ItemColourLook::effective("ButtonBox.onColour", btn.onColour, this), iw));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(rect.adjusted(iw/2, iw/2, -iw/2, -iw/2),
                          m_cornerRadius, m_cornerRadius);
        break;
    case IndicatorType::BarLeft:
        p.drawRect(QRectF(rect.left(), rect.top(), iw, rect.height()));
        break;
    case IndicatorType::BarRight:
        p.drawRect(QRectF(rect.right() - iw, rect.top(), iw, rect.height()));
        break;
    case IndicatorType::BarBottom:
        p.drawRect(QRectF(rect.left(), rect.bottom() - iw, rect.width(), iw));
        break;
    case IndicatorType::BarTop:
        p.drawRect(QRectF(rect.left(), rect.top(), rect.width(), iw));
        break;
    case IndicatorType::DotLeft:
        p.drawEllipse(QPointF(rect.left() + iw, rect.center().y()), iw, iw);
        break;
    case IndicatorType::DotRight:
        p.drawEllipse(QPointF(rect.right() - iw, rect.center().y()), iw, iw);
        break;
    case IndicatorType::DotBottom:
        p.drawEllipse(QPointF(rect.center().x(), rect.bottom() - iw), iw, iw);
        break;
    case IndicatorType::DotTop:
        p.drawEllipse(QPointF(rect.center().x(), rect.top() + iw), iw, iw);
        break;
    case IndicatorType::DotTopLeft:
        p.drawEllipse(QPointF(rect.left() + iw*2, rect.top() + iw*2), iw, iw);
        break;
    case IndicatorType::DotTopRight:
        p.drawEllipse(QPointF(rect.right() - iw*2, rect.top() + iw*2), iw, iw);
        break;
    case IndicatorType::DotBottomLeft:
        p.drawEllipse(QPointF(rect.left() + iw*2, rect.bottom() - iw*2), iw, iw);
        break;
    case IndicatorType::DotBottomRight:
        p.drawEllipse(QPointF(rect.right() - iw*2, rect.bottom() - iw*2), iw, iw);
        break;
    default:
        break;
    }
}

// ============================================================================
// Mouse Interaction
// ============================================================================

bool ButtonBoxItem::inputFaded() const
{
    return (m_fadeOnTx && m_transmitting) || (m_fadeOnRx && !m_transmitting);
}

QRectF ButtonBoxItem::shownButtonRect(int index, int widgetW, int widgetH) const
{
    return buttonRect(index, pixelRect(widgetW, widgetH));
}

bool ButtonBoxItem::handleMousePress(QMouseEvent* event, int widgetW, int widgetH)
{
    if (inputFaded()) { return false; }

    const int idx = buttonAt(event->position(), widgetW, widgetH);
    if (idx < 0) { return false; }
    if (!isButtonAvailable(idx)) {
        // R-R3-21: an unavailable button takes the click (so nothing
        // beneath it acts) and says why on release; it changes nothing.
        m_unavailablePressedIndex = idx;
        return true;
    }

    // From Thetis: setupClick(false) — immediate click highlight
    m_clickedIndex = idx;
    return true;
}

bool ButtonBoxItem::handleMouseRelease(QMouseEvent* event, int widgetW, int widgetH)
{
    if (m_unavailablePressedIndex >= 0) {
        const int pressed = m_unavailablePressedIndex;
        m_unavailablePressedIndex = -1;
        if (buttonAt(event->position(), widgetW, widgetH) == pressed
            && pressed < m_buttons.size() && !isButtonAvailable(pressed)) {
            emit unavailableButtonClicked(pressed, buttonUnavailableReason(pressed));
        }
        return true;
    }
    if (m_clickedIndex < 0) { return false; }

    const int idx = buttonAt(event->position(), widgetW, widgetH);

    // From Thetis: setupClick(true) — start 100ms timer to clear highlight
    m_clickTimer.start();

    if (idx == m_clickedIndex && idx >= 0) {
        emit buttonClicked(idx, event->button());
    }
    return true;
}

bool ButtonBoxItem::handleMouseMove(QMouseEvent* event, int widgetW, int widgetH)
{
    const int idx = buttonAt(event->position(), widgetW, widgetH);
    if (idx != m_hoveredIndex) {
        m_hoveredIndex = idx;
        return true;  // needs repaint
    }
    return false;
}

// ============================================================================
// Serialization
// ============================================================================

QString ButtonBoxItem::serializeGridStyle() const
{
    return QStringLiteral("|%1|%2|%3|%4|%5|%6")
        .arg(static_cast<double>(m_borderWidth))
        .arg(static_cast<double>(m_margin))
        .arg(static_cast<double>(m_cornerRadius))
        .arg(static_cast<double>(m_heightRatio))
        .arg(m_fadeOnRx ? 1 : 0)
        .arg(m_fadeOnTx ? 1 : 0);
}

void ButtonBoxItem::deserializeGridStyle(const QStringList& parts, int first)
{
    // Sizes are never negative; a zero height ratio would leave no rows.
    const auto readSize = [&](int index, float& value, bool allowZero) {
        if (index >= parts.size()) { return; }
        bool ok = false;
        const float parsed = parts[index].toFloat(&ok);
        if (ok && std::isfinite(parsed) && (allowZero ? parsed >= 0.0f : parsed > 0.0f)) {
            value = parsed;
        }
    };
    const auto readFlag = [&](int index, bool& value) {
        if (index >= parts.size()) { return; }
        bool ok = false;
        const int parsed = parts[index].toInt(&ok);
        if (ok) { value = parsed != 0; }
    };
    readSize(first, m_borderWidth, true);
    readSize(first + 1, m_margin, true);
    readSize(first + 2, m_cornerRadius, true);
    readSize(first + 3, m_heightRatio, false);
    readFlag(first + 4, m_fadeOnRx);
    readFlag(first + 5, m_fadeOnTx);
}

QString ButtonBoxItem::serialize() const
{
    // Base fields handled by subclasses who prepend their type tag
    return QString();
}

bool ButtonBoxItem::deserialize(const QString& data)
{
    Q_UNUSED(data);
    return false;
}

} // namespace NereusSDR
