// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once
#include "LogbookLook.h"

namespace NereusSDR::LogbookLook {

// A button that is seen to be off while it cannot be used. `main` is for the
// one that does what a window is for.
inline QPushButton* makePanelButton(const QString& name, const QString& words, QWidget* parent, bool main = false)
{
    QPushButton* const button = makeButton(name, words, parent);
    const QString green = QStringLiteral("QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }")
                              .arg(Style::kGreenBg, Style::kGreenText, Style::kGreenBorder);
    button->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kButtonStyle) + (main ? green : QString())
                                                        + Style::darkPageDisabledRules(), button)
                          + (main ? QString() : Style::blueCheckedStyle()));
    return button;
}

} // namespace NereusSDR::LogbookLook
