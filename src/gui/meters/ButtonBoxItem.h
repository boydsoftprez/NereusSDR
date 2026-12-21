#pragma once

// =================================================================
// src/gui/meters/ButtonBoxItem.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-16 - buttonIconName: a subclass may draw an app icon in place
//                 of a button's caption, with a glow (buttonIconGlow). Brian Sutton (W4KZO), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-26 - Screenshot fix: placeholderReason, a button that only
//                 keeps its place in a fixed layout is drawn dimmed and
//                 never acts; a click says why. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fade on RX / TX: the fade accessors and setTransmitting
//                 override MeterItem's, so a faded grid gets the animated
//                 veil; clicks stay guarded. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-22 - Button faces can be painted by a subclass. Brian Sutton,
//                 AI-assisted via xAI Grok.
//   2026-10-03 — Consume transient interaction dirtiness by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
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
//                 position is cached, and a subclass may read the
//                 visibility mask its own way. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - The fade click guard and a shown button's rectangle are
//                 open to a subclass (other buttons' reorder drag).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Each grid type has its column range (columnRange, the
//                 editor clamps to it), and new grids get Thetis's 3
//                 columns. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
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

#include "MeterItem.h"
#include "gui/NereusGuiExport.h"

#include <QColor>
#include <QFont>
#include <QStringList>
#include <QTimer>
#include <QVector>

#include <utility>

class QMouseEvent;

namespace NereusSDR {

// Shared base for all button grid items.
// Ported from Thetis clsButtonBox (MeterManager.cs:12307+).
// Handles configurable grid layout, rounded rect buttons, 3-state colors,
// indicator system, icon support, click highlight timer.
class NEREUS_GUI_EXPORT ButtonBoxItem : public MeterItem {
    Q_OBJECT

public:
    // From Thetis MeterManager.cs:12309-12327 IndicatorType enum
    enum class IndicatorType {
        Ring, BarLeft, BarRight, BarBottom, BarTop,
        DotLeft, DotRight, DotBottom, DotTop,
        DotTopLeft, DotTopRight, DotBottomLeft, DotBottomRight,
        TextIconColour
    };

    explicit ButtonBoxItem(QObject* parent = nullptr);
    ~ButtonBoxItem() override;

    // Grid configuration
    void setColumns(int cols) { m_columns = cols; }
    int columns() const { return m_columns; }

    // The column counts this grid type offers, {minimum, maximum}. Each grid
    // type gives its Thetis range; the editor clamps to it. A saved grid
    // keeps its count until it is edited.
    virtual std::pair<int, int> columnRange() const;

    // New grids get Thetis's column count (kNewGridColumns).
    void applyNewItemDefaults() override;

    // From Thetis MeterManager.cs:25390, :25462, :25563, :25628, :25664,
    // :25700 [v2.10.3.15]: every new band, mode, filter, antenna, tune step
    // and other buttons grid is made with bb.Columns = 3.
    static constexpr int kNewGridColumns = 3;
    // NereusSDR: the editor's range for a grid type that gives none.
    static constexpr int kDefaultMinColumns = 1;
    static constexpr int kDefaultMaxColumns = 32;

    void setBorderWidth(float w) { m_borderWidth = w; }
    float borderWidth() const { return m_borderWidth; }

    void setMargin(float m) { m_margin = m; }
    float margin() const { return m_margin; }

    void setCornerRadius(float r) { m_cornerRadius = r; }
    float cornerRadius() const { return m_cornerRadius; }

    void setHeightRatio(float r) { m_heightRatio = r; }
    float heightRatio() const { return m_heightRatio; }

    // Caption height as a fraction of the button cell height.  0.40 is the
    // long-standing default; the editor offers 10-100 %.
    void setTextScale(float s) { m_textScale = s; m_textScaleExplicit = true; }
    float textScale() const { return m_textScale; }
    bool hasExplicitTextScale() const { return m_textScaleExplicit; }

