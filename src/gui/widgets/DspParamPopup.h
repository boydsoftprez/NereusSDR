// =================================================================
// src/gui/widgets/DspParamPopup.h  (NereusSDR)
// =================================================================
//
// Ported from AetherSDR src/gui/DspParamPopup.h @ 0cd4559.
// AetherSDR has no per-file headers — project-level license applies
// (GPLv3 per https://github.com/ten9876/AetherSDR).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - A checkbox can have a factory default; Reset can be off
//                 with a reason. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-04-23 — Imported from AetherSDR. Namespace changed from
//                AetherSDR to NereusSDR; otherwise byte-for-byte.
//                Authored by J.J. Boyd (KG4VCF) with AI-assisted
//                review via Anthropic Claude Code.
//   2026-10-12 - Bound quick controls to the invoking screen, with scrolling
//                for oversized content. J.J. Boyd (KG4VCF), OpenAI Codex.
//   2026-12-21 - Receive plugins phase 2: addSlider and addCheckbox return their widgets.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#pragma once

#include <QWidget>
#include <QVector>
#include <climits>
#include <functional>
#include <optional>

class QVBoxLayout;
class QScrollArea;
class QSlider;
class QLabel;
class QPushButton;
class QRadioButton;
class QButtonGroup;
class QCheckBox;

namespace NereusSDR {

// DspParamPopup — floating right-click popup for quick NR parameter access.
// Shows essential controls with a "More Settings..." link to the full dialog.
// Auto-dismisses on click outside (like the band/ant/dsp sub-panels).
class DspParamPopup : public QWidget {
    Q_OBJECT

public:
    explicit DspParamPopup(QWidget* parent = nullptr);

    // Add controls programmatically before showing
    void addRadioGroup(const QString& label, const QStringList& options,
                       int defaultIdx, std::function<void(int)> onChange);
    // The slider and its value label, for a caller that updates them later.
    struct SliderRow {
        QSlider* slider{nullptr};
        QLabel* value{nullptr};
    };
    SliderRow addSlider(const QString& label, int min, int max, int defaultVal,
                   std::function<QString(int)> format, std::function<void(int)> onChange,
                   const QString& tooltip = QString(),
                   int factoryDefault = INT_MIN);  // INT_MIN → use defaultVal
    QCheckBox* addCheckbox(const QString& label, bool defaultVal,
                     std::function<void(bool)> onChange,
                     std::optional<bool> factoryDefault = std::nullopt);  // empty: use defaultVal
    void addWidget(QWidget* widget);

    // Finalize layout (adds More Settings + Reset buttons)
    // With `resetBlocked`, Reset is off and says why.
    void finalize(std::function<void()> onMore, std::function<void()> onReset,
                  const QString& resetBlocked = QString());

    QSize sizeHint() const override;

    // Show anchored to a button position
    void showAt(const QPoint& globalPos);

protected:
    bool event(QEvent* ev) override;
    bool eventFilter(QObject* watched, QEvent* ev) override;

private:
    void containPopup();
    void scheduleContainment();
    QRect availableGeometry() const;

    QVBoxLayout* m_layout{nullptr};
    QWidget* m_content{nullptr};
    QScrollArea* m_scroll{nullptr};
    QPoint m_anchor;
    bool m_anchored{false};
    bool m_containing{false};
    bool m_containmentPending{false};
    QVector<std::function<void()>> m_resetters;
};

} // namespace NereusSDR
