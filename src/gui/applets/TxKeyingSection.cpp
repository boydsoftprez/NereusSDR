#include "TxKeyingSection.h"

#include "gui/StyleConstants.h"
#include "gui/hotkeys/TransmitButtonGuard.h"

#include <QEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QWidget>
#include <utility>

// =================================================================
// src/gui/applets/TxKeyingSection.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs - original licence from Thetis
//   source is included below.
//
// Extracted from src/gui/applets/TxApplet.h: the TUNE and MOX buttons, the
// transmit-slice letter row, the label that says who holds transmit, and
// the Take transmit button.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28 - TUNE is never narrower than its longest word, in any font,
//                 and VOICE is as wide. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-26 - A click made while the window was held up does not key
//                 (TransmitButtonGuard). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-25 - AMP, beside TUNE: the output pins ticked for an amplifier
//                 (RadioModel::requestOutputAmp). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-22 - TUNE and MOX are drawn in the disabled look while locked
//                 (Style::buttonLockedStyle). J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-11-16 - VOICE, the third button in the TUNE / MOX row (the voice
//                 keyer, recording plan Task 12; VoiceButton drives it).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - The row's parts (SectionParts), which a container copy
//                 hides and orders from its entry config. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-23 - A container copy can hide the slice-letter row.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-20 - A copy of this row in a container is told the outer
//                 margins the applet's column gives the row (outerMargins);
//                 the applet's own row is told none.
//                 Brian Sutton, AI-assisted via OpenCode.
//   2026-10-19 - Extracted from TxApplet.{h,cpp} as part of splitting the
//                 TX applet into per-concern section objects. Behaviour,
//                 appearance, object names and tooltips are unchanged.
//                 Brian Sutton, AI-assisted via OpenAI Codex.
// =================================================================

//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to:
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines.
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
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

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

// =================================================================
// Source attribution (AetherSDR — GPLv3):
//
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       — per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
//   Layout pattern from AetherSDR `src/gui/TxApplet.{h,cpp}`.
//   AetherSDR is licensed under the GNU General Public License v3.
//   NereusSDR is also GPLv3. Attribution follows GPLv3 §5 requirements.

namespace NereusSDR {

TxKeyingSection::TxKeyingSection(QWidget* parent, int rowSpacing,
                                 const QMargins& outerMargins)
    : QWidget(parent)
{
    m_outerMargins = outerMargins;
    buildUI(rowSpacing);
}

void TxKeyingSection::fitLongWords()
{
    // The border, the padding and a pixel, each side.
    constexpr int kBesideWords = 8;
    const int width =
        m_tuneBtn->fontMetrics().horizontalAdvance(QStringLiteral("PULSING...")) + kBesideWords;
    m_tuneBtn->setMinimumWidth(width);
    m_voiceBtn->setMinimumWidth(width);   // the two share one width
}

bool TxKeyingSection::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_tuneBtn && event->type() == QEvent::FontChange) {
        fitLongWords();
    }
    return QWidget::eventFilter(watched, event);
}

