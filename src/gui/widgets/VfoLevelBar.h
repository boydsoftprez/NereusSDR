#pragma once
#include <QWidget>
class QPainter;
namespace NereusSDR {
class VfoLevelBar : public QWidget {
    Q_OBJECT
public:
    explicit VfoLevelBar(QWidget* parent = nullptr);
    void setValue(float dbm);   // slot-safe; schedules update()
    float value() const { return m_value; }
    double fillFraction() const;  // 0..1, clamped; 0 with no reading
    bool isAboveS9() const { return !m_noReading && m_value >= kS9Dbm; }
    // No reading (R-R3-13): a level at or below kNoReadingDbm, or a
    // non-finite one.  The bar is empty and the readout shows "-- dBm".
    bool hasReading() const { return !m_noReading; }
    // The dBm readout drawn right of the bar ("-65 dBm", or "-- dBm").
    QString readoutText() const;
    // Which reading this is, off the default (overlay design D41): "MAX" or
    // "AV", printed above the readout in the tick strip. Empty prints nothing.
    // Only this bar repaints, and nothing it already draws moves.
    void setSourceTag(const QString& tag);
    QString sourceTag() const { return m_sourceTag; }
    // Where the tag and the readout are drawn.
    QRect sourceTagRect() const;
    QRect readoutRect() const;
    // Same sentinel MeterPoller feeds and SMeterWidget treats as no reading.
    static constexpr float kNoReadingDbm = -400.0f;
    // 2026-05-12 (PR #238): +4 px height for the kTopPad padding
    // shoved into paintEvent so the tick strip doesn't sit flush
    // against the frequency-display border above this widget.
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    // Screen-thread plan (D6): the bar as the widget draws it, in logical
    // coordinates (rect()), on a painter whose font is this widget's.
    // paintEvent runs it on the widget; the spectrum's GPU pass runs it
    // into a picture when the bar is drawn there.
    void paintBar(QPainter& p) const;
    // On while another surface (the spectrum's GPU pass) draws the bar:
    // paintEvent then paints nothing, and a change of what the bar shows
    // emits pictureChanged() instead of repainting the widget. Off, as
    // before. The widget keeps its place in the layout either way.
    void setDrawnElsewhere(bool elsewhere);
    bool drawnElsewhere() const { return m_drawnElsewhere; }
    // Counts the changes of what paintBar draws, other than size and
    // pixel ratio.
    quint64 pictureRevision() const { return m_pictureRevision; }
signals:
    void pictureChanged();
protected:
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent* event) override;
private:
    // What setValue and setSourceTag did with update(): repaint the widget,
    // or tell the surface that draws it.
    void pictureChangedHere();

    struct Layout {
        int tickH;
        int dbmWidth;
        int barW;
        int barTop;
    };
    Layout barLayout() const;

    QString m_sourceTag;
    bool m_drawnElsewhere{false};
    quint64 m_pictureRevision{0};
    float m_value{-130.0f};
    bool  m_noReading{false};
    static constexpr float kFloorDbm   = -130.0f;
    static constexpr float kCeilingDbm =  -20.0f;
    static constexpr float kS9Dbm      =  -73.0f;
};
}
