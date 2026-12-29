// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/styles/WorkspaceStyle.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

// What the logbook's window and panels are drawn with.
namespace NereusSDR::LogbookLook {

constexpr auto kCallColour = "#00e5ff"; // As the VFO flag's digits.
constexpr int kNameStepPx = 1;      // An operator's name over the text by it, and bold.
constexpr int kStationPhotoPx = 86; // Each side of the photo on the station's card.

inline QColor colour(const char* classic, const char* role)
{
    return WorkspacePreview::roleColour(QColor::fromString(QLatin1String(classic)), role);
}

inline void dressLabel(QLabel* label, const QString& name, int px, const char* classic, bool bold = false, bool mono = false)
{
    label->setObjectName(name);
    label->setTextFormat(Qt::PlainText);
    const QFont::Weight weight = bold ? QFont::Bold : QFont::Normal;
    if (mono) {
        label->setFont(Workspace::monoFont(label->font(), px, weight));
    } else {
        QFont font = label->font();
        font.setPixelSize(px);
        font.setWeight(weight);
        label->setFont(font);
    }
    label->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLabel { color: %1; background: transparent; }").arg(QLatin1String(classic)), label));
}

inline QLabel* makeLabel(const QString& name, int px, const char* classic, QWidget* parent, bool bold = false, bool mono = false)
{
    auto* label = new QLabel(parent);
    dressLabel(label, name, px, classic, bold, mono);
    return label;
}

inline void setWords(QLabel* label, const QString& words)
{
    if (label->text() != words) { label->setText(words); }
}

inline void dressButton(QPushButton* button)
{
    button->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kButtonStyle), button)
                          + Style::blueCheckedStyle()
                          + WorkspacePreview::lookQss(Style::darkPageDisabledRules(), button));
}

// `main` is for the one that does what a panel or window is for.
inline QPushButton* makeButton(const QString& name, const QString& words, QWidget* parent, bool main = false)
{
    auto* button = new QPushButton(words, parent);
    button->setObjectName(name);
    dressButton(button);
    if (main) {
        button->setStyleSheet(button->styleSheet() + WorkspacePreview::lookQss(
            QStringLiteral("QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }")
                .arg(Style::kGreenBg, Style::kTextPrimary, Style::kGreenBorder), button));
    }
    return button;
}

// A field with the same line on all four sides. The workspace look draws the
// upper and the lower edge of one so dark that the box seems open there. A rule
// for QLineEdit would be given those edges again, so this one names the field,
// and works only for one that has its object name.
inline void dressField(QLineEdit* edit, const QString& classic = QString::fromLatin1(Style::kLineEditStyle),
                       const QColor& line = colour(Style::kBorder, "border"))
{
    edit->setStyleSheet(WorkspacePreview::lookQss(classic, edit)
                        + QStringLiteral("QWidget#%1 { border: 1px solid %2; }").arg(edit->objectName(), line.name()));
}

} // namespace NereusSDR::LogbookLook
