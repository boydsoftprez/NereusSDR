// =================================================================
// src/gui/applets/SpeLcdWidget.h  (NereusSDR-native)
// =================================================================
// The SPE amplifier's 40 x 8 screen, drawn with NereusSDR's own font and
// colours. Graphic codes (bar graphs, frames, arrows) are drawn as plain
// shapes; no SPE font data is used.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include "core/accessories/SpeProtocol.h"
#include "gui/NereusGuiExport.h"

#include <QWidget>

namespace NereusSDR {

class NEREUS_GUI_EXPORT SpeLcdWidget : public QWidget {
    Q_OBJECT
public:
    explicit SpeLcdWidget(QWidget* parent = nullptr);

    void setFrame(const Spe::Frame& frame);
    void clear();
    bool hasFrame() const { return m_hasFrame; }
    // The screen's text, one line per row; graphics read as spaces.
    QString text() const;

    // The character a glyph code stands for, or a null QChar for a graphic.
    static QChar character(uint8_t glyph);

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    Spe::Frame m_frame;
    bool m_hasFrame = false;
};

} // namespace NereusSDR
