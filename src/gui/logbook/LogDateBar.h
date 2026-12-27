// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original timeline of the station log.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QDate>
#include <QVector>
#include <QWidget>

namespace NereusSDR {

// The log over the years, a bar for each month in the colors of its bands.
// Dragging picks the months between, and a click on a year that year. The
// same dates can be typed under Filters.
class NEREUS_GUI_EXPORT LogDateBar final : public QWidget {
    Q_OBJECT
public:
    explicit LogDateBar(QWidget* parent = nullptr);
    void setMonths(const QVector<LogChoices::Month>& months);
    void setPicked(const QDate& from, const QDate& to); // Invalid for no limit.
    QSize sizeHint() const override { return {300, kHeight}; }

signals:
    void picked(const QDate& from, const QDate& to);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;

private:
    static constexpr int kHeight = 58;
    static constexpr int kYears = 16; // The line at the foot.
    double xOf(int month) const;
    int monthAt(double x) const;

    QVector<LogChoices::Month> m_months;
    int m_first{0}; // The whole years that are shown.
    int m_last{-1};
    qint64 m_most{0};
    QDate m_from, m_to;
    int m_pressed{-1};
    int m_dragged{-1};
};

} // namespace NereusSDR