void TxKeyingSection::buildUI(int rowSpacing)
{
    // The column the applet puts its rows in, with the applet's own
    // contents margins. The rows below are added to it unchanged.
    auto* vbox = new QVBoxLayout(this);
    vbox->setContentsMargins(m_outerMargins);
    vbox->setSpacing(rowSpacing);

auto* row = new QHBoxLayout;
row->setSpacing(2);

const QString btnStyle = Style::buttonBaseStyle()
    + QStringLiteral("QPushButton { padding: 2px; }");
const QString redChecked = Style::redCheckedStyle();

m_tuneBtn = new QPushButton(QStringLiteral("TUNE"), this);
TransmitButtonGuard::mark(m_tuneBtn, QStringLiteral("tx.tune"));
m_tuneBtn->setCheckable(true);
m_tuneBtn->setFixedHeight(22);
m_tuneBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
m_tuneBtn->setStyleSheet(btnStyle + Style::buttonLockedStyle() + redChecked);
m_tuneBtn->setEnabled(true);  // Phase 3M-1a H.3: wired
m_tuneBtn->setAccessibleName(QStringLiteral("Tune carrier"));
m_tuneBtn->setToolTip(QStringLiteral("Enable TUNE carrier (single-tone CW)"));
// TUNE and VOICE, the longer words, get a little more of the row than AMP and
// MOX, so "PULSING..." fits beside AMP at the narrowest docked width.
row->addWidget(m_tuneBtn, 5);

// Thetis's xPA button (chkExternalPA), beside TUNE. Amber while on, so it
// never reads as the red of a transmitting TUNE or MOX.
m_ampBtn = new QPushButton(QStringLiteral("AMP"), this);
m_ampBtn->setObjectName(QStringLiteral("TxAmpButton"));
m_ampBtn->setCheckable(true);
m_ampBtn->setFixedHeight(22);
m_ampBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
// Grayed when it cannot be pressed; still amber if it is on and locked.
m_ampBtn->setStyleSheet(btnStyle
    + QStringLiteral("QPushButton:disabled { color: %1; }").arg(Style::kDisabledText)
    + Style::amberCheckedStyle());
m_ampBtn->setContextMenuPolicy(Qt::CustomContextMenu);
m_ampBtn->setAccessibleName(QStringLiteral("Amplifier pins"));
row->addWidget(m_ampBtn, 4);

m_moxBtn = new QPushButton(QStringLiteral("MOX"), this);
TransmitButtonGuard::mark(m_moxBtn, QStringLiteral("tx.mox"));
m_moxBtn->setCheckable(true);
m_moxBtn->setFixedHeight(22);
m_moxBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
m_moxBtn->setStyleSheet(btnStyle + Style::buttonLockedStyle() + redChecked);
m_moxBtn->setEnabled(true);  // Phase 3M-1a H.3: wired
m_moxBtn->setAccessibleName(QStringLiteral("MOX transmit"));
m_moxBtn->setToolTip(QStringLiteral("Manual transmit (MOX)"));
row->addWidget(m_moxBtn, 4);

// Recording plan Task 12 (spec 6.6, Desktop VOICE): the voice keyer's
// button, the last in the row, the same height as TUNE and MOX. VoiceButton opens its box and shows a message going out.
m_voiceBtn = new QPushButton(QStringLiteral("VOICE"), this);
m_voiceBtn->setObjectName(QStringLiteral("TxVoiceButton"));
m_voiceBtn->setFixedHeight(22);
m_voiceBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
m_voiceBtn->setStyleSheet(btnStyle);
m_voiceBtn->setAccessibleName(QStringLiteral("Voice keyer"));
m_voiceBtn->setToolTip(QStringLiteral("Voice keyer: send one of your eight recorded messages"));
row->addWidget(m_voiceBtn, 5);
// In a wider font TUNE, and VOICE with it, take what is still lacking from AMP
// and MOX.
m_tuneBtn->installEventFilter(this);
m_tuneBtn->ensurePolished();
fitLongWords();

vbox->addLayout(row);

// Slice control plan Task 11 (U8): which slice transmits, one letter
// per slice this window controls; the checked one is the transmit
// slice (refreshTransmitSliceChoices fills it). The row is its own
// widget so a container copy can hide every letter at once.
m_sliceIndicatorRow = new QWidget(this);
m_sliceIndicatorRow->setObjectName(QStringLiteral("TxSliceIndicatorRow"));
m_txSliceRow = new QHBoxLayout(m_sliceIndicatorRow);
m_txSliceRow->setContentsMargins(0, 0, 0, 0);
m_txSliceRow->setSpacing(2);
vbox->addWidget(m_sliceIndicatorRow);

// Fix wave I4: who holds transmit on the Core, in a remote window
// (setTransmitHolderText). Empty, and so not shown, otherwise.
m_holderLabel = new QLabel(this);
m_holderLabel->setObjectName(QStringLiteral("TxHolderLabel"));
m_holderLabel->setAccessibleName(QStringLiteral("Who holds transmit"));
m_holderLabel->setWordWrap(true);
m_holderLabel->setStyleSheet(QStringLiteral(
    "QLabel { color: %1; font-size: 10px; }").arg(Style::kTextPrimary));
m_holderLabel->setVisible(false);
vbox->addWidget(m_holderLabel);

// iPhone app plan Task 78 (R-IOS-02, R-IOS-30): beside the line
// that says another device (or the radio) holds transmit, the way
// to take it back; the pan's TX pill offers the same.
m_takeTransmitBtn = new QPushButton(QStringLiteral("Take transmit"), this);
m_takeTransmitBtn->setObjectName(QStringLiteral("TxTakeTransmitButton"));
m_takeTransmitBtn->setAccessibleName(QStringLiteral("Take transmit"));
m_takeTransmitBtn->setToolTip(
    QStringLiteral("Take transmit for this window, from the device that has it or "
                   "when no device does, so MOX, TUNE and programs transmit from here."));
m_takeTransmitBtn->setVisible(false);
vbox->addWidget(m_takeTransmitBtn);

// The parts a container copy hides and orders (SectionParts).  The slice
// indicators are the letter row, the holder line and Take transmit
// together, as setSliceIndicatorsHidden hides them.
m_parts.add(QStringLiteral("tune"), QStringLiteral("TUNE button"), 0, {m_tuneBtn});
m_parts.add(QStringLiteral("amp"), QStringLiteral("AMP button"), 0, {m_ampBtn});
m_parts.add(QStringLiteral("mox"), QStringLiteral("MOX button"), 0, {m_moxBtn});
m_parts.add(QStringLiteral("voice"), QStringLiteral("VOICE button"), 0, {m_voiceBtn});
m_parts.add(QStringLiteral("sliceIndicators"), QStringLiteral("Slice indicators"), -1,
            {m_sliceIndicatorRow, m_holderLabel, m_takeTransmitBtn});
}