    // Button count
    int buttonCount() const { return m_buttonCount; }

    // Per-button state
    struct ButtonState {
        QString text;
        QColor fillColour{0x1a, 0x2a, 0x3a};       // STYLEGUIDE button base
        QColor hoverColour{0x20, 0x40, 0x60};       // STYLEGUIDE button hover
        QColor clickColour{0x00, 0xb4, 0xd8};       // STYLEGUIDE accent
        QColor borderColour{0x20, 0x50, 0x70};      // STYLEGUIDE border
        QColor onColour{0x00, 0x70, 0xc0};          // STYLEGUIDE blue active bg
        QColor offColour{0x1a, 0x2a, 0x3a};
        QColor textColour{0xc8, 0xd8, 0xe8};        // STYLEGUIDE primary text
        IndicatorType indicatorType{IndicatorType::Ring};
        float indicatorWidth{0.005f};
        bool on{false};
        bool visible{true};   // the saved choice (visibleBits)
        bool enabled{true};
        // R-R3-49: not drawn while its feature is not built. Separate from
        // `visible` so a hidden button never changes the saved visibility.
        bool hiddenUntilBuilt{false};
        // R-R3-21: why an unavailable button (enabled false) does nothing,
        // in plain words; shown when it is clicked.
        QString unavailableReason;
        // A button that only keeps its place in a fixed layout (no label,
        // nothing to do): always unavailable, drawn dimmed, and a click
        // says this. Kept apart from `enabled`, so making the whole grid
        // available never wakes it.
        QString placeholderReason;
    };

    void setButtonCount(int count);
    ButtonState& button(int index);
    const ButtonState& button(int index) const;

    // Visibility bitmask (from Thetis clsButtonBox _visible_bits) of
    // buttons 0-31. A grid of more buttons (OtherButtonItem) keeps the
    // visibility of the rest itself and reads the mask its own way.
    virtual void setVisibleBits(uint32_t bits);
    uint32_t visibleBits() const { return m_visibleBits; }

    // R-R3-49: hide a button whose feature is not built, at layout time.
    // The saved visibility (visibleBits) is untouched.
    void setButtonHiddenUntilBuilt(int index, bool hidden);
    // Drawn and clickable: saved visible and not hidden until built.
    bool isButtonShown(int index) const;
    // How many buttons are drawn. Cached with each button's grid position,
    // so a large grid does not recount for every button it lays out.
    int shownButtonCount() const;

    // R-R3-21: an unavailable button is dimmed, a click on it changes
    // nothing and emits unavailableButtonClicked with the reason. A
    // placeholder (ButtonState::placeholderReason) is never available, and
    // its reason is the placeholder's.
    void setButtonAvailable(int index, bool available, const QString& reason = QString());
    void setAllButtonsAvailable(bool available, const QString& reason = QString());
    bool isButtonAvailable(int index) const;
    QString buttonUnavailableReason(int index) const;

    // FadeOnRx/FadeOnTx (from Thetis clsButtonBox)
    // The record holds the flags (MeterItem's fade reads them through these
    // overrides), so the entry context never saves them.
    void setFadeOnRx(bool v) override { m_fadeOnRx = v; }
    bool fadeOnRx() const override { return m_fadeOnRx; }
    void setFadeOnTx(bool v) override { m_fadeOnTx = v; }
    bool fadeOnTx() const override { return m_fadeOnTx; }
    bool hasExplicitFade() const override { return false; }

    void setTransmitting(bool tx) override { MeterItem::setTransmitting(tx); m_transmitting = tx; }

    // Rendering
    Layer renderLayer() const override { return Layer::OverlayDynamic; }
    void paint(QPainter& p, int widgetW, int widgetH) override;
    bool advanceMeter(qint64 monotonicMs) override;

    // Mouse interaction
    bool handleMousePress(QMouseEvent* event, int widgetW, int widgetH) override;
    bool handleMouseRelease(QMouseEvent* event, int widgetW, int widgetH) override;
    bool handleMouseMove(QMouseEvent* event, int widgetW, int widgetH) override;