void TxKeyingSection::clearTransmitSliceButtons()
{
    if (!m_txSliceRow) { return; }
    for (QPushButton* button : std::as_const(m_txSliceButtons)) {
        m_txSliceRow->removeWidget(button);
        button->deleteLater();
    }
    m_txSliceButtons.clear();
}

QPushButton* TxKeyingSection::addTransmitSliceButton(const QString& letter,
                                                    int sliceId,
                                                    bool checked,
                                                    bool enabled,
                                                    const QString& toolTip)
{
    if (!m_txSliceRow) { return nullptr; }
    const QString btnStyle = Style::buttonBaseStyle()
        + QStringLiteral("QPushButton { padding: 2px; }") + Style::greenCheckedStyle();
    auto* button = new QPushButton(letter, this);
    button->setObjectName(QStringLiteral("TxSliceButton%1").arg(letter));
    button->setCheckable(true);
    button->setChecked(checked);
    button->setFixedHeight(20);
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    button->setStyleSheet(btnStyle);
    button->setProperty("sliceId", sliceId);
    button->setAccessibleName(QStringLiteral("Transmit on slice %1").arg(letter));
    // Disabled, never hidden: the reason is the tooltip.
    button->setEnabled(enabled);
    button->setToolTip(toolTip.isEmpty()
        ? QStringLiteral("Transmit on slice %1").arg(letter)
        : toolTip);
    m_txSliceRow->addWidget(button, 1);
    m_txSliceButtons.append(button);
    return button;
}

void TxKeyingSection::setSliceIndicatorsHidden(bool hidden)
{
    // The part hides the letter row, the holder line and Take transmit; the
    // holder line and Take transmit still show only when the applet allows
    // them (SectionParts::setDynamicVisible).
    m_parts.setHidden(QStringLiteral("sliceIndicators"), hidden);
}

} // namespace NereusSDR