    QString serialize() const override;
    bool deserialize(const QString& data) override;

signals:
    // Emitted when any button is clicked. Subclasses connect or override.
    void buttonClicked(int index, Qt::MouseButton button);
    // A click on an unavailable button: nothing changed; `reason` says why.
    void unavailableButtonClicked(int index, const QString& reason);

protected:
    // Returns the button index at the given widget-pixel position, or -1.
    int buttonAt(const QPointF& pos, int widgetW, int widgetH) const;

    // Subclasses call this to set up their button labels/colors after setButtonCount.
    void setupButton(int index, const QString& text, const QColor& onColour = QColor());

    // Hover and press, so a subclass face can match the button the pointer is on.
    int hoveredButton() const { return m_hoveredIndex; }
    int pressedButton() const { return m_clickedIndex; }

    // Thetis face. A subclass may draw its own face without changing hits or clicks.
    virtual void paintButton(QPainter& p, int index, const QRectF& rect);

    // An app icon (AppIcon name) drawn in place of button `index`'s caption,
    // scaled to the button; empty draws the caption. NereusSDR-original.
    virtual QString buttonIconName(int index) const;
    // A halo of this colour glows behind that icon; invalid draws none.
    virtual QColor buttonIconGlow(int index) const;

    // True while Fade on RX / TX covers the grid: a press does nothing
    // (MeterManager.cs:9324-9325 [v2.10.3.15]).
    bool inputFaded() const;
    // Where button `index` is drawn on a widget of this size (its grid
    // position among the shown buttons).
    QRectF shownButtonRect(int index, int widgetW, int widgetH) const;

    // Grid styling every button grid saves after its own fields:
    // "|borderWidth|margin|cornerRadius|heightRatio|fadeOnRx|fadeOnTx".
    QString serializeGridStyle() const;
    // Reads the styling from parts[first] on. A record saved before these
    // fields existed ends sooner; a missing or unreadable field keeps its
    // current value.
    void deserializeGridStyle(const QStringList& parts, int first);

    // Stores the mask visibleBits() reports without touching any button
    // (a subclass that keeps its visibility elsewhere).
    void setVisibleBitsValue(uint32_t bits) { m_visibleBits = bits; }
    // A subclass that changes m_buttons[i].visible or hiddenUntilBuilt
    // directly calls this so the grid positions are worked out again.
    void invalidateShownLayout() { m_shownDirty = true; }

    // How many buttons the saved visibility shows (Thetis's checked count
    // in the grid's options).
    int checkedButtonCount() const;

    int m_buttonCount{0};
    QVector<ButtonState> m_buttons;

private:
    // From Thetis clsButtonBox layout calculation
    QRectF buttonRect(int index, const QRectF& area) const;
    // The grid position of each shown button (-1 when not shown) and the
    // shown count, recomputed only after visibility changes.
    void ensureShownLayout() const;
    void paintIndicator(QPainter& p, int index, const QRectF& rect);

    int m_columns{4};
    float m_borderWidth{0.005f};    // From Thetis clsButtonBox default
    float m_margin{0.0f};
    float m_cornerRadius{3.0f};
    float m_heightRatio{1.0f};
    float m_textScale{0.40f};       // caption height / cell height
    bool  m_textScaleExplicit{false};
    uint32_t m_visibleBits{0xFFFFFFFF};
    bool m_fadeOnRx{false};
    bool m_fadeOnTx{false};
    bool m_transmitting{false};

    // Click highlight (from Thetis 100ms timer pattern)
    int m_hoveredIndex{-1};
    int m_clickedIndex{-1};
    int m_unavailablePressedIndex{-1};
    QTimer m_clickTimer;
    bool m_interactionDirty{false};

    mutable QVector<int> m_shownOrdinal;
    mutable int m_shownCount{0};
    mutable bool m_shownDirty{true};
};

} // namespace NereusSDR
