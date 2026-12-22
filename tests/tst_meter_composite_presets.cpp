// no-port-check: Independent numeric oracles and real native rendering fixtures.
// Modification history (NereusSDR):
//   2026-12-16 - Anchor the ANAN S reading while the over-S9 suffix changes.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-16 - ANAN insets, RX and TX modes, peak hold and face choices.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Check intermediate dial positions and preserve sampled readings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Check the black alloy cross dial. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 - A new clock face's time is its largest text (Thetis's
//                 renderClock proportions). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-26 — Skip the GPU frame cases where QRhi is unavailable by
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fix wave R1: the ANAN face's Dark mode and a legacy image's
//                 Dark mode are shown disabled when no dark art exists.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - A new Contest face's mode grid shows ten modes in two rows
//                 (SPEC and DRM hidden), and keeps them through a save.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPaintEngine>
#include <QPaintDevice>
#include <QDir>
#include <QScreen>
#include <QApplication>
#include <QScopeGuard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QCheckBox>
#include "gui/meters/MeterItem.h"
#include "gui/containers/meter_property_editors/ImageItemEditor.h"
#include "gui/meters/presets/CompositePresetItem.h"
#include "gui/meters/presets/BarPresetItem.h"
#include "gui/meters/presets/CrossNeedleItem.h"
#include "gui/meters/presets/AnanMultiMeterItem.h"
#include "gui/meters/presets/PowerSwrPresetItem.h"
#include "gui/meters/presets/MagicEyePresetItem.h"
#include "gui/meters/presets/SignalTextPresetItem.h"
#include "gui/meters/presets/ContestPresetItem.h"
#include "gui/meters/presets/ClockPresetItem.h"
#include "gui/meters/presets/VfoDisplayPresetItem.h"
#include "gui/meters/BandButtonItem.h"
#include "gui/meters/ModeButtonItem.h"
#include "gui/meters/VfoDisplayItem.h"
#include "gui/meters/ClockItem.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/ItemGroup.h"
#include "models/RadioModel.h"
#include "core/RadioStatus.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContentPropertyEditor.h"
#include "gui/containers/ContainerButtonDispatcher.h"
#include "models/SliceModel.h"
#include "models/Band.h"
#include "NativeWindowFrames.h"
using namespace NereusSDR;
namespace {
// Observe actual QPainter text output at the paint-device boundary. This avoids
// using the renderer's private layout arithmetic as the readability oracle.
class TextPaintEngine : public QPaintEngine {
public:
    struct Text { QString value; int pixels; QRectF bounds; };
    QVector<Text> texts;
    struct Glyph { QSize sourceSize; QRectF bounds; QRectF ink; };
    QVector<Glyph> glyphs;
    struct PaintedPath { QPainterPath path; QBrush brush; qreal opacity; QPen pen; };
    QVector<PaintedPath> paths;
    explicit TextPaintEngine(int dpr):QPaintEngine(AllFeatures),m_dpr(dpr) {}
    bool begin(QPaintDevice* device) override { setPaintDevice(device); setActive(true); return true; }
    bool end() override { setActive(false); return true; }
    void updateState(const QPaintEngineState&) override {}
    Type type() const override { return User; }
    void drawPixmap(const QRectF&,const QPixmap&,const QRectF&) override {}
    void drawImage(const QRectF& target,const QImage& image,const QRectF&,Qt::ImageConversionFlags) override {
        // Small cached source crops are face glyphs; the1855×848 art is not.
        if(image.width()<=468 && image.height()<=65) {
            const QRectF mapped=state->transform().mapRect(target);
            QRect pixels;
            for(int y=0;y<image.height();++y) { for(int x=0;x<image.width();++x) {
                if(image.pixelColor(x,y).alpha()>32) { pixels=pixels.united(QRect(x,y,1,1)); }
            } }
            const QRectF bounds(mapped.topLeft()/m_dpr,mapped.size()/m_dpr);
            const QRectF ink(bounds.left()+pixels.x()*bounds.width()/image.width(),bounds.top()+pixels.y()*bounds.height()/image.height(),
                pixels.width()*bounds.width()/image.width(),pixels.height()*bounds.height()/image.height());
            glyphs.append({image.size(),bounds,ink});
        }
    }
    void drawPath(const QPainterPath& path) override {
        QTransform logical=state->transform(); logical.scale(1.0/m_dpr,1.0/m_dpr);
        paths.append({logical.map(path),state->brush(),state->opacity(),state->pen()});
    }
    void drawLines(const QLineF* lines,int count) override {
        for(int i=0;i<count;++i) { QPainterPath path; path.moveTo(lines[i].p1()); path.lineTo(lines[i].p2()); drawPath(path); }
    }
    void drawPolygon(const QPointF* points,int count,PolygonDrawMode mode) override {
        if(mode==PolylineMode && count>=2) {
            QPainterPath path; path.moveTo(points[0]); for(int i=1;i<count;++i) { path.lineTo(points[i]); } drawPath(path);
        }
    }
    void drawTextItem(const QPointF& point,const QTextItem& item) override {
        const QRectF bounds(point.x(),point.y()-item.ascent(),item.width(),item.ascent()+item.descent());
        const QRectF mapped=state->transform().mapRect(bounds);
        texts.append({item.text(),item.font().pixelSize(),QRectF(mapped.topLeft()/m_dpr,mapped.size()/m_dpr)});
    }
private:
    int m_dpr;
};
class TextPaintDevice : public QPaintDevice {
public:
    TextPaintDevice(QSize size,int dpr):m_size(size),m_dpr(dpr),m_engine(dpr) {}
    QPaintEngine* paintEngine() const override { return &m_engine; }
    const QVector<TextPaintEngine::Text>& texts() const { return m_engine.texts; }
    const QVector<TextPaintEngine::Glyph>& glyphs() const { return m_engine.glyphs; }
    const QVector<TextPaintEngine::PaintedPath>& paths() const { return m_engine.paths; }
protected:
    int metric(PaintDeviceMetric key) const override {
        switch(key) {
        case PdmWidth: return m_size.width()*m_dpr;
        case PdmHeight: return m_size.height()*m_dpr;
        case PdmDpiX: case PdmDpiY: case PdmPhysicalDpiX: case PdmPhysicalDpiY: return 96;
        case PdmDepth: return 32;
        case PdmDevicePixelRatio: return m_dpr;
        case PdmDevicePixelRatioScaled: return m_dpr*devicePixelRatioFScale();
        default: return QPaintDevice::metric(key);
        }
    }
private:
    QSize m_size;
    int m_dpr;
    mutable TextPaintEngine m_engine;
};
}
class TestCompositePresets:public QObject {
    Q_OBJECT
private:
    static QJsonArray configuredChannels(CompositePresetItem& face) {
        QJsonArray channels=face.configuration()["channels"].toArray();
        for(int i=0;i<channels.size();++i) { auto c=channels[i].toObject(); c["ignoreHistoryMs"]=0; channels[i]=c; } return channels;
    }
    static QJsonArray settledChannels(CompositePresetItem& face,bool peakHold) {
        QJsonArray channels=configuredChannels(face);
        for(int i=0;i<channels.size();++i) { auto c=channels[i].toObject(); c["attack"]=1.0; c["decay"]=1.0; c["peakHold"]=peakHold; c["showHistory"]=false; channels[i]=c; } return channels;
    }
    static void paintBoth(CompositePresetItem& face,QPaintDevice& device,QSize size) {
        QPainter painter(&device);
        face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::Background);
        face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic);
    }
    static QImage rendered(CompositePresetItem& face,QSize size) {
        QImage image(size,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent); paintBoth(face,image,size); return image;
    }
    static bool paintsColour(CompositePresetItem& face,QSize size,const QColor& colour,MeterItem::Layer layer) {
        TextPaintDevice device(size,1);
        { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),layer); }
        for(const auto& path:device.paths()) {
            if((path.pen.style()!=Qt::NoPen && path.pen.color()==colour) || (path.brush.style()!=Qt::NoBrush && path.brush.color()==colour)) { return true; }
        }
        return false;
    }
    // The x of the live PWR marker of a Power/SWR face (yellow 3 px line).
    static double powerMarkerX(CompositePresetItem& face,QSize size) {
        TextPaintDevice device(size,1);
        { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
        for(const auto& path:device.paths()) {
            if(path.pen.color()==QColor(Qt::yellow) && path.pen.widthF()==3 && path.path.elementCount()==2 && path.path.elementAt(0).x==path.path.elementAt(1).x) { return path.path.elementAt(0).x; }
        }
        return -1;
    }
    static bool scaleNumber(const TextPaintEngine::PaintedPath& path, const QRectF& skin)
    {
        // The glass is a gradient too. Only the number glyphs are local
        // to one mark. Keep the independent count and ink checks below.
        return path.pen.style() == Qt::NoPen && path.path.boundingRect().width() < skin.width() / 2
            && (path.brush.gradient() || path.brush.color() == QColor("#2bc2ff"));
    }

private slots:
    void ananSignalInsetStaysPutAcrossS9()
    {
        for (const bool classic : {true, false}) {
            for (const QSize size : {QSize(360, 165), QSize(720, 330)}) {
                QPointF anchor;
                QPointF plusAnchor;
                int pixels = 0;
                for (const int level : {-127, -85, -73, -68, -53, -13, -73}) {
                    AnanMultiMeterItem face;
                    QVERIFY(face.applyConfiguration({{"classicDial", classic}, {"showReadout", false},
                                                     {"showTitle", false}, {"bindingId", MeterBinding::SignalMaxBin},
                                                     {"channels", settledChannels(face, false)}}));
                    face.pushBindingValue(face.bindingId(), level);
                    face.advanceMeter(0);
                    TextPaintDevice device(size, 1);
                    {
                        QPainter painter(&device);
                        face.paintForLayer(painter, size.width(), size.height(), MeterItem::Layer::OverlayDynamic);
                    }
                    const QString capture = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
                    if (!capture.isEmpty() && size.width() == 720 && classic) {
                        QVERIFY(rendered(face, size).save(capture + QString("/anan-level%1.png").arg(level)));
                    }
                    QString reading;
                    for (const auto& text : device.texts()) {
                        if (text.value.startsWith('S')) {
                            if (!pixels) {
                                anchor = text.bounds.topLeft();
                                pixels = text.pixels;
                            }
                            QCOMPARE(text.bounds.topLeft(), anchor);
                            QCOMPARE(text.pixels, pixels);
                            reading += text.value;
                        } else if (text.value.startsWith('+')) {
                            if (plusAnchor.isNull()) { plusAnchor = text.bounds.topLeft(); }
                            QCOMPARE(text.bounds.topLeft(), plusAnchor);
                            reading += text.value;
                        }
                    }
                    QCOMPARE(reading, CompositePresetItem::formatSignalReading(level, MeterItem::MeterUnit::S, false, false));
                }
            }
        }
    }

    void ananInsetThemesAndCompactSizes()
    {
        AnanMultiMeterItem face;
        const QString directory = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for (int theme : {-2, -1, 0, 1, 2, 3, 4, 5}) {
            QVERIFY(face.applyConfiguration({{"channels", settledChannels(face, false)},
                                             {"dialTheme", theme}, {"classicDial", false},
                                             {"showReadout", false}, {"showTitle", false},
                                             {"bindingId", MeterBinding::SignalMaxBin}}));
            face.pushBindingValue(face.bindingId(), -53);
            face.pushHardwareVoltage(0, 13.3);
            face.advanceMeter(0);
            for (QSize size : {QSize(360, 165), QSize(720, 330)}) {
                TextPaintDevice device(size, 1);
                {
                    QPainter painter(&device);
                    face.paintForLayer(painter, size.width(), size.height(), MeterItem::Layer::OverlayDynamic);
                }
                QStringList labels;
                for (const auto& text : device.texts()) {
                    labels << text.value;
                    QVERIFY(QRectF(QPointF(0, 0), size).contains(text.bounds));
                    for (const auto& previous : device.texts()) {
                        if (&previous == &text) { break; }
                        QVERIFY(!previous.bounds.intersects(text.bounds));
                    }
                }
                QVERIFY2(labels.contains("Max Bin"), qPrintable(labels.join(", ")));
                QVERIFY2(labels.contains("-53 dBm"), qPrintable(labels.join(", ")));
                QVERIFY(labels.join("").contains("S9+20"));
                if (!directory.isEmpty()) {
                    QVERIFY(rendered(face, size).save(directory + QString("/anan-theme-%1-%2.png").arg(theme).arg(size.width())));
                }
            }
        }
        QVERIFY(face.applyConfiguration({{"showInsets", false}}));
        face.pushBindingValue(face.bindingId(), -53);
        face.advanceMeter(0);
        TextPaintDevice device(QSize(720,330), 1);
        QPainter painter(&device);
        face.paintForLayer(painter, 720, 330, MeterItem::Layer::OverlayDynamic);
        painter.end();
        QVERIFY(device.texts().isEmpty());
    }

    void ananPeakModesAndReset()
    {
        for (int rate : {5, 10, 20}) {
            AnanMultiMeterItem face;
            auto channels = settledChannels(face, false);
            auto rx = channels.first().toObject();
            rx["bindingId"] = MeterBinding::SignalPeak;
            channels[0] = rx;
            QVERIFY(face.applyConfiguration({{"channels", channels}, {"signalPeak", true},
                                            {"rxPeakHold", true}, {"peakDecay", rate}}));
            face.pushBindingValue(MeterBinding::SignalPeak, -53);
            face.advanceMeter(0);
            face.pushBindingValue(MeterBinding::SignalPeak, -95);
            face.advanceMeter(500);
            QCOMPARE(face.channelValue(0), -95.);
            QCOMPARE(face.displayedNeedleValue(0), -58.);
            QCOMPARE(face.ananHeldPeak().value_or(0), -53.);
            face.advanceMeter(1500);
            QCOMPARE(face.ananHeldPeak().value_or(0), -53. - rate * .5);
            face.resetAnanPeak();
            QVERIFY(!face.ananHeldPeak());
            face.advanceMeter(1550);
            QCOMPARE(face.displayedNeedleValue(0), -95.);
            face.setBindingUnavailable(MeterBinding::SignalPeak, "stale");
            QVERIFY(!face.ananHeldPeak());
        }
    }

    void ananAnimatedPeakTracksInset()
    {
        AnanMultiMeterItem face;
        QVERIFY(face.applyConfiguration({{"bindingId", MeterBinding::SignalPeak},
                                         {"signalPeak", true}, {"channels", settledChannels(face, false)}}));
        QSignalSpy motion(&face, &CompositePresetItem::needleMoved);
        face.pushBindingValue(MeterBinding::SignalPeak, -53);
        face.advanceMeter(0);
        face.pushBindingValue(MeterBinding::SignalPeak, -95);
        face.advanceMeter(500);
        QTRY_VERIFY_WITH_TIMEOUT(!motion.isEmpty(), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(face.displayedNeedleValue(0), -58., 1000);
        face.resetAnanPeak();
        face.advanceMeter(600);
        QCOMPARE(face.displayedNeedleValue(0), -95.);
    }

    void ananTxInsetSources()
    {
        AnanMultiMeterItem face;
        const auto labels = [&] {
            TextPaintDevice device(QSize(720, 330), 1);
            QPainter painter(&device);
            face.paintForLayer(painter, 720, 330, MeterItem::Layer::OverlayDynamic);
            painter.end();
            QStringList lines;
            for (const auto& text : device.texts()) { lines << text.value; }
            return lines;
        };
        const QMap<int, QString> readings{
            {MeterBinding::TxPower, "13 W"}, {MeterBinding::TxSwr, "13.3"},
            {MeterBinding::TxMic, "13 dB"}, {MeterBinding::TxComp, "13 dB"},
            {MeterBinding::TxAlcGain, "13 dB"}, {MeterBinding::TxAlcGroup, "13 dB"},
            {MeterBinding::HwVolts, "13.3 V"}, {MeterBinding::HwAmps, "13.3 A"}};
        for (auto it = readings.cbegin(); it != readings.cend(); ++it) {
            QVERIFY(face.applyConfiguration({{"classicDial", true}, {"showReadout", false},
                                            {"showTitle", false}, {"txInset", it.key()}}));
            QVERIFY(face.readingBindings().contains(it.key()));
            face.resetForTxTransition(true);
            if (it.key() == MeterBinding::HwVolts) {
                face.pushHardwareVoltage(0, 13.3);
                QVERIFY(labels().contains("PSU"));
            } else {
                face.pushBindingValue(it.key(), 13.3);
            }
            face.advanceMeter(0);
            QVERIFY(labels().contains("TX"));
            QVERIFY2(labels().contains(it.value()), qPrintable(labels().join(", ")));
            const auto directory = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
            if (!directory.isEmpty() && it.key() == MeterBinding::TxPower) {
                QVERIFY(rendered(face, QSize(720, 330)).save(directory + "/anan-tx.png"));
            }
            face.setBindingUnavailable(it.key(), "offline");
            QVERIFY(!labels().contains(it.value()));
            face.resetForTxTransition(false);
            QVERIFY(!labels().contains("TX"));
        }
        QVERIFY(!face.applyConfiguration({{"txInset", -1}}));
        QVERIFY(!face.applyConfiguration({{"dialTheme", 100}}));
        QVERIFY(!face.applyConfiguration({{"peakDecay", 1}}));
    }

    void ananSignalOverlayFollowsTheNeedle()
    {
        const QString directory = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for (bool classic : {true, false}) {
            for (bool dark : {true, false}) {
                AnanMultiMeterItem face;
                QVERIFY(face.applyConfiguration({{"classicDial", classic}, {"darkMode", dark},
                                                 {"showReadout", false}, {"showTitle", false},
                                                 {"channels", settledChannels(face, false)}}));
                const QSize size(720, 330);
                QVERIFY(face.applyConfiguration({{"bindingId", MeterBinding::SignalMaxBin}}));
                auto labels = [&] {
                    TextPaintDevice device(size, 1);
                    QPainter painter(&device);
                    face.paintForLayer(painter, size.width(), size.height(), MeterItem::Layer::OverlayDynamic);
                    painter.end();
                    QStringList result;
                    for (const auto& text : device.texts()) { result << text.value; }
                    return result;
                };
                QVERIFY(!labels().contains(QStringLiteral("S9")));
                face.pushHardwareVoltage(0.0, 13.3);
                face.pushBindingValue(face.bindingId(), -53);
                face.advanceMeter(0);
                QVERIFY(labels().contains(QStringLiteral("S9")));
                QVERIFY(labels().contains(QStringLiteral("+20")));
                QVERIFY(labels().contains(QStringLiteral("Max Bin")));
                QVERIFY(labels().contains(QStringLiteral("-53 dBm")));
                if (!directory.isEmpty()) {
                    const QString file = QStringLiteral("/anan-s9-%1-%2.png").arg(classic).arg(dark);
                    QVERIFY(rendered(face, size).save(directory + file));
                }
                face.pushBindingValue(face.bindingId(), -85);
                face.advanceMeter(1000);
                QVERIFY(labels().contains(QStringLiteral("S7")));
                QVERIFY(!labels().contains(QStringLiteral("+20")));
                face.resetForTxTransition(true);
                QVERIFY(!labels().contains(QStringLiteral("S7")));
            }
        }
    }

    void ananSupplyLabelFollowsTheSensorOnBothFaces()
    {
        const QString directory = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for (bool classic : {false, true}) {
            for (bool readout : {false, true}) {
                AnanMultiMeterItem face;
                QVERIFY(face.applyConfiguration({{"classicDial", classic}, {"showReadout", readout},
                                                {"channels", settledChannels(face, false)}}));
                const QString saved = face.serialize();
                const QSize size(720, readout ? 520 : 350);
                auto countPsu = [&] {
                    TextPaintDevice device(size, 1);
                    paintBoth(face, device, size);
                    int count = 0;
                    for (const auto& text : device.texts()) {
                        if (text.value == QStringLiteral("PSU")) { ++count; }
                    }
                    return count;
                };
                face.pushHardwareVoltage(0.0, 13.3);
                face.advanceMeter(0);
                QCOMPARE(face.channelValue(1), 13.3);
                QCOMPARE(countPsu(), readout ? 2 : 1);
                QCOMPARE(face.serialize(), saved);
                if (!directory.isEmpty()) {
                    const QString file = QStringLiteral("/g2e-psu-%1-%2.png").arg(classic).arg(readout);
                    QVERIFY(rendered(face, size).save(directory + file));
                }
                face.pushHardwareVoltage(13.8, std::nullopt);
                face.advanceMeter(1000);
                QCOMPARE(countPsu(), 0);
                QCOMPARE(face.channelValue(1), 13.8);
                QCOMPARE(face.serialize(), saved);
            }
        }
    }

    void ananIdleNeedlesRemainParkedWithoutMeasurements() {
        using Support=MeterItem::BindingSupport;
        // Independently recorded approved starting anchors, in source1855×848
        // coordinates. These are the scale starts, including10V and1SWR.
        const QPointF starts[]{QPointF(.117059794,.380134788),QPointF(.588119078,.765593954),
            QPointF(.245534088,.565355119),QPointF(.232210013,.378065912),
            QPointF(.239802545,.476981032),QPointF(.269329015,.646806982),QPointF(.225121668,.741962507)};
        const int order[]{1,6,5,2,4,3,0};
        for(Support support:{Support::Supported,Support::Unknown}) {
            AnanMultiMeterItem face;
            for(int binding:face.readingBindings()) { face.setBindingSupport(binding,support); }
            face.setAboveS9Frequency(true); face.setPowerScale(500);
            const QString saved=face.serialize();
            for(bool tx:{false,true}) {
                face.resetForTxTransition(tx);
                for(int group:{1,2,3,4,0}) {
                    QVERIFY(face.applyConfiguration({{"displayGroup",group}}));
                    for(const QSize size:{QSize(360,300),QSize(520,300),QSize(720,420)}) {
                        const QRectF skin=face.ananNeedleRect(size.width(),size.height());
                        for(int dpr:{1,2}) {
                            TextPaintDevice device(size,dpr);
                            { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
                            QVector<TextPaintEngine::PaintedPath> needles;
                            for(const auto& path:device.paths()) {
                                if(path.path.elementCount()==5 && path.brush.color()!=QColor(0,0,0,150)) { needles.append(path); }
                            }
                            QVector<int> visible;
                            for (int channel : order) {
                                if (face.channelVisible(channel)) { visible.append(channel); }
                            }
                            QCOMPARE(needles.size(), visible.size());
                            for (int n = 0; n < visible.size(); ++n) {
                                const int channel=visible[n]; const auto& path=needles[n];
                                const auto tip=path.path.elementAt(1),left=path.path.elementAt(0),right=path.path.elementAt(2);
                                const QPointF expected=skin.topLeft()+QPointF(starts[channel].x()*skin.width(),starts[channel].y()*skin.height());
                                const QPointF orb=channel==1?QPointF(1248,736):channel==6?QPointF(550,737):QPointF(919,740);
                                QVERIFY(QLineF(QPointF(tip.x,tip.y),expected).length()<.01);
                                QVERIFY(QLineF(QPointF((left.x+right.x)/2,(left.y+right.y)/2),skin.topLeft()+orb*skin.width()/1855).length()<.001);
                                QVERIFY(path.opacity>0 && path.opacity<1);
                                QVERIFY(!face.channelHasReading(channel));
                            }
                            for(const auto& text:device.texts()) {
                                if(text.value.startsWith("Peak ")) { QCOMPARE(text.value,QString("Peak --")); }
                                else if(!QStringList{"Signal","Volts","Amps","Power","SWR","Compression","ALC group","Sig Avg","TX"}.contains(text.value)) { QVERIFY(text.value.startsWith("--")); }
                            }
                        }
                    }
                }
            }
            QVERIFY(face.applyConfiguration({{"displayGroup",1}})); QCOMPARE(face.serialize(),saved);
        }
    }
    void ananIdleNeedleRasterProof() {
        using Support=MeterItem::BindingSupport;
        const QPointF starts[]{QPointF(.117059794,.380134788),QPointF(.588119078,.765593954),
            QPointF(.245534088,.565355119),QPointF(.232210013,.378065912),
            QPointF(.239802545,.476981032),QPointF(.269329015,.646806982),QPointF(.225121668,.741962507)};
        // Verify actual raster stem ink away from the hub for each role. Mode
        // gates retain default policies even in these isolated pointer fixtures.
        for(int channel=0;channel<7;++channel) {
            AnanMultiMeterItem shown,hidden;
            auto channels=shown.configuration()["channels"].toArray();
            for(int i=0;i<7;++i) { auto c=channels[i].toObject(); c["visible"]=i==channel; channels[i]=c; }
            QVERIFY(shown.applyConfiguration({{"channels",channels},{"showReadout",false}}));
            for(int binding:shown.readingBindings()) { shown.setBindingSupport(binding,Support::Supported); }
            auto c=channels[channel].toObject(); c["visible"]=false; channels[channel]=c;
            QVERIFY(hidden.applyConfiguration({{"channels",channels},{"showReadout",false}}));
            for(const QSize size:{QSize(360,300),QSize(520,300)}) {
                const QRectF skin=shown.ananNeedleRect(size.width(),size.height());
                const QPointF orb=channel==1?QPointF(1248,736):channel==6?QPointF(550,737):QPointF(919,740);
                const QPointF pivot=skin.topLeft()+orb*skin.width()/1855,tip=skin.topLeft()+QPointF(starts[channel].x()*skin.width(),starts[channel].y()*skin.height());
                for(int dpr:{1,2}) {
                    QImage present(size*dpr,QImage::Format_ARGB32_Premultiplied),absent=present;
                    present.setDevicePixelRatio(dpr); absent.setDevicePixelRatio(dpr); present.fill(Qt::transparent); absent.fill(Qt::transparent);
                    { QPainter painter(&present); shown.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
                    { QPainter painter(&absent); hidden.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
                    const QPoint at=((pivot+(tip-pivot)*.55)*dpr).toPoint(); int stemPixels=0;
                    for(int y=-2*dpr;y<=2*dpr;++y) { for(int x=-2*dpr;x<=2*dpr;++x) {
                        const QPoint point=at+QPoint(x,y);
                        if(present.pixelColor(point).alpha()>absent.pixelColor(point).alpha()+10) { ++stemPixels; }
                    } }
                    QVERIFY2(shown.channelVisible(channel) ? stemPixels >= 2 : stemPixels == 0,qPrintable(QString("Absent parked stem channel%1 at%2px DPR%3").arg(channel).arg(size.width()).arg(dpr)));
                }
            }
        }
    }
    void ananParkedTransitionsNeverUseStaleHistory() {
        using Support=MeterItem::BindingSupport;
        AnanMultiMeterItem face; auto channels=configuredChannels(face);
        for(int i=0;i<7;++i) { auto c=channels[i].toObject(); c["attack"]=1; c["decay"]=1; c["peakHold"]=true; c["showHistory"]=true; channels[i]=c; }
        QVERIFY(face.applyConfiguration({{"channels",channels}}));
        for(int binding:face.readingBindings()) { face.setBindingSupport(binding,Support::Supported); }
        const QString saved=face.serialize();
        const auto check=[&](int expectedLive,int expectedIncluded) {
            TextPaintDevice device(QSize(520,300),1);
            { QPainter painter(&device); face.paintForLayer(painter,520,300,MeterItem::Layer::OverlayDynamic); }
            int live=0,idle=0,history=0;
            for(const auto& path:device.paths()) {
                if(path.path.elementCount()==5 && path.brush.color()!=QColor(0,0,0,150)) { if(path.opacity==1) { ++live; } else { ++idle; } }
                if(path.brush.color().alpha()==64 && path.opacity==1) { ++history; }
            }
            // Every active channel emits its real pointer and requested peak;
            // an idle channel emits exactly one pointer and no history fan.
            QCOMPARE(live,expectedLive*2); QCOMPARE(idle,expectedIncluded-expectedLive);
            QCOMPARE(history,expectedLive);
        };
        face.pushBindingValue(MeterBinding::SignalAvg,-85); face.pushBindingValue(MeterBinding::HwVolts,13.8); face.advanceMeter(0);
        check(2,2); QCOMPARE(face.channelValue(0),-85.0); QCOMPARE(face.channelPeak(0),-85.0);
        face.resetForTxTransition(true); check(0,3);
        for(int i=0;i<7;++i) { QVERIFY(!face.channelHasReading(i)); }
        TextPaintDevice absent(QSize(520,300),1);
        { QPainter painter(&absent); face.paintForLayer(painter,520,300,MeterItem::Layer::OverlayDynamic); }
        for(const auto& text:absent.texts()) { QVERIFY(!text.value.contains("-85.0") && !text.value.contains("13.8")); }
        face.pushBindingValue(MeterBinding::TxPower,70); face.pushBindingValue(MeterBinding::TxSwr,1.6); face.advanceMeter(100); check(2,3);
        // A real sample outside the selected group does not become a live
        // pointer, fan or peak. This preserves the existing group policy.
        face.pushBindingValue(MeterBinding::TxAlcGain,20); face.advanceMeter(200); QVERIFY(face.channelHasReading(5)); check(2,3);
        QVERIFY(face.applyConfiguration({{"displayGroup",2}})); check(0,2);
        face.pushBindingValue(MeterBinding::TxAlcGain,20); face.advanceMeter(300); check(1,2);
        face.setBindingSupport(MeterBinding::TxAlcGain,Support::Unsupported); check(0,1);
        face.setBindingSupport(MeterBinding::TxAlcGain,Support::Supported); check(0,2);
        auto hidden=face.configuration()["channels"].toArray(); auto c=hidden[2].toObject(); c["visible"]=false; hidden[2]=c;
        QVERIFY(face.applyConfiguration({{"channels",hidden}})); check(0,2);
        face.resetForTxTransition(false); check(0,2);
        c["visible"]=true; hidden[2]=c; QVERIFY(face.applyConfiguration({{"channels",hidden},{"displayGroup",1}}));
        face.setBindingSupport(MeterBinding::SignalAvg,Support::Unknown); face.pushBindingValue(MeterBinding::SignalAvg,-91); face.advanceMeter(400); check(1,2);
        QCOMPARE(face.channelValue(0),-91.0); QCOMPARE(face.channelPeak(0),-91.0);
        face.setBindingUnavailable(MeterBinding::SignalAvg,"offline fixture unavailable"); check(0,2);
        face.setBindingUnavailable(MeterBinding::SignalAvg,QString()); face.advanceMeter(500); check(0,2);
        QCOMPARE(face.serialize(),saved);
    }
    void ananDefaultStateNativeFrames() {
#ifdef NEREUS_GPU_SPECTRUM
        if(QGuiApplication::platformName()=="offscreen") { QSKIP("Native QRhi frames require the configured native platform"); }
#endif
        const QString destination=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for(const QSize size:{QSize(360,300),QSize(520,300),QSize(720,300),QSize(720,420)}) {
            const int width=size.width(),height=size.height();
            const QString sizeTag=height==300?QString::number(width):QString("%1x%2").arg(width).arg(height);
            MeterWidget widget; auto face=std::make_unique<AnanMultiMeterItem>();
            auto channels=configuredChannels(*face);
            for(int i=0;i<7;++i) { auto c=channels[i].toObject(); c["attack"]=1; c["decay"]=1; channels[i]=c; }
            QVERIFY(face->applyConfiguration({{"channels",channels}}));
            AnanMultiMeterItem* item=face.get(); widget.addItem(face.release()); widget.resize(size);
#ifdef NEREUS_METER_GPU
            QSignalSpy submitted(&widget,&QRhiWidget::frameSubmitted);
#endif
            widget.show();
            const auto capture=[&](const QString& state) {
                QImage native;
#ifdef NEREUS_METER_GPU
                NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); native=widget.grabFramebuffer();
#else
                widget.update(); QCoreApplication::processEvents(); native=widget.grab().toImage();
#endif
                QVERIFY(!native.isNull());
                qInfo()<<"ANAN offline fixture"<<state<<QGuiApplication::platformName()<<size<<"DPR"<<widget.devicePixelRatioF();
                if(!destination.isEmpty()) {
                    QDir().mkpath(destination); QVERIFY(native.save(destination+QString("/anan-default-%1-native-%2-dpr%3.png").arg(state).arg(sizeTag).arg(widget.devicePixelRatioF())));
                    for(int dpr:{1,2}) {
                        QImage cpu(size*dpr,QImage::Format_ARGB32_Premultiplied); cpu.setDevicePixelRatio(dpr); cpu.fill(Qt::transparent);
                        { QPainter painter(&cpu); item->paint(painter,width,height); }
                        QVERIFY(cpu.save(destination+QString("/anan-default-%1-cpu-%2-dpr%3.png").arg(state).arg(sizeTag).arg(dpr)));
                    }
                }
            };
            const QString saved=item->serialize(); capture("disconnected-unknown");
            for(int binding:item->readingBindings()) { widget.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
            widget.updateMeterValue(MeterBinding::SignalAvg,-85); widget.updateMeterValue(MeterBinding::HwVolts,13.8); widget.advanceMeters(0); capture("rx-supported");
            widget.resetForTxTransition(true); widget.advanceMeters(100); capture("tx-idle-supported");
            widget.updateMeterValue(MeterBinding::HwVolts,13.8); widget.updateMeterValue(MeterBinding::TxPower,70); widget.updateMeterValue(MeterBinding::TxSwr,1.6); widget.advanceMeters(200); capture("tx-group1-supported");
            for(int group:{2,3,4}) {
                QVERIFY(item->applyConfiguration({{"displayGroup",group}})); widget.invalidatePresentation(item);
                const int binding=group==2?MeterBinding::TxAlcGain:group==3?MeterBinding::TxAlcGroup:MeterBinding::HwAmps;
                widget.updateMeterValue(binding,group==2?20:group==3?0:8); widget.advanceMeters(200+group*100); capture(QString("tx-group%1-supported").arg(group));
            }
            widget.clearReadingCache(); widget.resetForTxTransition(false); QVERIFY(item->applyConfiguration({{"displayGroup",1}})); widget.invalidatePresentation(item); widget.advanceMeters(700); capture("rx-return-no-stale-samples");
            for(int i=0;i<7;++i) { QVERIFY(!item->channelHasReading(i)); }
            QCOMPARE(item->serialize(),saved);
        }
    }
    void ananAllTransmitGroupPreservesRoles() {
        AnanMultiMeterItem face;
        QVERIFY(face.applyConfiguration({{"displayGroup",0}}));
        QVERIFY(face.channelVisible(0));
        QVERIFY(face.channelVisible(1));
        QVERIFY(!face.channelVisible(2));
        face.resetForTxTransition(true);
        QVERIFY(!face.channelVisible(0));
        for (int channel=1;channel<7;++channel) { QVERIFY2(face.channelVisible(channel),qPrintable(QString::number(channel))); }
        auto channels=face.configuration()["channels"].toArray();
        auto current=channels[2].toObject(); current["visible"]=false; channels[2]=current;
        QVERIFY(face.applyConfiguration({{"channels",channels}})); QVERIFY(!face.channelVisible(2));
        face.takeStaticPresentationChange();
        QMouseEvent click(QEvent::MouseButtonPress,QPointF(350,10),QPointF(350,10),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        for (int expected:{1,2,3,4,0}) {
            QVERIFY(face.handleMousePress(&click,360,300)); QCOMPARE(face.configuration()["displayGroup"].toInt(),expected);
            QVERIFY(face.takeStaticPresentationChange());
        }
    }
    void ananOwnedFaceIsDarkAndComplete() {
        AnanMultiMeterItem face;
        QVERIFY(QFile::exists(":/meters/ananMM.png")); QVERIFY(QFile::exists(":/icons/NereusSDR.png"));
        const QString before=face.serialize();
        QImage image(720,300,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
        { QPainter painter(&image); face.paintForLayer(painter,720,300,MeterItem::Layer::Background); }
        int dark=0,silver=0,cyan=0;
        for (int y=40;y<250;++y) { for (int x=100;x<620;++x) {
            const QColor pixel=image.pixelColor(x,y);
            if (pixel.lightness()<80) {++dark;}
            if (pixel.lightness()>130 && qAbs(pixel.red()-pixel.green())<30) {++silver;}
            if (pixel.blue()>pixel.red()+25 && pixel.green()>pixel.red()+25) {++cyan;}
        } }
        QVERIFY2(dark>75000,"ANAN face must compose dark owned glass, not cream schematic");
        QVERIFY(silver>500); QVERIFY(cyan>50); QCOMPARE(face.serialize(),before);
        const QString destination=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        if (!destination.isEmpty()) { QDir().mkpath(destination); QVERIFY(image.save(destination+"/anan-owned-background-720.png")); }
    }
    void ananSevenNeedleRasterProof() {
        // Demonstration only: override live RX/TX flags in this fixture's memory.
        // Distinct generic COMP and ALC_G values prove the ANAN binding identity.
        AnanMultiMeterItem face; auto channels=configuredChannels(face);
        for(int i=0;i<channels.size();++i) {
            auto c=channels[i].toObject(); c["onlyWhenRx"]=false; c["onlyWhenTx"]=false;
            c["attack"]=1; c["decay"]=1; c["showHistory"]=false; channels[i]=c;
        }
        QVERIFY(face.applyConfiguration({{"channels",channels},{"displayGroup",0},{"showPeakValue",false}}));
        for(int binding:face.readingBindings()) { face.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        face.pushBindingValue(1,-85); face.pushBindingValue(200,13.8); face.pushBindingValue(201,8);
        face.pushBindingValue(100,70); face.pushBindingValue(102,1.6); face.pushBindingValue(109,20); face.pushBindingValue(110,0);
        face.pushBindingValue(104,-29); face.advanceMeter(0);
        QCOMPARE(face.channelValue(5),20.0); QCOMPARE(face.channelValue(6),0.0);
        const QString before=face.serialize(),destination=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for(const QSize size:{QSize(360,300),QSize(520,300),QSize(720,300),QSize(720,420),QSize(1440,600),QSize(1440,840),QSize(720,180),QSize(360,600)}) {
            for(int dpr:{1,2}) {
                QImage image(size*dpr,QImage::Format_ARGB32_Premultiplied); image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
                {QPainter painter(&image);face.paint(painter,size.width(),size.height());}
                QVERIFY(!image.isNull());
                if(!destination.isEmpty()) {
                    QDir().mkpath(destination);
                    QVERIFY(image.save(destination+QString("/anan-seven-SYNTHETIC-%1x%2-dpr%3.png").arg(size.width()).arg(size.height()).arg(dpr)));
                }
            }
        }
        QCOMPARE(face.serialize(),before);
    }
    void ananReadoutsKeepReadableFontsAndAllSevenRoles() {
        // Regression: proportional sizing must not emit6px names/peaks at the
        // ordinary360px minimum, and box fitting must not defeat the font floor.
        AnanMultiMeterItem face; auto channels=configuredChannels(face);
        for(int i=0;i<channels.size();++i) {
            auto c=channels[i].toObject(); c["onlyWhenRx"]=false; c["onlyWhenTx"]=false;
            c["attack"]=1; c["decay"]=1; c["showHistory"]=false; channels[i]=c;
        }
        QVERIFY(face.applyConfiguration({{"showInsets",false},{"channels",channels},{"displayGroup",0},{"showPeakValue",true}}));
        for(int binding:face.readingBindings()) { face.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        face.pushBindingValue(1,-85); face.pushBindingValue(200,13.8); face.pushBindingValue(201,8);
        face.pushBindingValue(100,70); face.pushBindingValue(102,1.6); face.pushBindingValue(109,20); face.pushBindingValue(110,0); face.advanceMeter(0);
        const QStringList names{"Signal","Volts","Amps","Power","SWR","Compression","ALC group"};
        const QStringList values{"-85.0 dBm","13.8 V","8.0 A","70.0 W","1.6 ","20.0 dB","0.0 dB"};
        const QString saved=face.serialize(),destination=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for(const QSize size:{QSize(360,300),QSize(360,600),QSize(320,300),QSize(520,300),QSize(720,180),QSize(720,420)}) {
            for(int dpr:{1,2}) {
                TextPaintDevice device(size,dpr);
                { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
                QMap<QString,int> counts; int peaks=0;
                for(const auto& text:device.texts()) {
                    const bool name=names.contains(text.value),value=values.contains(text.value),peak=text.value.startsWith("Peak ");
                    QVERIFY2(name || value || peak,qPrintable("Unexpected readout text: "+text.value));
                    ++counts[text.value]; if(peak) { ++peaks; }
                    const int floor=value?12:11;
                    QVERIFY2(text.pixels>=floor,qPrintable(QString("%1x%2 DPR%3: %4 emitted%5px, minimum%6px").arg(size.width()).arg(size.height()).arg(dpr).arg(text.value).arg(text.pixels).arg(floor)));
                    QVERIFY2(QRectF(QPointF(0,0),size).adjusted(-.5,-.5,.5,.5).contains(text.bounds),qPrintable(QString("Clipped readout %1 bounds%2,%3 %4x%5").arg(text.value).arg(text.bounds.x()).arg(text.bounds.y()).arg(text.bounds.width()).arg(text.bounds.height())));
                    for(const auto& prior:device.texts()) {
                        if(&prior==&text) { break; }
                        QVERIFY2(!text.bounds.intersects(prior.bounds),qPrintable("Readout overlap: "+text.value+" / "+prior.value));
                    }
                }
                for(const QString& name:names) { QCOMPARE(counts.value(name),1); }
                for(const QString& value:values) { QCOMPARE(counts.value(value),1); }
                QCOMPARE(peaks,7); QCOMPARE(device.texts().size(),21);
                if(!destination.isEmpty()) {
                    QImage image(size*dpr,QImage::Format_ARGB32_Premultiplied); image.setDevicePixelRatio(dpr); image.fill(Qt::transparent);
                    { QPainter painter(&image); face.paint(painter,size.width(),size.height()); }
                    QDir().mkpath(destination); QVERIFY(image.save(destination+QString("/anan-seven-PEAK-SYNTHETIC-%1x%2-dpr%3.png").arg(size.width()).arg(size.height()).arg(dpr)));
                }
            }
        }
        QCOMPARE(face.serialize(),saved); QCOMPARE(face.configuration()["fontSize"].toInt(),18);
        int ordinaryValueFont=0,largerValueFont=0;
        for(int fontSize:{18,36}) {
            QVERIFY(face.applyConfiguration({{"fontSize",fontSize}}));
            // Configuration edits clear dynamics; use a fresh sample.
            face.pushBindingValue(1,-85); face.advanceMeter(100);
            TextPaintDevice device(QSize(720,600),1);
            { QPainter painter(&device); face.paintForLayer(painter,720,600,MeterItem::Layer::OverlayDynamic); }
            for(const auto& text:device.texts()) { if(text.value=="-85.0 dBm") { (fontSize==18?ordinaryValueFont:largerValueFont)=text.pixels; } }
            QCOMPARE(face.configuration()["fontSize"].toInt(),fontSize);
        }
        QVERIFY(ordinaryValueFont>=12); QVERIFY(largerValueFont>=ordinaryValueFont*1.8);
    }
    void ananReadoutsHonorWiderFonts() {
        // Real text metrics reproduce the fixed-column cap without relying on
        // a particular installed platform font or changing the growth contract.
        const QFont original=QApplication::font();
        const auto restoreFont=qScopeGuard([&] { QApplication::setFont(original); });
        QFont wider=original; wider.setStretch(125); QApplication::setFont(wider);
        AnanMultiMeterItem face; auto channels=configuredChannels(face);
        for(int i=0;i<channels.size();++i) {
            auto c=channels[i].toObject(); c["onlyWhenRx"]=false; c["onlyWhenTx"]=false;
            c["attack"]=1; c["decay"]=1; c["showHistory"]=false; channels[i]=c;
        }
        QVERIFY(face.applyConfiguration({{"showInsets",false},{"channels",channels},{"displayGroup",0},{"showPeakValue",true}}));
        for(int binding:face.readingBindings()) { face.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        int ordinary=0,larger=0;
        for(int pixels:{18,36}) {
            QVERIFY(face.applyConfiguration({{"fontSize",pixels}}));
            face.pushBindingValue(1,-85); face.pushBindingValue(200,13.8); face.pushBindingValue(201,8);
            face.pushBindingValue(100,70); face.pushBindingValue(102,1.6); face.pushBindingValue(109,20); face.pushBindingValue(110,0); face.advanceMeter(0);
            for(int dpr:{1,2}) {
                TextPaintDevice device(QSize(720,600),dpr);
                { QPainter painter(&device); face.paintForLayer(painter,720,600,MeterItem::Layer::OverlayDynamic); }
                QCOMPARE(device.texts().size(),21); // Every name, value and peak.
                for(int i=0;i<device.texts().size();++i) {
                    const auto& text=device.texts()[i];
                    QVERIFY2(QRectF(0,0,720,600).adjusted(-.5,-.5,.5,.5).contains(text.bounds),qPrintable(QString("Wider font clipped: %1 %2,%3 %4x%5").arg(text.value).arg(text.bounds.x()).arg(text.bounds.y()).arg(text.bounds.width()).arg(text.bounds.height())));
                    for(int prior=0;prior<i;++prior) { QVERIFY(!text.bounds.intersects(device.texts()[prior].bounds)); }
                    if(text.value=="-85.0 dBm") { (pixels==18?ordinary:larger)=text.pixels; }
                }
                QCOMPARE(face.configuration()["fontSize"].toInt(),pixels);
            }
        }
        qInfo() << "ANAN wider requested 18/36 emitted" << ordinary << larger;
        QVERIFY(ordinary>=12);
        QVERIFY2(larger>=ordinary*1.8,qPrintable(QString("Wider emitted fonts %1 -> %2px").arg(ordinary).arg(larger)));
    }
    void ananFullSourceTypographyRemainsPresentAndContained() {
        // JJ explicitly superseded the old compact-three-crop expectation.
        // Preserve its containment coverage while requiring all approved roles.
        AnanMultiMeterItem face; const QString saved=face.serialize();
        for(bool tx:{false,true}) {
            face.resetForTxTransition(tx);
            for(const QSize size:{QSize(360,300),QSize(360,420),QSize(520,300),QSize(520,420),QSize(720,300),QSize(720,420)}) {
                const QRectF skin=face.ananNeedleRect(size.width(),size.height());
                const double scale=skin.width()/1855.0,clearance=3*qMin(1.0,skin.width()/600);
                const QRectF bounds(skin.left()+84*scale,skin.top()+76*scale,1687*scale,678*scale);
                QPainterPath glass; glass.addRoundedRect(bounds.adjusted(-.01,-.01,.01,.01),44*scale,44*scale);
                for(int dpr:{1,2}) {
                    TextPaintDevice device(size,dpr);
                    { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::Background); }
                    QCOMPARE(device.glyphs().size(),21); //13 source identities/units +8 Signal numbers.
                    QVector<QRectF> identities,numbers; QVector<QPainterPath> numberInk; int index=0;
                    for(const auto& glyph:device.glyphs()) {
                        QVERIFY2(glass.contains(glyph.ink),qPrintable(QString("%1x%2 DPR%3 source%4x%5 glyph ink%6,%7 %8x%9 escapes glass%10,%11 %12x%13").arg(size.width()).arg(size.height()).arg(dpr).arg(glyph.sourceSize.width()).arg(glyph.sourceSize.height()).arg(glyph.ink.x()).arg(glyph.ink.y()).arg(glyph.ink.width()).arg(glyph.ink.height()).arg(bounds.x()).arg(bounds.y()).arg(bounds.width()).arg(bounds.height())));
                        QVERIFY(qAbs(glyph.bounds.width()/glyph.bounds.height()-double(glyph.sourceSize.width())/glyph.sourceSize.height())<.0001);
                        if(index++<13) { identities.append(glyph.ink); }
                        else { numbers.append(glyph.ink); QPainterPath ink; ink.addRect(glyph.ink); numberInk.append(ink); }
                    }
                    for(const auto& path:device.paths()) {
                        if(scaleNumber(path, skin)) { numbers.append(path.path.boundingRect()); numberInk.append(path.path); }
                    }
                    QCOMPARE(numbers.size(),37);
                    QVector<QRectF> occupied=identities;
                    int numberIndex=0;
                    for(const QRectF& number:numbers) {
                        QVERIFY2(glass.contains(number),qPrintable(QString("%1x%2 DPR%3 numeric ink escapes glass").arg(size.width()).arg(size.height()).arg(dpr)));
                        for(const QRectF& prior:occupied) {
                            QVERIFY2(!number.intersects(prior),qPrintable(QString("%1x%2 DPR%3 numeric/identity ink overlap %4,%5 %6x%7 and %8,%9 %10x%11").arg(size.width()).arg(size.height()).arg(dpr).arg(number.x()).arg(number.y()).arg(number.width()).arg(number.height()).arg(prior.x()).arg(prior.y()).arg(prior.width()).arg(prior.height())));
                        }
                        for(const auto& path:device.paths()) {
                            if(path.pen.style()==Qt::NoPen) { continue; }
                            QPainterPathStroker stroker; stroker.setWidth(path.pen.widthF()+2*clearance-.02); stroker.setCapStyle(path.pen.capStyle()); stroker.setJoinStyle(path.pen.joinStyle());
                            QVERIFY2(!stroker.createStroke(path.path).intersects(numberInk[numberIndex]),qPrintable(QString("%1x%2 DPR%3 numeric ink intersects arc/tick clearance%4 at%5,%6 %7x%8").arg(size.width()).arg(size.height()).arg(dpr).arg(clearance).arg(number.x()).arg(number.y()).arg(number.width()).arg(number.height())));
                        }
                        occupied.append(number); ++numberIndex;
                    }
                    for(int i=0;i<identities.size();++i) { for(int j=0;j<i;++j) { QVERIFY(!identities[i].intersects(identities[j])); } }
                    const QStringList numericLabels{"0","10","25","50","100","150","1","1.5","2","3","10","0","5","10","15","20","0","5","10","15","20","25","30","-30","0","25","10","12.5","15"};
                    int minimumPixels=std::numeric_limits<int>::max(),maximumPixels=0,fittedCount=0,pathIndex=0;
                    for(const auto& path:device.paths()) {
                        if(!scaleNumber(path, skin)) { continue; }
                        int observedPixels=0;
                        for(int pixels=1;pixels<=qMax(1,qRound(42*scale));++pixels) {
                            QFont font(QStringLiteral("Arial")); font.setBold(true); font.setPixelSize(pixels);
                            QPainterPath expected; expected.addText(QPointF(),font,numericLabels[pathIndex]);
                            const QSizeF difference=expected.boundingRect().size()-path.path.boundingRect().size();
                            if(qAbs(difference.width())<.01 && qAbs(difference.height())<.01) { observedPixels=pixels; break; }
                        }
                        QVERIFY2(observedPixels>0,"Actual numeric ink does not match its approved Arial bold value at any proportional size");
                        minimumPixels=qMin(minimumPixels,observedPixels); maximumPixels=qMax(maximumPixels,observedPixels);
                        if(observedPixels<qRound(42*scale)) { ++fittedCount; } ++pathIndex;
                    }
                    QCOMPARE(pathIndex,29);
                    qInfo()<<"ANAN source typography"<<size<<"DPR"<<dpr<<"scale"<<scale<<"nominal numeric font"<<qMax(1,qRound(42*scale))<<"actual numeric pixels"<<minimumPixels<<"to"<<maximumPixels<<"fitted values"<<fittedCount<<"clearance"<<clearance;
                }
            }
        }
        QCOMPARE(face.serialize(),saved);
    }
    void ananScaleLabelsFollowTheirCalibratedTickOrder() {
        // Independent source major-value sequence. Inspect actual emitted
        // crop/numeric ink centers against their unchanged calibrated ticks.
        const QVector<QVector<double>> majors{{-121,-109,-97,-85,-73,-53,-33,-13},
            {10,12.5,15},{0,5,10,15,20},{0,10,25,50,100,150},
            {1,1.5,2,3,10},{0,5,10,15,20,25,30},{-30,0,25}};
        const int order[]{0,3,4,2,5,6,1};
        const QPointF radii[]{QPointF(1140,530),QPointF(205,135),QPointF(900,304),QPointF(1040,475),QPointF(1010,380),QPointF(750,231),QPointF(220,135)};
        AnanMultiMeterItem face; const QString saved=face.serialize();
        for(const QSize size:{QSize(360,300),QSize(520,300),QSize(720,300),QSize(720,420)}) {
            const QRectF skin=face.ananNeedleRect(size.width(),size.height());
            for(int dpr:{1,2}) {
                TextPaintDevice device(size,dpr);
                { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::Background); }
                QVector<QRectF> labels;
                for(int n=13;n<device.glyphs().size();++n) { labels.append(device.glyphs()[n].ink); }
                for(const auto& path:device.paths()) {
                    if(scaleNumber(path, skin)) { labels.append(path.path.boundingRect()); }
                }
                QCOMPARE(labels.size(),37); int index=0;
                for(int channel:order) {
                    double previous=-std::numeric_limits<double>::infinity();
                    const QPointF pivot=face.needlePivot(channel,skin),radius=radii[channel]*skin.width()/1855;
                    const auto phase=[&](const QPointF& point) { return std::atan2((point.y()-pivot.y())/radius.y(),(point.x()-pivot.x())/radius.x()); };
                    for(int n=0;n<majors[channel].size();++n) {
                        const double key=majors[channel][n]; const QPointF tick=face.needleTip(channel,key,skin);
                        const QPointF center=labels[index++].center();
                        const double x=center.x();
                        // Numbers on the nested main scales must stay in their
                        // own row, not merely beside a tick at the same angle.
                        const int innerChannel=channel==3?4:channel==4?2:channel==2?5:-1;
                        if(innerChannel>=0) {
                            const QPointF innerRadius=radii[innerChannel]*skin.width()/1855;
                            const QPointF relative=center-pivot;
                            const double ownLevel=std::hypot(relative.x()/radius.x(),relative.y()/radius.y());
                            const double innerLevel=std::hypot(relative.x()/innerRadius.x(),relative.y()/innerRadius.y());
                            QVERIFY2(ownLevel<1 && innerLevel>1,qPrintable(QString("%1x%2 DPR%3 channel%4 value%5 leaves its scale row: own%6 inner%7").arg(size.width()).arg(size.height()).arg(dpr).arg(channel).arg(key).arg(ownLevel).arg(innerLevel)));
                        }
                        const double tickPhase=phase(tick);
                        QPointF normal(std::cos(tickPhase)/radius.x(),std::sin(tickPhase)/radius.y());
                        normal/=std::hypot(normal.x(),normal.y()); const QPointF tangent(-normal.y(),normal.x());
                        const QPointF before=n>0?face.needleTip(channel,majors[channel][n-1],skin):tick*2-face.needleTip(channel,majors[channel][n+1],skin);
                        const QPointF after=n+1<majors[channel].size()?face.needleTip(channel,majors[channel][n+1],skin):tick*2-before;
                        const double along=QPointF::dotProduct(center-tick,tangent);
                        QVERIFY2(along>=QPointF::dotProduct(before-tick,tangent)/2-.5*skin.width()/1855 && along<=QPointF::dotProduct(after-tick,tangent)/2+.5*skin.width()/1855,qPrintable(QString("%1x%2 DPR%3 channel%4 value%5 ink leaves its local major tick tangent neighborhood").arg(size.width()).arg(size.height()).arg(dpr).arg(channel).arg(key)));
                        const double beforePhase=n>0?phase(face.needleTip(channel,majors[channel][n-1],skin)):2*tickPhase-phase(face.needleTip(channel,majors[channel][n+1],skin));
                        const double afterPhase=n+1<majors[channel].size()?phase(face.needleTip(channel,majors[channel][n+1],skin)):2*tickPhase-beforePhase;
                        QVERIFY2(phase(center)>=(beforePhase+tickPhase)/2-.0001 && phase(center)<=(afterPhase+tickPhase)/2+.0001,qPrintable(QString("%1x%2 DPR%3 channel%4 value%5 angular ink center%6 leaves tick%7 neighborhood[%8,%9]").arg(size.width()).arg(size.height()).arg(dpr).arg(channel).arg(key).arg(phase(center)*180/M_PI).arg(tickPhase*180/M_PI).arg((beforePhase+tickPhase)*90/M_PI).arg((afterPhase+tickPhase)*90/M_PI)));
                        QVERIFY2(x>previous,qPrintable(QString("%1x%2 DPR%3 channel%4 value%5 reverses the scale order: x%6 <=%7").arg(size.width()).arg(size.height()).arg(dpr).arg(channel).arg(key).arg(x).arg(previous)));
                        previous=x;
                    }
                }
            }
        }
        QCOMPARE(face.serialize(),saved);
    }
    void directAnanNeedlesTrackSample()
    {
        MeterWidget meter;
        auto* face = new AnanMultiMeterItem(&meter);
        meter.addItem(face);
        QVERIFY(face->applyConfiguration({{"smoothNeedles", false}}));
        face->pushBindingValue(face->bindingId(), -110);
        face->advanceMeter(0);
        const double start = face->channelValue(0);
        face->pushBindingValue(face->bindingId(), -50);
        face->advanceMeter(120);
        QVERIFY(start < face->channelValue(0));
        QCOMPARE(face->displayedNeedleValue(0), face->channelValue(0));
        QVERIFY(!face->applyConfiguration({{"smoothNeedles", "invalid"}}));
    }
    void ananPointerMovesBetweenSamples()
    {
        MeterWidget meter;
        auto* face = new AnanMultiMeterItem(&meter);
        meter.addItem(face);
        const QString saved = face->serialize();
        face->pushBindingValue(face->bindingId(), -110);
        face->advanceMeter(0);
        const double first = face->channelValue(0);
        QCOMPARE(face->displayedNeedleValue(0), first);
        QVector<double> positions;
        const auto observer = connect(face, &CompositePresetItem::needleMoved, &meter, [&] {
            positions.append(face->displayedNeedleValue(0));
        });
        QVERIFY(observer);
        face->pushBindingValue(face->bindingId(), -50);
        face->advanceMeter(120);
        const double target = face->channelValue(0);
        const double peak = face->channelPeak(0);
        QVERIFY(first < target);
        QCOMPARE(face->displayedNeedleValue(0), first);
        QTRY_COMPARE(face->displayedNeedleValue(0), target);
        QVERIFY(positions.size() >= 2);
        QVERIFY(positions.first() > first && positions.first() < target);
        QVERIFY(std::is_sorted(positions.cbegin(), positions.cend()));
        QCOMPARE(face->channelValue(0), target);
        QCOMPARE(face->channelPeak(0), peak);
        face->pushBindingValue(face->bindingId(), -115);
        face->advanceMeter(240);
        QVERIFY(face->channelValue(0) < target);
        face->resetForTxTransition(true);
        QVERIFY(!face->channelHasReading(0));
        QCOMPARE(face->displayedNeedleValue(0), face->channelValue(0));
        face->resetForTxTransition(false);
        QCOMPARE(face->serialize(), saved);
    }
    void ananReadoutGeometryReservesOnlyPaintedRows() {
        AnanMultiMeterItem face;
        QVERIFY(face.applyConfiguration({{"showInsets", false}}));
        const QString saved=face.serialize();
        for(const QSize size:{QSize(360,300),QSize(520,300),QSize(720,300)}) {
            TextPaintDevice device(size,1);
            { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
            QCOMPARE(device.texts().size(),6); //default RX: Signal/Volts, value and peak each.
            double readoutTop=size.height(); for(const auto& text:device.texts()) { readoutTop=qMin(readoutTop,text.bounds.top()); QVERIFY(text.pixels>=11); }
            QVERIFY2(readoutTop>size.height()-70,qPrintable(QString("%1px RX reserves more than its one painted readout row: top%2").arg(size.width()).arg(readoutTop)));
            const QRectF skin=face.ananNeedleRect(size.width(),size.height());
            QVERIFY(skin.bottom()<readoutTop); QVERIFY(QRectF(QPointF(),size).contains(skin));
            const QRectF selector=face.ananGroupControlRect(size.width(),size.height()); QVERIFY(selector.bottom()<=skin.top()+.01);
            for(int dpr:{1,2}) {
                TextPaintDevice background(size,dpr); { QPainter painter(&background); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::Background); }
                QVERIFY(!background.glyphs().isEmpty());
                // Full heading's source destination agrees with queried skin.
                const QRectF heading=background.glyphs().first().bounds;
                QVERIFY(QLineF(heading.center(),skin.topLeft()+QPointF(919,95)*skin.width()/1855).length()<.01);
            }
        }
        face.setBindingSupport(MeterBinding::HwVolts,MeterItem::BindingSupport::Unsupported);
        face.takeStaticPresentationChange(); face.setBindingSupport(MeterBinding::SignalAvg,MeterItem::BindingSupport::Unsupported);
        QVERIFY(face.takeStaticPresentationChange()); TextPaintDevice empty(QSize(520,300),1);
        { QPainter painter(&empty); face.paintForLayer(painter,520,300,MeterItem::Layer::OverlayDynamic); }
        QVERIFY(empty.texts().isEmpty()); QVERIFY(face.ananNeedleRect(520,300).height()>200);
        QCOMPARE(face.serialize(),saved);
    }
    void ananSupportMasksScaleAndNeverRevivesOldSamples() {
        using Support=MeterItem::BindingSupport;
        AnanMultiMeterItem face;
        auto channels=configuredChannels(face); auto current=channels[2].toObject(); current["future"]=QJsonObject{{"preserve",true}}; channels[2]=current;
        QVERIFY(face.applyConfiguration({{"channels",channels},{"future",QJsonObject{{"root",true}}},{"showReadout",false},{"displayGroup",0},{"x",-.125},{"w",1.125}}));
        const QString saved=face.serialize();
        face.resetForTxTransition(true); face.setBindingSupport(201,Support::Supported); face.pushBindingValue(201,0); face.advanceMeter(0);
        QVERIFY(face.channelHasReading(2)); QCOMPARE(face.channelValue(2),0.0);
        const auto background=[&] {QImage image(720,300,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);QPainter p(&image);face.paintForLayer(p,720,300,MeterItem::Layer::Background);return image;};
        const QImage supported=background(); face.takeStaticPresentationChange(); face.setBindingSupport(201,Support::Unsupported);
        QVERIFY(face.takeStaticPresentationChange()); QVERIFY(!face.channelHasReading(2)); QVERIFY(background()!=supported);
        face.pushBindingValue(201,9); face.advanceMeter(100); QVERIFY(!face.channelHasReading(2));
        face.setBindingSupport(201,Support::Supported); face.advanceMeter(200); QVERIFY(!face.channelHasReading(2));
        for(double missing:{-400.0,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
            face.pushBindingValue(201,missing);face.advanceMeter(300);QVERIFY(!face.channelHasReading(2));
        }
        face.pushBindingValue(201,9); face.advanceMeter(400); QVERIFY(face.channelHasReading(2));
        face.setBindingSupport(201,Support::Unknown); QVERIFY(!face.channelHasReading(2)); face.pushBindingValue(201,0);face.advanceMeter(500);QVERIFY(face.channelHasReading(2));
        QCOMPARE(face.serialize(),saved);
        // Untyped legacy clients still render finite real samples; empty Unknown stays inactive.
        AnanMultiMeterItem untyped; auto standalone=configuredChannels(untyped);
        auto signal=standalone[0].toObject();signal["showHistory"]=false; standalone[0]=signal;
        QVERIFY(untyped.applyConfiguration({{"channels",standalone},{"showReadout",false}}));
        const auto overlay=[&] {QImage image(720,300,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);QPainter p(&image);untyped.paintForLayer(p,720,300,MeterItem::Layer::OverlayDynamic);return image;};
        const QImage absent=overlay(); untyped.pushBindingValue(1,-85);untyped.advanceMeter(0);QVERIFY(overlay()!=absent);
    }
    void ananGroupControlTracksPaintedFace() {
        for(const QSize size:{QSize(360,300),QSize(720,300),QSize(1440,600),QSize(720,180),QSize(360,600)}) {
            AnanMultiMeterItem face; face.resetForTxTransition(true);
            const QRectF box=face.ananGroupControlRect(size.width(),size.height()); QVERIFY(QRectF(QPointF(),size).contains(box));
            QMouseEvent outside(QEvent::MouseButtonPress,box.topLeft()-QPointF(1,1),box.topLeft()-QPointF(1,1),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QVERIFY(!face.handleMousePress(&outside,size.width(),size.height())); QCOMPARE(face.configuration()["displayGroup"].toInt(),1);
            QMouseEvent right(QEvent::MouseButtonPress, box.center(), box.center(), Qt::RightButton,
                              Qt::RightButton, Qt::NoModifier);
            QVERIFY(!face.handleMousePress(&right, size.width(), size.height()));
            QCOMPARE(face.configuration()["displayGroup"].toInt(), 1);
            QMouseEvent inside(QEvent::MouseButtonPress,box.topLeft()+QPointF(1,1),box.topLeft()+QPointF(1,1),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QVERIFY(face.handleMousePress(&inside,size.width(),size.height())); QCOMPARE(face.configuration()["displayGroup"].toInt(),2);
            face.setPreviewInert(true); QVERIFY(!face.handleMousePress(&inside,size.width(),size.height())); QCOMPARE(face.configuration()["displayGroup"].toInt(),2);
        }
    }
    void ananMarksUseActualNeedleTips() {
        AnanMultiMeterItem face; QVERIFY(face.applyConfiguration({{"showReadout",false},{"showTitle",false}}));
        for(int binding:face.readingBindings()) { face.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        struct Anchor { int channel; double raw,x,y; };
        // Oracle is the approved native1855×848 artwork/angle endpoints; independent of product geometry helpers.
        const QList<Anchor> anchors{{0,-127,0.117059794,0.380134788},{0,-13,0.821082459,0.342611449},{1,10,0.588119078,0.765593954},{1,15,0.757433483,0.765593954},{2,0,0.245534088,0.565355119},{2,20,0.780596618,0.582616549},{3,0,0.232210013,0.378065912},{3,150,0.792515383,0.397614569},{4,1,0.239802545,0.476981032},{4,10,0.783945260,0.492619957},{5,0,0.269329015,0.646806982},{5,30,0.733066814,0.652260701},{6,-30,0.225121668,0.741962507},{6,25,0.387347589,0.766773199}};
        for(int dpr:{1,2}) {
            const QRectF r=face.ananNeedleRect(720,300);
            QImage image(QSize(720,300)*dpr,QImage::Format_ARGB32_Premultiplied);image.setDevicePixelRatio(dpr);image.fill(Qt::transparent);
            {QPainter p(&image);face.paintForLayer(p,720,300,MeterItem::Layer::Background);}
            for(const Anchor& a:anchors) {
                const QPointF expected=r.topLeft()+QPointF(a.x*r.width(),a.y*r.height());
                QVERIFY(QLineF(expected,face.needleTip(a.channel,a.raw,r)).length()<.01);
                bool mark=false;const QPoint at=(expected*dpr).toPoint();
                for(int y=-2*dpr;y<=2*dpr;++y) {for(int x=-2*dpr;x<=2*dpr;++x) {const QColor ink=image.pixelColor(at+QPoint(x,y));if(ink.lightness()>85 || ink.red()>120) {mark=true;}}}
                QVERIFY2(mark,qPrintable(QString("Missing source mark channel%1 value%2").arg(a.channel).arg(a.raw)));
            }
        }
        // Source targets only establish direction; interpolation/clamping,
        // power normalization and HF offsets stay independent of face styling.
        QCOMPARE(face.calibratedPoint(0,-88),QPointF(.394,.164));
        QCOMPARE(face.calibratedPoint(1,-100),QPointF(.559,.756)); QCOMPARE(face.calibratedPoint(1,100),QPointF(.665,.784));
        face.setAboveS9Frequency(true); QCOMPARE(face.calibratedPoint(0,-93),QPointF(.501,.142));
        for(int rating:{5,100,500}) {face.setPowerScale(rating);QCOMPARE(face.calibratedPoint(3,rating*.5),QPointF(.499,.212));}
    }
    void ananNeedlesStartAtApprovedVisibleOrbs() {
        AnanMultiMeterItem face;
        const QString unchanged=face.serialize();
        for(const QSize size:{QSize(360,300),QSize(720,420),QSize(1440,840),QSize(720,180),QSize(360,600)}) {
            const QRectF skin=face.ananNeedleRect(size.width(),size.height());
            QVERIFY(skin.width()>0); QVERIFY(skin.height()>0);
            QVERIFY(qAbs(skin.height()/skin.width()-848.0/1855.0)<1e-9);
            QVERIFY(QRectF(QPointF(),size).contains(skin));
            for(int channel=0;channel<7;++channel) {
                const QPointF art=channel==1?QPointF(1248,736):channel==6?QPointF(550,737):QPointF(919,740);
                const QPointF expected=skin.topLeft()+QPointF(art.x()/1855*skin.width(),art.y()/848*skin.height());
                QVERIFY2(QLineF(expected,face.needlePivot(channel,skin)).length()<.001,qPrintable(QString("channel%1 origin differs from visible orb").arg(channel)));
            }
        }
        QCOMPARE(face.serialize(),unchanged);
        auto channels=face.configuration()["channels"].toArray();
        auto alc=channels[6].toObject(); alc["offsetX"]=.104; alc["offsetY"]=.636;
        alc["futureOrbMetadata"]=QJsonObject{{"keep",true}}; channels[6]=alc;
        QVERIFY(face.applyConfiguration({{"channels",channels}}));
        const QRectF skin=face.ananNeedleRect(720,420);
        // Edited offsets retain the original source-frame .512 aspect, independently of skin aspect.
        const QPointF expected=skin.topLeft()+QPointF((550.0/1855+.1)*skin.width(),737.0/848*skin.height()-.1*.512*skin.width());
        QVERIFY(QLineF(expected,face.needlePivot(6,skin)).length()<.001);
        const QString custom=face.serialize(); AnanMultiMeterItem loaded;
        QVERIFY(loaded.deserialize(custom)); QCOMPARE(loaded.serialize(),custom);
        QCOMPARE(loaded.configuration()["channels"].toArray()[6].toObject()["futureOrbMetadata"],alc["futureOrbMetadata"]);
    }
    void perItemOptionsAbsentKeepTheEarlierLook() {
        const QStringList optionKeys{"powerLimitW","peakHoldColor","peakValueColor","powerScaleColor","subNeedleColor","shadow","darkMode","classicDial"};
        using Face=CompositePresetItem::Face;
        for(Face type:{Face::PowerSwr,Face::Anan,Face::Cross}) {
            CompositePresetItem face(type);
            const QJsonObject config=face.configuration();
            // The starting values are the earlier look: shared power scale,
            // the face's own ink, shadows on, no dark art.
            QCOMPARE(config["powerLimitW"].toDouble(-1),0.0);
            QCOMPARE(config["peakHoldColor"].toString("x"),QString());
            if(type!=Face::Cross) { QCOMPARE(config["peakValueColor"].toString("x"),QString()); } else { QVERIFY(!config.contains("peakValueColor")); }
            if(type!=Face::PowerSwr) { QCOMPARE(config["powerScaleColor"].toString("x"),QString()); QCOMPARE(config["subNeedleColor"].toString("x"),QString()); QCOMPARE(config["shadow"].toBool(false),true); }
            if(type!=Face::PowerSwr) { QCOMPARE(config["darkMode"].toBool(true),false); } else { QVERIFY(!config.contains("darkMode")); }
            QVERIFY(face.applyConfiguration({{"channels",settledChannels(face,true)}}));
            // A record saved before the options existed.
            QJsonObject old=QJsonDocument::fromJson(face.serialize().toUtf8()).object();
            for(const QString& key:optionKeys) { old.remove(key); }
            CompositePresetItem restored(type);
            QVERIFY(restored.deserialize(QString::fromUtf8(QJsonDocument(old).toJson(QJsonDocument::Compact))));
            QCOMPARE(restored.serialize(),face.serialize());
            for(CompositePresetItem* f:{&face,&restored}) {
                f->setPowerScale(100); f->resetForTxTransition(type!=Face::Anan);
                for(int binding:f->readingBindings()) { f->setBindingSupport(binding,MeterItem::BindingSupport::Supported); f->pushBindingValue(binding,binding==MeterBinding::SignalAvg?-60:binding==MeterBinding::TxSwr?2:50); }
                f->advanceMeter(0);
                for(int binding:f->readingBindings()) { f->pushBindingValue(binding,binding==MeterBinding::SignalAvg?-90:binding==MeterBinding::TxSwr?1.5:10); }
                f->advanceMeter(100);
            }
            const QSize size(720,420);
            if (type == Face::Anan) {
                // On Linux arm64 with Qt 6.8.2 the first ANAN draw differs
                // by one colour step at three pixels, whichever copy draws
                // first. Compare the settled frames without pixel tolerance.
                rendered(face,size);
                rendered(restored,size);
            }
            QCOMPARE(rendered(restored,size),rendered(face,size));
            // Blank peak hold color keeps the high color marker.
            if(type!=Face::Anan) { QVERIFY(paintsColour(restored,QSize(720,420),QColor("#ffff4444"),MeterItem::Layer::OverlayDynamic)); }
        }
    }
    void perItemPowerLimitScalesEachItem() {
        // Two ANAN items, limits 100 and 1000, beside the shared 500 W scale.
        AnanMultiMeterItem low,high,shared;
        QVERIFY(low.applyConfiguration({{"powerLimitW",100.0}})); QVERIFY(high.applyConfiguration({{"powerLimitW",1000.0}}));
        for(auto* face:{&low,&high,&shared}) { face->setPowerScale(500); }
        QCOMPARE(low.calibratedPoint(3,100),QPointF(.751,.272));
        QCOMPARE(high.calibratedPoint(3,1000),QPointF(.751,.272));
        QCOMPARE(high.calibratedPoint(3,100),QPointF(.224,.28));
        QCOMPARE(shared.calibratedPoint(3,500),QPointF(.751,.272));
        high.setPowerScale(1500,2000.0); QCOMPARE(high.calibratedPoint(3,1000),QPointF(.751,.272));
        // Cross: the limit applies to Forward and Reflected, as MaxPower does.
        CrossNeedleItem cross; QVERIFY(cross.applyConfiguration({{"powerLimitW",50.0}})); cross.setPowerScale(500);
        QCOMPARE(cross.calibratedPoint(0,50),QPointF(.662,.083));
        CrossNeedleItem crossShared; crossShared.setPowerScale(100); QCOMPARE(cross.calibratedPoint(1,2),crossShared.calibratedPoint(1,4));
        // Power/SWR limit 50: 25 W lands where 50 W does on a 100 W scale.
        PowerSwrPresetItem limited,reference;
        QVERIFY(limited.applyConfiguration({{"powerLimitW",50.0},{"channels",settledChannels(limited,false)}}));
        QVERIFY(reference.applyConfiguration({{"channels",settledChannels(reference,false)}}));
        limited.setPowerScale(500); reference.setPowerScale(100);
        QCOMPARE(limited.calibratedPoint(0,25),QPointF(.5625,0));
        limited.resetForTxTransition(true); reference.resetForTxTransition(true);
        limited.pushBindingValue(MeterBinding::TxPower,25); reference.pushBindingValue(MeterBinding::TxPower,50);
        limited.advanceMeter(0); reference.advanceMeter(0);
        const double x=powerMarkerX(limited,QSize(360,144));
        QVERIFY(x>0); QVERIFY(qAbs(x-powerMarkerX(reference,QSize(360,144)))<1e-6);
        // Saved, restored and range checked (0 is the radio's rating).
        PowerSwrPresetItem copy; QVERIFY(copy.deserialize(limited.serialize())); QCOMPARE(copy.configuration()["powerLimitW"].toDouble(),50.0);
        for(double bad:{0.05,5000.5,-1.0}) { QVERIFY(!copy.applyConfiguration({{"powerLimitW",bad}})); }
        QVERIFY(!copy.applyConfiguration({{"powerLimitW","50"}}));
        QVERIFY(copy.applyConfiguration({{"powerLimitW",0.0}})); copy.setPowerScale(100); QCOMPARE(copy.calibratedPoint(0,50),QPointF(.5625,0));
    }
    void peakHoldMarkerUsesItsColour() {
        const QColor green(0,255,0);
        PowerSwrPresetItem power; QVERIFY(power.applyConfiguration({{"channels",settledChannels(power,true)},{"peakHoldColor","#ff00ff00"}}));
        CrossNeedleItem cross; QVERIFY(cross.applyConfiguration({{"channels",settledChannels(cross,true)},{"peakHoldColor","#ff00ff00"}}));
        for(CompositePresetItem* face:{static_cast<CompositePresetItem*>(&power),static_cast<CompositePresetItem*>(&cross)}) {
            face->setPowerScale(100); face->resetForTxTransition(true);
            face->pushBindingValue(MeterBinding::TxPower,100); face->advanceMeter(0); face->pushBindingValue(MeterBinding::TxPower,10); face->advanceMeter(100);
            QVERIFY(face->channelPeak(0)>face->channelValue(0));
            QVERIFY(paintsColour(*face,QSize(360,260),green,MeterItem::Layer::OverlayDynamic));
            QVERIFY(face->applyConfiguration({{"peakHoldColor",""}}));
            QVERIFY(!paintsColour(*face,QSize(360,260),green,MeterItem::Layer::OverlayDynamic));
        }
        AnanMultiMeterItem anan; QVERIFY(anan.applyConfiguration({{"channels",settledChannels(anan,true)},{"peakHoldColor","#ff00ff00"}}));
        for(int binding:anan.readingBindings()) { anan.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        anan.pushBindingValue(MeterBinding::SignalAvg,-40); anan.advanceMeter(0); anan.pushBindingValue(MeterBinding::SignalAvg,-100); anan.advanceMeter(100);
        QVERIFY(anan.channelPeak(0)>anan.channelValue(0));
        QVERIFY(paintsColour(anan,QSize(720,420),green,MeterItem::Layer::OverlayDynamic));
        QVERIFY(!anan.applyConfiguration({{"peakHoldColor","not a color"}}));
    }
    void powerScaleColourInksThePowerScale() {
        const QColor green(0,255,0);
        CrossNeedleItem cross; AnanMultiMeterItem anan;
        for(CompositePresetItem* face:{static_cast<CompositePresetItem*>(&cross),static_cast<CompositePresetItem*>(&anan)}) {
            face->resetForTxTransition(true);
            QVERIFY(!paintsColour(*face,QSize(720,420),green,MeterItem::Layer::Background));
            QVERIFY(face->applyConfiguration({{"powerScaleColor","#ff00ff00"}}));
            QVERIFY(paintsColour(*face,QSize(720,420),green,MeterItem::Layer::Background));
        }
        // Power/SWR has no needle power scale.
        PowerSwrPresetItem power; QVERIFY(!power.editableFields().contains("powerScaleColor"));
    }
    void otherNeedlesColourAndShadow() {
        AnanMultiMeterItem anan; CrossNeedleItem cross;
        const QString primaryAnan=anan.configuration()["channels"].toArray()[0].toObject()["color"].toString();
        QVERIFY(anan.applyConfiguration({{"subNeedleColor","#ff112233"}}));
        const QJsonArray channels=anan.configuration()["channels"].toArray();
        for(int i=0;i<7;++i) {
            const QString colour=channels[i].toObject()["color"].toString();
            if(i==0 || i==3) { QVERIFY(colour!=QStringLiteral("#ff112233")); } else { QCOMPARE(colour,QStringLiteral("#ff112233")); }
        }
        QCOMPARE(channels[0].toObject()["color"].toString(),primaryAnan);
        QVERIFY(cross.applyConfiguration({{"subNeedleColor","#ff112233"}}));
        QCOMPARE(cross.configuration()["channels"].toArray()[1].toObject()["color"].toString(),QStringLiteral("#ff112233"));
        QVERIFY(cross.configuration()["channels"].toArray()[0].toObject()["color"].toString()!=QStringLiteral("#ff112233"));
        // A needle's own color survives restore: the record carries channels.
        auto edited=cross.configuration()["channels"].toArray(); auto reflected=edited[1].toObject(); reflected["color"]="#ff445566"; edited[1]=reflected;
        QVERIFY(cross.applyConfiguration({{"channels",edited}}));
        CrossNeedleItem restored; QVERIFY(restored.deserialize(cross.serialize()));
        QCOMPARE(restored.configuration()["channels"].toArray()[1].toObject()["color"].toString(),QStringLiteral("#ff445566"));
        // Shadow off removes every needle shadow.
        const QColor ananShadow(0,0,0,150),crossShadow(0,0,0,12);
        for(int binding:anan.readingBindings()) { anan.setBindingSupport(binding,MeterItem::BindingSupport::Supported); }
        QVERIFY(anan.applyConfiguration({{"channels",settledChannels(anan,false)}}));
        anan.pushBindingValue(MeterBinding::SignalAvg,-73); anan.advanceMeter(0);
        cross.resetForTxTransition(true); QVERIFY(cross.applyConfiguration({{"channels",settledChannels(cross,false)}})); cross.pushBindingValue(MeterBinding::TxPower,50); cross.advanceMeter(0);
        QVERIFY(paintsColour(anan,QSize(720,420),ananShadow,MeterItem::Layer::OverlayDynamic));
        QVERIFY(paintsColour(cross,QSize(360,260),crossShadow,MeterItem::Layer::OverlayDynamic));
        QVERIFY(anan.applyConfiguration({{"shadow",false}})); QVERIFY(cross.applyConfiguration({{"shadow",false}}));
        QVERIFY(!paintsColour(anan,QSize(720,420),ananShadow,MeterItem::Layer::OverlayDynamic));
        QVERIFY(!paintsColour(cross,QSize(360,260),crossShadow,MeterItem::Layer::OverlayDynamic));
        QVERIFY(!anan.applyConfiguration({{"shadow","no"}}));
    }
    void darkModeUsesTheDarkFaceArtWhenPresent() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const QString base=dir.filePath("face.png"),dark=dir.filePath("face-dark.png");
        QImage art(1855,848,QImage::Format_RGB32); art.fill(Qt::blue); QVERIFY(art.save(base));
        art.fill(Qt::green); QVERIFY(art.save(dark));
        AnanMultiMeterItem face; face.setFaceArtBaseForTest(base);
        const QSize size(720,420); const QRectF skin=face.ananNeedleRect(size.width(),size.height());
        const double scale=skin.width()/1855;
        const QPoint corner=(skin.topLeft()+QPointF(30*scale,30*scale)).toPoint();
        QCOMPARE(face.faceArtPath(1000),base);
        QCOMPARE(rendered(face,size).pixelColor(corner),QColor(Qt::blue));
        QVERIFY(face.applyConfiguration({{"darkMode",true}}));
        QCOMPARE(face.faceArtPath(1000),dark);
        QCOMPARE(rendered(face,size).pixelColor(corner),QColor(Qt::green));
        // Without the -dark file the normal art is used.
        QVERIFY(QFile::remove(dark));
        QCOMPARE(face.faceArtPath(1000),base);
        QCOMPARE(rendered(face,size).pixelColor(corner),QColor(Qt::blue));
        AnanMultiMeterItem copy; QVERIFY(copy.deserialize(face.serialize())); QCOMPARE(copy.configuration()["darkMode"].toBool(),true);
        CrossNeedleItem cross; QVERIFY(cross.editableFields().contains("darkMode"));
    }
    void newItemsTakeTheThetisDefaults() {
        ContainerContentRegistry registry;
        const auto config=[&](const QString& type) {
            std::unique_ptr<MeterItem> item(registry.createMeterItem(registry.makeEntry(type),nullptr));
            return qobject_cast<CompositePresetItem*>(item.get())->configuration();
        };
        const auto name=[](QRgb rgb) { return QColor::fromRgba(rgb).name(QColor::HexArgb); };
        const QJsonObject anan=config("meter.ananMulti");
        QCOMPARE(anan["powerLimitW"].toDouble(-1),kAnanThetisDefaults.powerLimitW);
        QCOMPARE(anan["powerScaleColor"].toString(),QStringLiteral("#ff808080"));
        QCOMPARE(anan["peakHoldColor"].toString(),QStringLiteral("#ffff0000"));
        QCOMPARE(anan["peakValueColor"].toString("x"),QString());
        QCOMPARE(anan["subNeedleColor"].toString(),name(kAnanThetisDefaults.subNeedleColour));
        QCOMPARE(anan["shadow"].toBool(false),true); QCOMPARE(anan["darkMode"].toBool(true),false);
        const QJsonObject cross=config("meter.crossNeedle");
        QCOMPARE(cross["powerScaleColor"].toString(),QStringLiteral("#ff808080"));
        QCOMPARE(cross["subNeedleColor"].toString(),QStringLiteral("#ff000000"));
        QCOMPARE(cross["peakHoldColor"].toString(),QStringLiteral("#ffff0000"));
        const QJsonObject power=config("meter.powerSwr");
        QCOMPARE(power["peakHoldColor"].toString(),QStringLiteral("#ffff0000"));
        QCOMPARE(power["peakValueColor"].toString(),QStringLiteral("#ffff0000"));
        QCOMPARE(power["powerLimitW"].toDouble(-1),0.0);
        // A face built in code (a saved record's starting point) keeps blanks.
        AnanMultiMeterItem plain; QCOMPARE(plain.configuration()["powerScaleColor"].toString("x"),QString());
    }
    void mmioVariablesDriveTheirNeedles() {
        RadioModel model(RadioModel::Role::Remote);
        MeterPoller poller;
        poller.setMainPowerMeter(model.mainPowerMeter());
        poller.setInTx(true);
        MeterWidget widget;
        auto* cross=new CrossNeedleItem(&widget); QVERIFY(cross->applyConfiguration({{"channels",settledChannels(*cross,false)}}));
        cross->setMmioBinding(1,QUuid::createUuid(),QStringLiteral("reflected"));
        widget.addItem(cross); widget.resetForTxTransition(true);
        widget.updateMmioValue(cross,1,7.0); widget.updateMeterValue(MeterBinding::TxReversePower,15.0); widget.updateMeterValue(MeterBinding::TxPower,40.0);
        cross->advanceMeter(0);
        QVERIFY(cross->channelHasReading(1)); QCOMPARE(cross->channelValue(1),7.0);
        // Forward still follows the radio.
        QCOMPARE(cross->channelValue(0),40.0);
        QCOMPARE(cross->readingBindings(), QSet<int>{MeterBinding::TxPower});
        const QString radioPower = QStringLiteral("Radio · sample age unknown");
        QCOMPARE(poller.measurementDescription(cross), radioPower);
        widget.updateMmioValue(cross,1,-400.0,QStringLiteral("External meter source is unavailable."));
        cross->advanceMeter(100); QVERIFY(!cross->channelHasReading(1));
        QCOMPARE(poller.measurementDescription(cross), radioPower);
        cross->setMmioBinding(1, {}, {});
        QVERIFY(poller.measurementDescription(cross).contains(QStringLiteral("Reflected · Radio")));
        auto* anan=new AnanMultiMeterItem(&widget); QVERIFY(anan->applyConfiguration({{"channels",settledChannels(*anan,false)}}));
        anan->setMmioBinding(4,QUuid::createUuid(),QStringLiteral("swr"));
        widget.addItem(anan);
        widget.updateMmioValue(anan,4,2.5); widget.updateMeterValue(MeterBinding::TxSwr,1.2);
        anan->advanceMeter(0); QCOMPARE(anan->channelValue(4),2.5);
        QCOMPARE(poller.measurementDescription(anan), radioPower);
        anan->setMmioBinding(3,QUuid::createUuid(),QStringLiteral("power"));
        QVERIFY(poller.measurementDescription(anan).isEmpty());
        anan->setMmioBinding(4, {}, {});
        QCOMPARE(poller.measurementDescription(anan), QStringLiteral("SWR · Radio · sample age unknown"));
        // Power/SWR reads one variable: index 1 is not a needle.
        PowerSwrPresetItem power; power.setSecondaryValue(1,3.0); power.advanceMeter(0); QVERIFY(!power.channelHasReading(1));
    }
    void editorOffersTheOptions() {
        ContainerContentRegistry registry; ContentPropertyEditor editor(registry);
        ContentEntry edited; connect(&editor,&ContentPropertyEditor::entryEdited,this,[&](const ContentEntry& e) { edited=e; });
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.ananMulti")));
        auto* limit=editor.findChild<QDoubleSpinBox*>(QStringLiteral("powerLimitW")); QVERIFY(limit);
        QCOMPARE(limit->specialValueText(),QStringLiteral("Radio rating")); QCOMPARE(limit->value(),0.0); QCOMPARE(limit->maximum(),5000.0);
        for(const char* key:{"powerScaleColor","peakHoldColor","peakValueColor","subNeedleColor","shadow","darkMode"}) { QVERIFY2(editor.findChild<QWidget*>(QLatin1String(key)),key); }
        limit->setValue(250); QCOMPARE(edited.config["properties"].toObject()["powerLimitW"].toDouble(),250.0);
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.powerSwr")));
        QVERIFY(editor.findChild<QDoubleSpinBox*>(QStringLiteral("powerLimitW"))); QVERIFY(editor.findChild<QWidget*>(QStringLiteral("peakValueColor")));
        QVERIFY(!editor.findChild<QWidget*>(QStringLiteral("subNeedleColor")));
    }
    void classicCrossNeedleIntersectionsStayOnStraightSwrLines() {
        CrossNeedleItem face;
        face.applyNewItemDefaults();
        const QRectF dial(0,0,1000,782);
        for (int scale : {10,100,500}) {
            face.setPowerScale(scale);
            for (double swr : {1.1,1.2,1.5,2.,3.,5.,8.}) {
                const double ratio=std::pow((swr-1)/(swr+1),2);
                const double maximum=scale*std::min(1.,.2/ratio);
                const auto intersection=[&](double power) {
                    const QLineF forward(face.needlePivot(0,dial),face.needleTip(0,power,dial));
                    const QLineF reflected(face.needlePivot(1,dial),face.needleTip(1,power*ratio,dial));
                    QPointF point;
                    if (forward.intersects(reflected,&point)!=QLineF::BoundedIntersection) { return QPointF(); }
                    return point;
                };
                const QLineF guide(intersection(0),intersection(maximum));
                QVERIFY(!guide.p2().isNull());
                QVERIFY(dial.contains(guide.p2()));
                QVERIFY(guide.length()>100);
                for (int i=1;i<20;++i) {
                    const QPointF point=intersection(maximum*i/20.);
                    QVERIFY(!point.isNull());
                    QVERIFY(dial.contains(point));
                    const QPointF delta=point-guide.p1();
                    QVERIFY(std::abs(delta.x()*guide.dy()-delta.y()*guide.dx())/guide.length()<.01);
                }
            }
        }
    }
    void classicDialIsAbsentFromBothOldRecords() {
        ContainerContentRegistry registry;
        for (const auto& type : {QStringLiteral("meter.ananMulti"),QStringLiteral("meter.crossNeedle")}) {
            auto entry=registry.makeEntry(type);
            auto props=entry.config["properties"].toObject();
            auto old=QJsonDocument::fromJson(entry.config["legacyRecord"].toString().toUtf8()).object();
            QVERIFY(props.take("classicDial").toBool());
            QVERIFY(old.take("classicDial").toBool());
            entry.config["properties"]=props;
            entry.config["legacyRecord"]=QString::fromUtf8(QJsonDocument(old).toJson(QJsonDocument::Compact));
            std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr));
            const auto* face=qobject_cast<CompositePresetItem*>(item.get());
            QVERIFY(face);
            QCOMPARE(face->configuration()["classicDial"],QJsonValue(false));
        }
    }
    void classicPowerPairMustBeLiveMatchedAndInRange() {
        CrossNeedleItem face;
        face.applyNewItemDefaults();
        face.resetForTxTransition(true);
        int tick=0;
        const auto pair=[&](double forward,double reverse) {
            face.setValue(forward);
            face.pushBindingValue(MeterBinding::TxReversePower,reverse);
            face.confirmRadioPowerPair(forward,reverse);
            face.advanceMeter(tick+=200);
        };
        pair(5,.2);
        QVERIFY(face.crossGuidesAvailable());
        pair(75,18.75);
        QVERIFY(face.crossGuidesAvailable());
        pair(100,100./9);
        QVERIFY(face.crossGuidesAvailable());
        pair(40,25);
        QVERIFY(!face.crossGuidesAvailable());
        pair(101,5);
        QVERIFY(!face.crossGuidesAvailable());
        pair(0,0);
        QVERIFY(!face.crossGuidesAvailable());
        pair(50,3);
        face.setValue(51);
        QVERIFY(!face.crossGuidesAvailable());
        face.confirmRadioPowerPair(50,3);
        QVERIFY(!face.crossGuidesAvailable());
        pair(50,3);
        face.setBindingUnavailable(MeterBinding::TxReversePower,"offline");
        QVERIFY(!face.crossGuidesAvailable());
        face.setBindingUnavailable(MeterBinding::TxReversePower,{});
        pair(50,3);
        face.resetForTxTransition(false);
        face.resetForTxTransition(true);
        QVERIFY(!face.crossGuidesAvailable());
        pair(50,3);
        face.setMmioBinding(1,QUuid::createUuid(),QStringLiteral("different sensor"));
        QVERIFY(!face.crossGuidesAvailable());
    }
    void classicCrossRejectsReversedSmoothedReadings() {
        CrossNeedleItem face;
        face.applyNewItemDefaults();
        auto channels=settledChannels(face,false);
        auto fwd=channels[0].toObject();
        fwd["attack"]=.01;
        channels[0]=fwd;
        QVERIFY(face.applyConfiguration({{"channels",channels}}));
        face.resetForTxTransition(true);
        face.setValue(50);
        face.pushBindingValue(MeterBinding::TxReversePower,10);
        face.confirmRadioPowerPair(50,10);
        face.advanceMeter(0);
        QVERIFY(face.channelValue(0)<face.channelValue(1));
        QVERIFY(!face.crossGuidesAvailable());
    }
    void classicAnanUsesAssignedSignalBinding() {
        AnanMultiMeterItem face;
        face.applyNewItemDefaults();
        face.setBindingId(MeterBinding::TxPower);
        const auto baseline=face.calibratedPoint(0,-90);
        face.setAboveS9Frequency(true);
        QCOMPARE(face.calibratedPoint(0,-90),baseline);
        face.setBindingId(MeterBinding::SignalAvg);
        QVERIFY(face.calibratedPoint(0,-90)!=baseline);
    }
    void classicWattTicksUsePlainNumbersAtAmplifierScale()
    {
        AnanMultiMeterItem anan;
        CrossNeedleItem cross;
        for (auto* face : QList<CompositePresetItem*>{&anan, &cross}) {
            face->applyNewItemDefaults();
            face->setRect(0, 0, 1, 1);
            face->setPowerScale(100);
            face->setPowerScale(1500, 2000.0);
            const QString capture = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
            if (!capture.isEmpty()) {
                QVERIFY(QDir().mkpath(capture));
                const QString name = face == &anan ? QStringLiteral("/anan.png") : QStringLiteral("/cross.png");
                QVERIFY(rendered(*face, {720, 580}).save(capture + name));
            }
            TextPaintDevice device({720, 580}, 1);
            paintBoth(*face, device, {720, 580});
            QStringList labels;
            for (const auto& run : device.texts()) {
                labels.append(run.value);
                QVERIFY2(!run.value.contains(QStringLiteral("e+"), Qt::CaseInsensitive), qPrintable(run.value));
            }
            QVERIFY2(labels.contains(QStringLiteral("2000")), qPrintable(labels.join(" ")));
            if (face == &anan) {
                QVERIFY(labels.contains(QStringLiteral("1333")));
            } else {
                QVERIFY(labels.contains(QStringLiteral("400")));
                QVERIFY(!face->crossGuidesAvailable());
            }
        }
    }

    void classicDarkCrossAlloy()
    {
        CrossNeedleItem cross;
        cross.applyNewItemDefaults();
        cross.setRect(0, 0, 1, 1);
        cross.setPowerScale(100);
        QVERIFY(cross.applyConfiguration({{"channels", settledChannels(cross, false)}}));
        const QRectF dial(0, 0, 1000, 782);
        const QPointF tip = cross.needleTip(0, 60, dial);
        const QString dir = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        if (!dir.isEmpty()) { QVERIFY(QDir().mkpath(dir)); }
        QVERIFY(cross.applyConfiguration({{"darkMode", true}}));
        QCOMPARE(cross.needleTip(0, 60, dial), tip);
        cross.resetForTxTransition(true);
        cross.setValue(60);
        cross.pushBindingValue(MeterBinding::TxReversePower, 2.4);
        cross.advanceMeter(200);
        for (bool paired : {false, true}) {
            if (paired) {
                cross.confirmRadioPowerPair(60, 2.4);
                cross.advanceMeter(400);
            }
            QCOMPARE(cross.crossGuidesAvailable(), paired);
            for (const QSize size : {QSize(360, 260), QSize(960, 800)}) {
                TextPaintDevice device(size, 1);
                paintBoth(cross, device, size);
                QStringList labels;
                for (const auto& run : device.texts()) { labels.append(run.value); }
                QVERIFY(labels.contains("NEREUS"));
                QCOMPARE(labels.contains("SWR --"), !paired);
                QCOMPARE(labels.contains("1.5"), paired);
                const QImage face = rendered(cross, size);
                // The countersinks, bright crowns and slots must survive at
                // container size. Sample both lower corners away from the rim.
                for (double x : {.09, .91}) {
                    const double w = (size.height() - 2 * size.width() * .065) / .782;
                    const QPointF centre(size.width() * .5 + w * (x - .5),
                                         size.height() * .5 + w * .782 * .383);
                    const int radius = qRound(.034 * w);
                    int bright = 0;
                    int dark = 0;
                    for (int dy = -radius; dy <= radius; ++dy) {
                        for (int dx = -radius; dx <= radius; ++dx) {
                            const int level = qGray(face.pixel(centre.toPoint() + QPoint(dx, dy)));
                            if (level > 165) { ++bright; }
                            if (level < 35) { ++dark; }
                        }
                    }
                    QVERIFY(bright > radius && dark > radius);
                }
                if (!dir.isEmpty()) {
                    const QString name = paired ? "/alloy-pair-" : "/alloy-single-";
                    QVERIFY(face.save(dir + name + QString::number(size.width()) + ".png"));
                }
            }
        }
        cross.resetForTxTransition(false);
        cross.setPowerScale(1500, 2000.0);
        QVERIFY(!cross.crossGuidesAvailable());
        if (!dir.isEmpty()) {
            QVERIFY(rendered(cross, {720, 580}).save(dir + "/alloy-amp.png"));
        }
    }

    void classicCrossGuidesRequireConfirmationForTheDisplayedPair()
    {
        CrossNeedleItem cross;
        cross.applyNewItemDefaults();
        cross.setRect(0, 0, 1, 1);
        cross.setPowerScale(100);
        QVERIFY(cross.applyConfiguration({{"channels", settledChannels(cross, false)}}));
        cross.resetForTxTransition(true);
        cross.setValue(60);
        cross.pushBindingValue(MeterBinding::TxReversePower, 2.4);
        cross.advanceMeter(200);
        const QString capture = qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        for (bool paired : {false, true}) {
            if (paired) {
                cross.confirmRadioPowerPair(60, 2.4);
                cross.advanceMeter(400);
            }
            QCOMPARE(cross.crossGuidesAvailable(), paired);
            const QSize size(720, 580);
            TextPaintDevice device(size, 1);
            paintBoth(cross, device, size);
            QStringList text;
            for (const auto& run : device.texts()) {
                text.append(run.value);
            }
            QCOMPARE(text.contains(QStringLiteral("SWR --")), !paired);
            QCOMPARE(text.contains(QStringLiteral("1.5")), paired);
            if (!capture.isEmpty()) {
                QVERIFY(QDir().mkpath(capture));
                const QString file = paired ? QStringLiteral("/paired.png") : QStringLiteral("/unpaired.png");
                QVERIFY(rendered(cross, size).save(capture + file));
            }
        }
    }

    void classicMilliwattScalesAndCustomUnits() {
        CrossNeedleItem face;
        face.applyNewItemDefaults();
        face.setRect(0,0,1,1);
        auto channels=settledChannels(face,false);
        auto custom=channels[1].toObject();
        custom["units"]="kW";
        custom["name"]="Return";
        channels[1]=custom;
        QVERIFY(face.applyConfiguration({{"channels",channels},{"powerLimitW",.1}}));
        face.resetForTxTransition(true);
        const QRectF dial(0,0,1000,782);
        QVERIFY(face.calibratedPoint(0,.005)!=face.calibratedPoint(0,.01));
        QVERIFY(face.needleTip(0,.005,dial)!=face.needleTip(0,.01,dial));
        face.setValue(.08);
        face.pushBindingValue(MeterBinding::TxReversePower,.02);
        face.confirmRadioPowerPair(.08,.02);
        face.advanceMeter(0);
        QVERIFY(!face.crossGuidesAvailable());
        TextPaintDevice device({720,580},1);
        paintBoth(face,device,{720,580});
        QStringList text;
        for (const auto& run:device.texts()) { text.append(run.value); }
        QVERIFY(text.join(" ").contains("Return"));
        QVERIFY(text.join(" ").contains("0.0200 kW"));
    }
    void classicScalesAndNeedlesShareGeometry() {
        AnanMultiMeterItem anan;
        CrossNeedleItem cross;
        const QRectF dial(0,0,720,330);
        for (CompositePresetItem* face : QList<CompositePresetItem*>{&anan,&cross}) {
            face->applyNewItemDefaults();
            face->setRect(0,0,1,1);
            QVERIFY(face->configuration()["classicDial"].toBool());
            QVERIFY(!face->applyConfiguration({{"classicDial","invalid"}}));
            const QSize size=face==&anan ? QSize(480,285) : QSize(360,285);
            const auto countPixels=[&](const QImage& image, auto matches) {
                int count=0;
                for (int y=0;y<image.height();++y) {
                    for (int x=0;x<image.width();++x) {
                        if (matches(image.pixelColor(x,y))) { ++count; }
                    }
                }
                return count;
            };
            if (face==&cross) {
                face->resetForTxTransition(true);
                face->setValue(65);
                face->pushBindingValue(MeterBinding::TxReversePower,3.5);
                face->confirmRadioPowerPair(65,3.5);
                face->advanceMeter(0);
                QVERIFY(face->crossGuidesAvailable());
            }
            const QImage day=rendered(*face,size);
            const auto paper=[](QColor c) { return c.red()>220 && c.green()>200 && c.blue()<235; };
            QVERIFY(countPixels(day,paper)>size.width()*size.height()/4);
            if (face==&cross) {
                // Green contours between the watt scales must have a visible length.
                QVERIFY(countPixels(day,[](QColor c) { return c.green()>c.red()+40 && c.green()>c.blue()+24; })>80);
            }
            QVERIFY(face->applyConfiguration({{"darkMode",true}}));
            QVERIFY(countPixels(rendered(*face,size),paper)<size.width()*size.height()/10);
        }
        QCOMPARE(anan.needlePivot(0,dial),anan.needlePivot(3,dial));
        QCOMPARE(anan.needlePivot(0,dial),anan.needlePivot(1,dial));
        QVERIFY(anan.needlePivot(0,dial).y()>dial.bottom());
        QVERIFY(cross.needlePivot(0,dial)!=cross.needlePivot(1,dial));
    }

    void classicDialsSupportBothFinishes() {
        ContainerContentRegistry registry; ContentPropertyEditor editor(registry);
        auto entry=registry.makeEntry(QStringLiteral("meter.ananMulti"));
        editor.setEntry(entry);
        auto* dark=editor.findChild<QCheckBox*>(QStringLiteral("darkMode")); QVERIFY(dark);
        auto* classic=editor.findChild<QCheckBox*>(QStringLiteral("classicDial")); QVERIFY(classic);
        QVERIFY(classic->isChecked());
        QVERIFY(dark->isEnabled());
        classic->setChecked(false);
        QVERIFY(!dark->isEnabled());
        classic->setChecked(true);
        QVERIFY(dark->isEnabled());
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr));
        auto* face=qobject_cast<CompositePresetItem*>(item.get()); QVERIFY(face);
        QVERIFY(face->darkFaceArtAvailable());
        const QString reason=QStringLiteral("No artwork is available for this option");
        auto config=face->configuration(); config["darkMode"]=true; QVERIFY(face->applyConfiguration(config));
        AnanMultiMeterItem copy; QVERIFY(copy.deserialize(face->serialize()));
        QVERIFY(copy.configuration()["darkMode"].toBool());
        // With dark art beside the face's art, the option is live.
        QTemporaryDir dir; QImage art(8,8,QImage::Format_RGB32); art.fill(Qt::gray);
        QVERIFY(art.save(dir.filePath("face.png"))); QVERIFY(art.save(dir.filePath("face-dark.png")));
        face->setFaceArtBaseForTest(dir.filePath("face.png")); QVERIFY(face->darkFaceArtAvailable());

        ImageItem anan; anan.setImagePath(QStringLiteral(":/meters/ananMM.png"));
        ImageItemEditor imageEditor; imageEditor.setItem(&anan);
        auto* imageDark=imageEditor.findChild<QCheckBox*>(QStringLiteral("imageDarkMode")); QVERIFY(imageDark);
        QVERIFY(!imageDark->isEnabled()); QCOMPARE(imageDark->toolTip(),reason);
        ImageItem own; own.setImagePath(dir.filePath("face.png")); imageEditor.setItem(&own);
        QVERIFY(imageDark->isEnabled()); QVERIFY(imageDark->toolTip()!=reason);
    }
    void paletteRoundtrips() {
        ContainerContentRegistry registry; int complete=0;
        for(const auto& descriptor:registry.descriptors()) {
            if(!descriptor.typeId.startsWith("meter.")) { continue; }
            ContentEntry entry=registry.makeEntry(descriptor.typeId);
            // meter.adcMax is created: its bar veils itself with the one reason.
            if(descriptor.typeId=="meter.adcMax") { QVERIFY(descriptor.available); std::unique_ptr<MeterItem> adc(registry.createMeterItem(entry,nullptr)); QVERIFY(adc); QCOMPARE(adc->bindingUnavailableReason(-1),QStringLiteral("ADC magnitude is not available")); }
            std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr)); QVERIFY2(item,qPrintable(descriptor.typeId));
            if(auto* face=qobject_cast<CompositePresetItem*>(item.get())) {
                auto edit=face->configuration(); if(face->editableFields().contains("title")) { edit["title"]="Edited | title"; } if(face->editableFields().contains("backdropColor")) { edit["backdropColor"]="#ff102030"; } edit["future"]=QJsonObject{{"keep",true}}; edit["faceHeight"]=320;
                QVERIFY(face->applyConfiguration(edit)); QCOMPARE(face->preferredFaceHeight(),320); QVERIFY(face->minimumFaceSize().width()>=260);
                const QString before=face->serialize(); QVERIFY(!face->applyConfiguration({{"w",-1}})); QCOMPARE(face->serialize(),before);
                if(!edit["channels"].toArray().isEmpty()) { auto channels=edit["channels"].toArray(); auto c=channels[0].toObject(); c["attack"]=2; channels[0]=c; QVERIFY(!face->applyConfiguration({{"channels",channels}})); QCOMPARE(face->serialize(),before); }
            } else if(auto* face=qobject_cast<BarPresetItem*>(item.get())) { QVERIFY(face->applyConfiguration({{"label","Edited | title"},{"titleColor","#ffff0000"},{"attack",.4},{"decay",.2},{"future",QJsonObject{{"keep",true}}}})); }
            ContentEntry saved=registry.captureMeterItem(*item,entry); QCOMPARE(saved.config["legacyRecord"],entry.config["legacyRecord"]);
            std::unique_ptr<MeterItem> copy(registry.createMeterItem(saved,nullptr)); QVERIFY(copy); QCOMPARE(copy->serialize(),item->serialize());
            std::unique_ptr<ItemGroup> group(ItemGroup::createCompletePreset(descriptor.typeId)); QCOMPARE(group->items().size(),1); ++complete;
        }
        QVERIFY(complete>=29);
    }
    void allBarCalibrationsAndAbsence() {
        struct Row { const char* flavor; int primary,secondary; double low,middle,high,x; const char* units; };
        // Numeric oracle transcribed from the saved source audit, never generated by product helpers.
        const QList<Row> rows{{"Comp",115,104,-30,0,12,.665,"dB"},{"Eq",116,106,-30,0,12,.665,"dB"},{"Leveler",117,107,-30,0,12,.665,"dB"},{"Cfc",118,111,-30,0,12,.665,"dB"},{"CfcGain",112,-1,0,20,25,.8,"dB"},{"LevelerGain",108,-1,0,20,25,.8,"dB"},{"AlcGain",109,-1,0,20,25,.8,"dB"},{"AlcGroup",110,-1,-30,0,25,.5,"dB"},{"Agc",5,6,-125,0,125,.5,"dB"},{"AgcGain",4,-1,-50,100,125,.857,"dB"},{"Signal",0,-1,-133,-73,-13,.5,"dBm"},{"SignalAvg",1,-1,-133,-73,-13,.5,"dBm"},{"SignalMaxBin",7,-1,-133,-73,-13,.5,"dBm"},{"Adc",2,3,-120,-20,0,.8333,"dBFS"},{"AdcMax",-1,-1,0,25000,32768,.8333,""},{"PbSnr",8,-1,0,50,60,.8333,"dB"}};
        for(const Row& row:rows) { BarPresetItem face; QVERIFY(face.configureVariant(row.flavor)); QCOMPARE(face.bindingId(),row.primary); QCOMPARE(face.configuration()["secondaryBindingId"].toInt(),row.secondary); QCOMPARE(face.calibratedPosition(row.low),0.0); QVERIFY(qAbs(face.calibratedPosition(row.middle)-row.x)<1e-10); QCOMPARE(face.calibratedPosition(row.high),.99); QCOMPARE(face.configuration()["units"].toString(),QString::fromLatin1(row.units));
            if(row.primary>=0) { face.pushBindingValue(row.primary,-400); face.advanceMeter(0); QVERIFY(!face.hasPrimaryReading()); face.pushBindingValue(row.primary,row.middle); face.advanceMeter(100); QVERIFY(face.hasPrimaryReading()); }
        }
        for(bool mic:{true,false}) { BarPresetItem face; if(mic) { face.configureAsMic(); } else { face.configureAsAlc(); } const int average=mic?103:105,peak=mic?113:114;
            face.pushBindingValue(peak,-400); face.pushBindingValue(average,-400); face.advanceMeter(0); QVERIFY(!face.hasPrimaryReading()); QVERIFY(!face.hasAverageReading());
            face.setBindingUnavailable(peak,"Remote independent peak unavailable"); face.pushBindingValue(average,-12); face.advanceMeter(100); QVERIFY(face.hasAverageReading()); QVERIFY(!face.hasPrimaryReading());
            face.resetForTxTransition(false); face.pushBindingValue(average,-400); face.advanceMeter(200); QVERIFY(!face.hasAverageReading());
        }
        BarPresetItem locked; locked.configureAsMic(); QVERIFY(locked.applyConfiguration({{"minValue",-50},{"maxValue",50}})); QCOMPARE(locked.calibratedPosition(-30),0.0); QCOMPARE(locked.calibratedPosition(0),.665); QCOMPARE(locked.calibratedPosition(12),.99);
        BarPresetItem custom; custom.configureAsCustom(999,-500,10,"Custom"); custom.pushBindingValue(999,-400); custom.advanceMeter(0); QVERIFY(custom.hasPrimaryReading());
    }
    void familySourceTraces() {
        PowerSwrPresetItem power; CrossNeedleItem cross; AnanMultiMeterItem anan; MagicEyePresetItem eye;
        QCOMPARE(power.readingBindings(),(QSet<int>{100,102})); QCOMPARE(cross.readingBindings(),(QSet<int>{100,101})); QCOMPARE(anan.readingBindings(),(QSet<int>{1,200,201,100,102,109,110}));
        for(auto* face:{static_cast<CompositePresetItem*>(&power),static_cast<CompositePresetItem*>(&cross),static_cast<CompositePresetItem*>(&anan),static_cast<CompositePresetItem*>(&eye)}) { QVERIFY(face->applyConfiguration({{"channels",configuredChannels(*face)}})); }
        power.pushBindingValue(100,100); power.pushBindingValue(102,3); power.advanceMeter(0); QCOMPARE(power.channelValue(0),80.0); QCOMPARE(power.channelValue(1),2.6);
        power.pushBindingValue(100,0); power.advanceMeter(100); QCOMPARE(power.channelValue(0),72.0); QCOMPARE(power.channelPeak(0),80.0);
        cross.pushBindingValue(100,100); cross.pushBindingValue(101,10); cross.advanceMeter(0); QCOMPARE(cross.channelValue(0),20.0); QCOMPARE(cross.channelValue(1),2.0);
        cross.pushBindingValue(100,0); cross.advanceMeter(100); QCOMPARE(cross.channelValue(0),18.0); QCOMPARE(cross.channelPeak(0),20.0);
        eye.pushBindingValue(1,-73); eye.advanceMeter(0); QVERIFY(qAbs(eye.channelValue(0)+116.2)<1e-10); eye.pushBindingValue(1,-127); eye.advanceMeter(100); QVERIFY(qAbs(eye.channelValue(0)+116.74)<1e-10);
        anan.pushBindingValue(1,-73); anan.pushBindingValue(200,15); anan.pushBindingValue(201,10); anan.pushBindingValue(100,100); anan.pushBindingValue(110,0); anan.advanceMeter(0);
        QCOMPARE(anan.channelValue(0),-83.8); QCOMPARE(anan.channelValue(1),11.0); QCOMPARE(anan.channelValue(2),2.0); QCOMPARE(anan.channelValue(3),20.0); QCOMPARE(anan.channelValue(6),-24.0);
        QVERIFY(anan.channelVisible(0)); QVERIFY(!anan.channelVisible(3)); anan.resetForTxTransition(true); QVERIFY(!anan.channelVisible(0)); QVERIFY(anan.channelVisible(3)); QVERIFY(!anan.channelHasReading(3));
        QVERIFY(anan.applyConfiguration({{"displayGroup",3}})); QVERIFY(anan.channelVisible(6)); QVERIFY(!anan.channelVisible(3)); QCOMPARE(anan.calibratedPoint(1,12.5),QPointF(.605,.772)); QCOMPARE(anan.calibratedPoint(6,-30),QPointF(.295,.804));
        for(int rating:{1,5,10,30,100,200,500}) { power.setPowerScale(rating); QCOMPARE(power.calibratedPoint(0,rating),QPointF(.75,0)); cross.setPowerScale(rating); QCOMPARE(cross.calibratedPoint(0,rating),QPointF(.662,.083)); }
        power.setPowerScale(5); QCOMPARE(power.calibratedPoint(0,.25),QPointF(.1875,0));
        cross.setPowerScale(100); const QRectF r(0,0,400,312.8); const QPointF pivot=cross.needlePivot(0,r); QCOMPARE(pivot,QPointF(328.8,347.5208));
        // Source angular algorithm with width-derived radii: independent oracle at 0W.
        const double angle=std::atan2(347.5208-.732*312.8,328.8-.052*400)+M_PI;
        const QPointF expected=pivot+QPointF(std::cos(angle)*324,std::sin(angle)*324); QVERIFY(QLineF(expected,cross.needleTip(0,0,r)).length()<1e-9);
        cross.setBindingUnavailable(101,"No reflected sample"); QVERIFY(!cross.channelHasReading(1)); QVERIFY(cross.channelHasReading(0));
    }
    void signalFrequencyAndConcreteControls() {
        SignalTextPresetItem signal; signal.setUnitMode(MeterItem::MeterUnit::S); QCOMPARE(signal.signalReadout(-73),QStringLiteral("S9")); signal.setAboveS9Frequency(true); QCOMPARE(signal.signalReadout(-93),QStringLiteral("S9")); QCOMPARE(signal.signalReadout(-66),QStringLiteral("S9+20"));
        ContestPresetItem contest; QCOMPARE(contest.internalItems().size(),4); QVERIFY(contest.vfoDisplay()->unavailableText().contains("No live")); contest.setFrequency(14200123); QCOMPARE(contest.vfoDisplay()->frequency(),qint64(14200123)); contest.setUnavailableText({});
        RadioModel model; model.addSlice(); model.addSlice(); model.setActiveSliceById(1);
        auto* a=model.sliceById(0); auto* b=model.sliceById(1); a->setFrequency(14100000); b->setFrequency(3700000);
        ContainerButtonDispatcher::Hooks hooks; bool held=false; hooks.sliceRefusal=[&](int) { return held?QStringLiteral("This slice is held by another device"):QString(); };
        ContainerButtonDispatcher dispatcher(&model,std::move(hooks)); dispatcher.applySliceAvailability(contest.bandButtons(),1); dispatcher.applySliceAvailability(contest.modeButtons(),1);
        QObject::connect(contest.bandButtons(),&BandButtonItem::bandClicked,&contest,[&](int band) { dispatcher.clickBand(band,1); });
        QObject::connect(contest.modeButtons(),&ModeButtonItem::modeClicked,&contest,[&](int mode) { if(dispatcher.sliceFor(1)) { a->setDspMode(SliceModel::modeFromName(ModeButtonItem::modeLabel(mode))); } });
        QSignalSpy bands(contest.bandButtons(),&BandButtonItem::bandClicked),modes(contest.modeButtons(),&ModeButtonItem::modeClicked);
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(35,98),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier),release(QEvent::MouseButtonRelease,QPointF(35,98),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QVERIFY(contest.handleMousePress(&press,360,280)); QVERIFY(contest.handleMouseRelease(&release,360,280)); QCOMPARE(bands.count(),1); QCOMPARE(bandFromFrequency(a->frequency()),Band::Band160m); QCOMPARE(b->frequency(),3700000.0);
        held=true; dispatcher.applySliceAvailability(contest.bandButtons(),1); contest.handleMousePress(&press,360,280); contest.handleMouseRelease(&release,360,280); QCOMPARE(bands.count(),1); held=false; dispatcher.applySliceAvailability(contest.bandButtons(),1);
        QMouseEvent mp(QEvent::MouseButtonPress,QPointF(35,195),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier),mr(QEvent::MouseButtonRelease,QPointF(35,195),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QVERIFY(contest.handleMousePress(&mp,360,280)); QVERIFY(contest.handleMouseRelease(&mr,360,280)); QCOMPARE(modes.count(),1); QCOMPARE(a->dspMode(),DSPMode::LSB);
        contest.setPreviewInert(true); QVERIFY(!contest.handleMousePress(&press,360,280)); contest.bandButtons()->handleMousePress(&press,360,280); contest.bandButtons()->handleMouseRelease(&release,360,280); QCOMPARE(bands.count(),1); QVERIFY(contest.bandButtons()->signalsBlocked());
    }
    void pollerReplayAbsenceAndMmio() {
        RadioModel model(RadioModel::Role::Remote); model.setStationConnectionState(ConnectionState::Connected);
        MeterPoller poller; poller.setPaReadingsModel(&model); poller.setRadioStatus(&model.radioStatus());
        MeterWidget live, replacement; auto* power=new PowerSwrPresetItem(&live); live.addItem(power); poller.addTarget(&live);
        poller.setInTx(true); model.radioStatus().setPowerReadings(50,2,1.5); QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection)); live.advanceMeters(0); QVERIFY(power->channelHasReading(0));
        poller.setInTx(false); poller.removeTarget(&live);
        auto* fresh=new PowerSwrPresetItem(&replacement); replacement.addItem(fresh); auto* mic=new BarPresetItem(&replacement); mic->configureAsMic(); replacement.addItem(mic); poller.addTarget(&replacement); replacement.advanceMeters(100);
        QVERIFY(!fresh->channelHasReading(0)); QVERIFY(!fresh->channelHasReading(1)); QVERIFY(!mic->hasPrimaryReading()); QVERIFY(!mic->hasAverageReading());
        model.setStationConnectionState(ConnectionState::Disconnected); poller.replayReadings(&replacement,{}); replacement.advanceMeters(200); QVERIFY(!fresh->channelHasReading(0));
        BarPresetItem custom; custom.configureAsCustom(MeterBinding::SignalPeak,-500,100,"MMIO"); custom.setMmioBinding(QUuid::createUuid(),"Reading"); custom.pushBindingValue(MeterBinding::SignalPeak,-400); custom.advanceMeter(0); QVERIFY(custom.hasPrimaryReading()); QVERIFY(!custom.isNoReading(-400)); custom.setBindingUnavailable(MeterBinding::SignalPeak,"Missing numeric MMIO source"); QVERIFY(!custom.hasPrimaryReading());
    }
    void staticChangesAreConsumedOnce() {
        PowerSwrPresetItem power; QVERIFY(power.takeStaticPresentationChange()); QVERIFY(!power.takeStaticPresentationChange()); QVERIFY(power.applyConfiguration({{"backdropColor","#ff102030"}})); QVERIFY(power.takeStaticPresentationChange()); QVERIFY(!power.takeStaticPresentationChange());
        power.pushBindingValue(100,50); power.advanceMeter(0); QVERIFY(!power.takeStaticPresentationChange()); power.setPowerScale(5); QVERIFY(power.takeStaticPresentationChange()); power.setPowerScale(5); QVERIFY(!power.takeStaticPresentationChange());
        AnanMultiMeterItem anan; anan.takeStaticPresentationChange(); anan.setAboveS9Frequency(true); QVERIFY(anan.takeStaticPresentationChange()); anan.setAboveS9Frequency(true); QVERIFY(!anan.takeStaticPresentationChange()); QVERIFY(anan.applyConfiguration({{"displayGroup",2}})); QVERIFY(anan.takeStaticPresentationChange());
        BarPresetItem bar; bar.configureAsMic(); bar.takeStaticPresentationChange(); QVERIFY(bar.applyConfiguration({{"titleColor","#ffff0000"}})); QVERIFY(bar.takeStaticPresentationChange()); QVERIFY(!bar.takeStaticPresentationChange());
        auto channels=power.configuration()["channels"].toArray(); auto first=channels[0].toObject(); first["bindingId"]=MeterBinding::TxReversePower; channels[0]=first; QVERIFY(power.applyConfiguration({{"channels",channels}})); QCOMPARE(power.readingBindings(),(QSet<int>{101,102}));
    }
    void historySamplingOutlivesFasterSharedFrames() {
        CompositePresetItem history(CompositePresetItem::Face::History);
        auto channels=configuredChannels(history); auto c=channels[0].toObject();
        c["attack"]=1; c["decay"]=1; c["updateIntervalMs"]=250; c["color"]="#ff00ff00"; channels[0]=c;
        QVERIFY(history.applyConfiguration({{"channels",channels},{"historyMs",1200},{"historyCapacity",4},{"autoScale",false},{"minValue",-140},{"maxValue",0},{"showReadout",false},{"faceHeight",240}}));
        auto trace=[&](int right=640) {
            QImage image(640,240,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
            QPainter painter(&image); history.paintForLayer(painter,640,240,MeterItem::Layer::OverlayDynamic); painter.end();
            int pixels=0; for(int y=0;y<image.height();++y) { for(int x=0;x<right;++x) { const QColor pixel=image.pixelColor(x,y); if(pixel.green()>200 && pixel.red()<30 && pixel.blue()<30) {++pixels;} } }
            return pixels;
        };
        // Independent timeline: 250 ms sampling on 100 ms shared ticks retains
        // readings at 0,300,600,900, rather than restarting the gate every tick.
        for(int now=0;now<=900;now+=100) {
            const double value=now<300?-120:now<600?-60:now<900?-90:-30;
            history.pushBindingValue(MeterBinding::SignalAvg,value); history.advanceMeter(now);
            if(now==200) {QCOMPARE(trace(),0);}
            if(now==300) {QVERIFY2(trace()>100,"History must draw its second sample despite faster shared frames");}
            if(now==600) {QVERIFY(trace()>200);}
            if(now==900) {QVERIFY(trace()>300);}
        }
        history.setBindingUnavailable(MeterBinding::SignalAvg,"No live reading");
        history.advanceMeter(1000); QVERIFY(trace()>300); // Absence adds no invented sample.
        history.advanceMeter(1799); QVERIFY(trace()>100); // Last two real samples remain.
        history.advanceMeter(2100); QCOMPARE(trace(),0); // Exact duration expires the final sample.
        history.setBindingUnavailable(MeterBinding::SignalAvg,{});
        history.pushBindingValue(MeterBinding::SignalAvg,-80); history.advanceMeter(2200);
        history.pushBindingValue(MeterBinding::SignalAvg,-40); history.advanceMeter(2500); QVERIFY(trace()>100);
        history.resetForTxTransition(true); QCOMPARE(trace(),0); QVERIFY(!history.channelHasReading(0));
        history.pushBindingValue(MeterBinding::SignalAvg,-100); history.advanceMeter(2600);
        history.pushBindingValue(MeterBinding::SignalAvg,-40); history.advanceMeter(2900); QVERIFY(trace()>100);
        history.advanceMeter(50); QCOMPARE(trace(),0); // Rollback drops future trace points.
        history.advanceMeter(350); QVERIFY(trace()>100);
        // A source/configuration reset also starts a new history timeline.
        QVERIFY(history.applyConfiguration({{"historyCapacity",2}})); QCOMPARE(trace(),0);
        for(int now=3000;now<=3900;now+=300) {history.pushBindingValue(MeterBinding::SignalAvg,now==3900?-30:-100);history.advanceMeter(now);}
        QVERIFY(trace()>100); QCOMPARE(trace(475),0); // Capacity retains only 3600→3900, at the right edge.
    }
    // A fixed local 2026-10-25 13:05:09 on a clock face; the painted text runs.
    static QStringList clockTexts(CompositePresetItem& face,const QJsonObject& edit) {
        face.clockDisplay()->setTimeSource([] { return QDateTime(QDate(2026,10,25),QTime(13,5,9)); });
        if(!face.applyConfiguration(edit)) { return {QStringLiteral("rejected")}; }
        const QSize size(640,240); TextPaintDevice device(size,1);
        { QPainter painter(&device); face.paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
        QStringList texts; for(const auto& text:device.texts()) { texts.append(text.value); } return texts;
    }
    void newClockTakesThetisFormat() {
        ContainerContentRegistry registry; const ContentEntry entry=registry.makeEntry(QStringLiteral("meter.clock"));
        QCOMPARE(entry.config["properties"].toObject()["thetisFormat"],QJsonValue(true));
        QCOMPARE(entry.config["properties"].toObject()["show24Hour"],QJsonValue(kClockPresetThetisDefaults.show24Hour));
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr)); auto* face=qobject_cast<CompositePresetItem*>(item.get()); QVERIFY(face);
        QCOMPARE(face->configuration()["thetisFormat"],QJsonValue(true));
        // 12 hour: "1:05:09" and "pm" are separate runs; the date reads as Thetis's.
        QStringList texts=clockTexts(*face,{{"show24Hour",false},{"clockMode","Local"}});
        QVERIFY2(texts.contains("1:05:09"),qPrintable(texts.join(" | "))); QVERIFY2(texts.contains("pm"),qPrintable(texts.join(" | ")));
        QVERIFY2(texts.contains("Sun 25 Oct 2026"),qPrintable(texts.join(" | "))); QVERIFY2(texts.contains("local"),qPrintable(texts.join(" | ")));
        for(const QString& text:texts) { QVERIFY2(!text.contains("PM") && text!="1:05:09pm" && !text.startsWith("01:"),qPrintable(text)); }
        // 24 hour draws HH:mm:ss and no am / pm.
        texts=clockTexts(*face,{{"show24Hour",true}});
        QVERIFY2(texts.contains("13:05:09"),qPrintable(texts.join(" | "))); QVERIFY(!texts.contains("pm"));
        // Both: the halves are titled local and utc.
        texts=clockTexts(*face,{{"clockMode","Both"}});
        QVERIFY2(texts.contains("local") && texts.contains("utc"),qPrintable(texts.join(" | ")));
        // The Contest face's clock keeps the earlier format when placed new.
        const ContentEntry contest=registry.makeEntry(QStringLiteral("meter.contest"));
        QCOMPARE(contest.config["properties"].toObject()["thetisFormat"],QJsonValue(false));
    }
    // A new clock face draws Thetis's proportions: the time is the largest
    // text, as renderClock's FontSize * 1.9f time over the FontSize title
    // and FontSize * 0.9f date (MeterManager.cs:40515-40533 [v2.10.3.15]).
    void newClockFaceTimeIsLargest_data() {
        QTest::addColumn<QSize>("size"); QTest::addColumn<QString>("mode");
        QTest::newRow("scene 408x120 both") << QSize(408,120) << QStringLiteral("Both");
        QTest::newRow("260x120 both") << QSize(260,120) << QStringLiteral("Both");
        QTest::newRow("640x240 both") << QSize(640,240) << QStringLiteral("Both");
        QTest::newRow("408x120 local") << QSize(408,120) << QStringLiteral("Local");
    }
    void newClockFaceTimeIsLargest() {
        QFETCH(QSize,size); QFETCH(QString,mode);
        ContainerContentRegistry registry; const ContentEntry entry=registry.makeEntry(QStringLiteral("meter.clock"));
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr)); auto* face=qobject_cast<CompositePresetItem*>(item.get()); QVERIFY(face);
        face->clockDisplay()->setTimeSource([] { return QDateTime(QDate(2026,10,7),QTime(14,32,10)); });
        QVERIFY(face->applyConfiguration({{"clockMode",mode}}));
        TextPaintDevice device(size,1);
        { QPainter painter(&device); face->paintForLayer(painter,size.width(),size.height(),MeterItem::Layer::OverlayDynamic); }
        int title=0,time=0,date=0;
        for(const auto& text:device.texts()) {
            if(text.value=="local" || text.value=="utc") { title=qMax(title,text.pixels); }
            else if(text.value=="14:32:10") { time=qMax(time,text.pixels); }
            else if(text.value.contains("Oct 2026")) { date=qMax(date,text.pixels); }
        }
        QVERIFY2(title>0 && time>0 && date>0,qPrintable(QString("title %1 time %2 date %3").arg(title).arg(time).arg(date)));
        QVERIFY2(time>title && time>date,qPrintable(QString("title %1 px, time %2 px, date %3 px").arg(title).arg(time).arg(date)));
    }
    void savedClockKeepsItsFormat() {
        // A clock saved before the option: no thetisFormat key.
        ClockPresetItem saved; QJsonObject record=QJsonDocument::fromJson(saved.serialize().toUtf8()).object();
        record.remove("thetisFormat"); record["show24Hour"]=false; record["clockMode"]="Local";
        ClockPresetItem restored; QVERIFY(restored.deserialize(QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact))));
        QCOMPARE(restored.configuration()["thetisFormat"],QJsonValue(false));
        QStringList texts=clockTexts(restored,{});
        QVERIFY2(texts.contains("01:05:09 PM"),qPrintable(texts.join(" | "))); QVERIFY2(texts.contains("2026-10-25"),qPrintable(texts.join(" | ")));
        QVERIFY2(texts.contains("Local"),qPrintable(texts.join(" | "))); QVERIFY(!texts.contains("pm"));
        texts=clockTexts(restored,{{"show24Hour",true}}); QVERIFY2(texts.contains("13:05:09"),qPrintable(texts.join(" | ")));
        // The editor offers the row; a non-boolean value is rejected.
        QVERIFY(restored.editableFields().contains("thetisFormat")); QVERIFY(!restored.applyConfiguration({{"thetisFormat","yes"}}));
        ContainerContentRegistry registry; ContentPropertyEditor editor(registry); editor.setEntry(registry.makeEntry(QStringLiteral("meter.clock")));
        QVERIFY(editor.findChild<QWidget*>(QStringLiteral("thetisFormat")));
    }
    // The VFO display face's own keys: display mode, layout, band text and
    // the colour set (Thetis MeterManager.cs:28052-28074 [v2.10.3.15]).
    static QStringList vfoFaceKeys() {
        return {"displayMode","vfoLayout","vfoShowBandText","vfoTitleColor","vfoSmallDigitsColor","vfoBandTextColor","vfoSplitBackColor","vfoSplitColor",
                "vfoDigitHighlightColor","vfoRxColor","vfoTxColor","vfoLockColor","vfoSyncColor","vfoBackgroundColor"};
    }
    static VfoSliceState openSlice(int index,qint64 hz,bool transmitting=false,bool active=false) {
        VfoSliceState s; s.index=index; s.frequencyHz=hz; s.mode=QStringLiteral("USB"); s.filter=QStringLiteral("2.7k"); s.band=QStringLiteral("20m");
        s.open=true; s.transmitting=transmitting; s.active=active; return s;
    }
    void vfoFaceSavedWithoutKeysLooksTheSame() {
        // A face as it was saved before the keys: built in code.
        VfoDisplayPresetItem face; face.setFrequency(14200123); face.setModeLabel("USB"); face.setBandLabel("20m");
        for(const QString& key:vfoFaceKeys()) { QVERIFY2(face.editableFields().contains(key),qPrintable(key)); QVERIFY2(face.configuration().contains(key),qPrintable(key)); }
        QJsonObject old=QJsonDocument::fromJson(face.serialize().toUtf8()).object();
        for(const QString& key:vfoFaceKeys()) { old.remove(key); }
        VfoDisplayPresetItem restored;
        QVERIFY(restored.deserialize(QString::fromUtf8(QJsonDocument(old).toJson(QJsonDocument::Compact))));
        restored.setFrequency(14200123); restored.setModeLabel("USB"); restored.setBandLabel("20m");
        QCOMPARE(restored.serialize(),face.serialize());
        const VfoDisplayItem* vfo=restored.vfoDisplay();
        QCOMPARE(vfo->layout(),VfoDisplayItem::Layout::Compact);
        QCOMPARE(vfo->displayMode(),VfoDisplayItem::DisplayMode::SourceSlice);
        QCOMPARE(vfo->backgroundColour(),QColor(0x0a,0x0a,0x18));
        QCOMPARE(vfo->rxColour(),QColor(0x00,0xff,0x00));
        QCOMPARE(restored.configuration()["displayMode"].toInt(-1),0);
        QCOMPARE(restored.configuration()["vfoLayout"].toInt(-1),0);
        QCOMPARE(rendered(restored,QSize(360,120)),rendered(face,QSize(360,120)));
        // An older "vfo" record on Both (2) and no displayMode key loads
        // as All slices; one on VFO B (1) loads as Slice B.
        for(const auto& [saved,expected]:{std::pair{2,int(VfoDisplayItem::DisplayMode::AllSlices)},std::pair{1,VfoDisplayItem::fixedSliceMode(1)}}) {
            VfoDisplayItem probe; probe.setDisplayModeValue(saved);
            QJsonObject record=old; record["vfo"]=probe.serialize();
            VfoDisplayPresetItem loaded; QVERIFY(loaded.deserialize(QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact))));
            QCOMPARE(loaded.vfoDisplay()->displayModeValue(),expected);
        }
    }
    void contestFaceModeGridKeepsTenModes() {
        ContestPresetItem contest; ModeButtonItem* modes=contest.modeButtons(); QVERIFY(modes);
        QCOMPARE(modes->buttonCount(),12);
        for(int i=0;i<ModeButtonItem::kModeCount;++i) { QCOMPARE(modes->isButtonShown(i),i!=int(DSPMode::SPEC)&&i!=int(DSPMode::DRM)); }
        QCOMPARE(modes->shownButtonCount(),10);
        ContestPresetItem copy; QVERIFY(copy.deserialize(contest.serialize()));
        QVERIFY(!copy.modeButtons()->isButtonShown(int(DSPMode::SPEC))); QVERIFY(!copy.modeButtons()->isButtonShown(int(DSPMode::DRM)));
        QCOMPARE(copy.modeButtons()->shownButtonCount(),10);
    }
    void newVfoFaceTakesThetisDefaults() {
        ContainerContentRegistry registry; const ContentEntry entry=registry.makeEntry(QStringLiteral("meter.vfoDisplay"));
        const QJsonObject props=entry.config["properties"].toObject();
        const auto hex=[](QRgb rgb) { return QColor::fromRgb(rgb).name(QColor::HexArgb); };
        const VfoDisplayThetisDefaults& d=kVfoPresetThetisDefaults.display;
        QCOMPARE(props["displayMode"].toInt(-1),int(VfoDisplayItem::DisplayMode::SourceSlice));
        QCOMPARE(props["vfoLayout"].toInt(-1),int(VfoDisplayItem::Layout::Thetis));
        QCOMPARE(props["vfoShowBandText"],QJsonValue(false));
        QCOMPARE(props["vfoBackgroundColor"].toString(),QStringLiteral("#ff202020"));
        QCOMPARE(props["vfoRxColor"].toString(),QStringLiteral("#ff32cd32"));
        QCOMPARE(props["vfoTxColor"].toString(),QStringLiteral("#ffff0000"));
        QCOMPARE(props["vfoTitleColor"].toString(),hex(d.titleColour));
        QCOMPARE(props["vfoSmallDigitsColor"].toString(),hex(d.frequencySmallColour));
        QCOMPARE(props["vfoSplitBackColor"].toString(),QStringLiteral("#ff404040"));
        QCOMPARE(props["vfoLockColor"].toString(),hex(d.lockColour));
        QCOMPARE(props["vfoFrequencyColor"].toString(),QStringLiteral("#ffffa500"));
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr)); auto* face=qobject_cast<CompositePresetItem*>(item.get()); QVERIFY(face);
        QCOMPARE(face->vfoDisplay()->layout(),VfoDisplayItem::Layout::Thetis);
        QCOMPARE(face->vfoDisplay()->backgroundColour(),QColor(32,32,32));
        // The Contest face's VFO keeps its look when placed new.
        const QJsonObject contest=registry.makeEntry(QStringLiteral("meter.contest")).config["properties"].toObject();
        QCOMPARE(contest["vfoLayout"].toInt(-1),int(VfoDisplayItem::Layout::Compact));
        QCOMPARE(contest["vfoBackgroundColor"].toString(),QStringLiteral("#ff0a0a18"));
    }
    void vfoFaceDisplayModeShowsItsSlices() {
        VfoDisplayPresetItem face; VfoDisplayItem* vfo=face.vfoDisplay();
        vfo->setSliceState(0,openSlice(0,14200000,false,true)); vfo->setSliceState(1,openSlice(1,7150000)); vfo->setSliceState(2,openSlice(2,21300000));
        // Source slice: the entry's Source picks the slice.
        QVERIFY(face.applyConfiguration({{"displayMode",int(VfoDisplayItem::DisplayMode::SourceSlice)}}));
        vfo->setSourceSliceIndex(1);
        QCOMPARE(vfo->displayedSlices(),QVector<int>{1});
        QCOMPARE(vfo->publishedReadings().value("sliceB_freq").toString(),QStringLiteral("7.150000"));
        QVERIFY(!vfo->publishedReadings().contains("sliceA_freq"));
        // All slices: every open slice.
        QVERIFY(face.applyConfiguration({{"displayMode",int(VfoDisplayItem::DisplayMode::AllSlices)}}));
        QCOMPARE(vfo->displayedSlices(),(QVector<int>{0,1,2}));
        // Slice C shows C whatever the Source is.
        QVERIFY(face.applyConfiguration({{"displayMode",VfoDisplayItem::fixedSliceMode(2)}}));
        QCOMPARE(vfo->displayedSlices(),QVector<int>{2});
        QCOMPARE(vfo->publishedReadings().value("sliceC_freq").toString(),QStringLiteral("21.300000"));
        QVERIFY(!vfo->publishedReadings().contains("sliceB_freq"));
        // The mode is saved and restored through the face's record.
        VfoDisplayPresetItem copy; QVERIFY(copy.deserialize(face.serialize()));
        QCOMPARE(copy.vfoDisplay()->displayModeValue(),VfoDisplayItem::fixedSliceMode(2));
        QCOMPARE(copy.configuration()["displayMode"].toInt(-1),VfoDisplayItem::fixedSliceMode(2));
        // A 1 (the earlier VFO B) becomes Slice B.
        QVERIFY(face.applyConfiguration({{"displayMode",1}})); QCOMPARE(face.configuration()["displayMode"].toInt(-1),VfoDisplayItem::fixedSliceMode(1));
        // Out of range or the wrong type is rejected and changes nothing.
        for(const QJsonValue& bad:{QJsonValue(-1),QJsonValue(VfoDisplayItem::fixedSliceMode(VfoDisplayItem::kMaxSliceCount)),QJsonValue(2.5),QJsonValue("Slice C")}) { QVERIFY(!face.applyConfiguration({{"displayMode",bad}})); }
        QVERIFY(!face.applyConfiguration({{"vfoLayout",2}})); QVERIFY(!face.applyConfiguration({{"vfoShowBandText","yes"}})); QVERIFY(!face.applyConfiguration({{"vfoTxColor","not a color"}}));
        QCOMPARE(face.configuration()["displayMode"].toInt(-1),VfoDisplayItem::fixedSliceMode(1));
        // The colour keys and layout reach the display.
        QVERIFY(face.applyConfiguration({{"vfoLayout",int(VfoDisplayItem::Layout::Thetis)},{"vfoShowBandText",true},{"vfoTitleColor","#ff112233"},{"vfoBackgroundColor","#ff010203"},{"vfoLockColor","#ff445566"}}));
        QCOMPARE(vfo->layout(),VfoDisplayItem::Layout::Thetis); QVERIFY(vfo->showBandText());
        QCOMPARE(vfo->titleColour(),QColor("#ff112233")); QCOMPARE(vfo->backgroundColour(),QColor("#ff010203")); QCOMPARE(vfo->lockColour(),QColor("#ff445566"));
    }
    void vfoFaceTxColourOnTheTransmittingSlice() {
        VfoDisplayPresetItem face; VfoDisplayItem* vfo=face.vfoDisplay();
        QVERIFY(face.applyConfiguration({{"displayMode",VfoDisplayItem::fixedSliceMode(2)},{"vfoTxColor","#ff0000ff"},{"vfoRxColor","#ff00ff00"},{"vfoLayout",int(VfoDisplayItem::Layout::Compact)}}));
        face.setUnavailableText(QString()); vfo->setSourceSliceIndex(0);
        vfo->setSliceState(0,openSlice(0,14200000,false,true)); vfo->setSliceState(2,openSlice(2,21300000,true));
        const QSize size(360,120); const QPoint marker(1,60);
        face.resetForTxTransition(true);
        QCOMPARE(rendered(face,size).pixelColor(marker),QColor(0,0,255));
        // Transmit comes off Slice A: Slice C shows the RX colour.
        vfo->setSliceState(0,openSlice(0,14200000,true,true)); vfo->setSliceState(2,openSlice(2,21300000,false));
        QCOMPARE(rendered(face,size).pixelColor(marker),QColor(0,255,0));
        // Receiving: the RX colour.
        vfo->setSliceState(2,openSlice(2,21300000,true)); face.resetForTxTransition(false);
        QCOMPARE(rendered(face,size).pixelColor(marker),QColor(0,255,0));
        const QString capture=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR");
        if(!capture.isEmpty()) {
            QDir().mkpath(capture);
            for(int layout:{0,1}) {
                QVERIFY(face.applyConfiguration({{"vfoLayout",layout},{"displayMode",int(VfoDisplayItem::DisplayMode::AllSlices)}}));
                QVERIFY(rendered(face,QSize(640,120)).save(capture+QStringLiteral("/vfo-face-layout%1.png").arg(layout)));
            }
        }
    }
    void editorOffersTheVfoFaceRows() {
        ContainerContentRegistry registry; ContentPropertyEditor editor(registry);
        ContentEntry edited; connect(&editor,&ContentPropertyEditor::entryEdited,this,[&](const ContentEntry& e) { edited=e; });
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.vfoDisplay")));
        auto* mode=editor.findChild<QComboBox*>(QStringLiteral("displayMode")); QVERIFY(mode);
        QStringList choices; for(int i=0;i<mode->count();++i) { choices.append(mode->itemText(i)); }
        QCOMPARE(choices,(QStringList{"Source slice","All slices","Slice A","Slice B","Slice C","Slice D","Slice E"}));
        QCOMPARE(mode->currentText(),QStringLiteral("Source slice"));
        auto* layout=editor.findChild<QComboBox*>(QStringLiteral("vfoLayout")); QVERIFY(layout);
        QCOMPARE(layout->itemText(0),QStringLiteral("Compact")); QCOMPARE(layout->itemText(1),QStringLiteral("Detailed")); QCOMPARE(layout->currentText(),QStringLiteral("Detailed"));
        for(const QString& key:vfoFaceKeys()) { QVERIFY2(editor.findChild<QWidget*>(key),qPrintable(key)); }
        mode->setCurrentIndex(mode->findText(QStringLiteral("Slice C")));
        QCOMPARE(edited.config["properties"].toObject()["displayMode"].toInt(-1),VfoDisplayItem::fixedSliceMode(2));
        layout->setCurrentIndex(0);
        QCOMPARE(edited.config["properties"].toObject()["vfoLayout"].toInt(-1),int(VfoDisplayItem::Layout::Compact));
        // Rows name slices, never VFO A / B or RX1 / RX2.
        QVERIFY(!choices.contains(QStringLiteral("Both")));
        QStringList shown=choices; for(const QLabel* label:editor.findChildren<QLabel*>()) { shown.append(label->text()); }
        for(const QString& text:shown) {
            for(const char* banned:{"VFO A","VFO B","Vfo","RX1","RX2"}) { QVERIFY2(!text.contains(QLatin1String(banned)),qPrintable(text)); }
        }
        QVERIFY(shown.contains(QStringLiteral("Display mode"))); QVERIFY(shown.contains(QStringLiteral("TX label color")));
    }
    void primitiveClockSharesCadence() {
        NEREUS_SKIP_WITHOUT_QRHI();
        ContainerContentRegistry registry; MeterWidget widget; widget.resize(360,120); auto* item=registry.createMeterItem(registry.makeEntry("CLOCK"),&widget); QVERIFY(item); widget.addItem(item); widget.show();
#ifdef NEREUS_METER_GPU
        QSignalSpy submitted(&widget,&QRhiWidget::frameSubmitted); widget.advanceMeters(0); NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage first=widget.grabFramebuffer();
#else
        widget.advanceMeters(0); QTest::qWait(50); const QImage first=widget.grab().toImage();
#endif
        QVERIFY(!item->advanceMeter(100)); QTest::qWait(1100); widget.advanceMeters(1100);
#ifdef NEREUS_METER_GPU
        NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage last=widget.grabFramebuffer();
#else
        widget.update(); QTest::qWait(30); const QImage last=widget.grab().toImage();
#endif
        QVERIFY(!first.isNull()); QVERIFY(first!=last);
    }
    void nativeFamilyFrames() {
        NEREUS_SKIP_WITHOUT_QRHI();
        const QString destination=qEnvironmentVariable("NEREUS_METER_CAPTURE_DIR"); ContainerContentRegistry registry;
        for(const QString& type:{"meter.powerSwr","meter.crossNeedle","meter.ananMulti","meter.magicEye","meter.signalText","meter.historyGraph","meter.vfoDisplay","meter.clock","meter.contest","meter.eq"}) {
            for(int width:{360,640}) {
                MeterWidget widget; ContentEntry entry=registry.makeEntry(type); auto* item=registry.createMeterItem(entry,&widget); QVERIFY(item);
                auto* face=qobject_cast<CompositePresetItem*>(item); if(face) { QVERIFY(face->applyConfiguration({{"channels",configuredChannels(*face)}})); if(type=="meter.ananMulti") { face->resetForTxTransition(true); } face->setFrequency(14200123); face->setModeLabel("USB"); face->setBandLabel("20m"); }
                widget.resize(width,face?face->preferredFaceHeight():72); widget.addItem(item); if(type=="meter.ananMulti") { widget.resetForTxTransition(true); for(int binding:item->readingBindings()) { widget.setBindingSupport(binding,MeterItem::BindingSupport::Supported); } } widget.show(); QTest::qWait(100);
#ifdef NEREUS_METER_GPU
                QSignalSpy submitted(&widget,&QRhiWidget::frameSubmitted);
#endif
                QImage first,last;
                for(int frame=0;frame<12;++frame) {
                    for(int binding:item->readingBindings()) { const double value=binding==1 ? -110+frame*4 : binding==200 ? 13.8 : binding==201 ? 6 : binding==102 ? 1+frame*.15 : binding>=100 && binding<=101 ? frame*9 : binding==110 ? -30+frame*3 : -25+frame*3; widget.updateMeterValue(binding,value); }
                    widget.advanceMeters(frame*100);
#ifdef NEREUS_METER_GPU
                    NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage image=widget.grabFramebuffer();
#else
                    widget.update(); QTest::qWait(10); const QImage image=widget.grab().toImage();
#endif
                    QVERIFY(!image.isNull());
                    if(type=="meter.ananMulti" && frame==11) {
                        // The reference is painted at the framebuffer's own scale. Intel
                        // macOS fixes that buffer to logical pixels; other targets
                        // follow the widget's device pixels.
                        const double dpr=width>0 ? double(image.width())/width : 1.0;
                        QImage reference(image.size(),QImage::Format_RGBA8888); reference.setDevicePixelRatio(dpr); reference.fill(QColor(15,15,26));
                        { QPainter painter(&reference); face->paintForLayer(painter,width,widget.height(),MeterItem::Layer::Background); }
                        int mismatches=0,total=0;
                        for(int y=0;y<qRound(22*dpr);++y) { for(int x=qRound(35*dpr);x<qRound((width-110)*dpr);++x) { const QColor actual=image.pixelColor(x,y),expected=reference.pixelColor(x,y); ++total; if(qAbs(actual.red()-expected.red())>2 || qAbs(actual.green()-expected.green())>2 || qAbs(actual.blue()-expected.blue())>2) { ++mismatches; } } }
                        QVERIFY2(mismatches<total/100,qPrintable(QString("Static title DPR mismatches %1/%2").arg(mismatches).arg(total)));
                    }
                    if(type=="meter.powerSwr" && frame==11) {
                        const double scale=double(image.width())/width;
                        // Independent .8 recurrence: inputs 0,9,...99 => 96.75000009216W.
                        const double position=.5625+(96.75000009216-50)/50*.1875;
                        const QColor marker=image.pixelColor(qRound((18+(width-36)*position)*scale),qRound(48*scale)); QVERIFY(marker.red()>200 && marker.green()>200 && marker.blue()<50);
                        const QColor band=image.pixelColor(qRound((18+(width-36)*.45)*scale),qRound(29*scale)); QVERIFY(qAbs(band.red()-144)<=3 && qAbs(band.green()-16)<=3 && qAbs(band.blue()-16)<=3);
                    }
                    if(frame==0) { first=image; } last=image;
                    if(!destination.isEmpty() && (frame==0 || frame==11)) { QDir().mkpath(destination); QVERIFY(image.save(destination+"/"+type.mid(6)+"-"+QString::number(width)+"-"+QString::number(frame)+".png")); }
                }
                if(!item->readingBindings().isEmpty()) { QVERIFY(first!=last); }
                if(face && face->vfoDisplay()) {
                    face->setFrequency(7150123); widget.advanceMeters(1300);
#ifdef NEREUS_METER_GPU
                    NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage changed=widget.grabFramebuffer();
#else
                    widget.update(); QTest::qWait(15); const QImage changed=widget.grab().toImage();
#endif
                    QVERIFY(changed!=last);
                }
                if(face) { QJsonObject changes; if(face->editableFields().contains("backdropColor")) { changes["backdropColor"]="#ff102030"; } if(face->editableFields().contains("titleColor")) { changes["titleColor"]="#ffff0000"; } QVERIFY(face->applyConfiguration(changes)); widget.advanceMeters(1500);
#ifdef NEREUS_METER_GPU
                    NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage customized=widget.grabFramebuffer();
#else
                    widget.update(); QTest::qWait(15); const QImage customized=widget.grab().toImage();
#endif
                    if(changes.contains("backdropColor")) { QCOMPARE(customized.pixelColor(1,customized.height()-2),QColor(16,32,48)); QVERIFY(customized!=last); }
                    if(!destination.isEmpty()) { QVERIFY(customized.save(destination+"/"+type.mid(6)+"-"+QString::number(width)+"-customized.png")); }
                }
                const int staticChecks=type=="meter.ananMulti" ? 2 : (type=="meter.powerSwr" || type=="meter.eq" ? 1 : 0);
                for(int check=0;check<staticChecks;++check) {
                    if(type=="meter.ananMulti" && check==1) {
                        widget.resetForTxTransition(false); widget.updateMeterValue(MeterBinding::SignalAvg,-85); widget.advanceMeters(1650);
#ifdef NEREUS_METER_GPU
                        NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000));
#else
                        widget.update(); QTest::qWait(15);
#endif
                    }
#ifdef NEREUS_METER_GPU
                    const QImage previous=widget.grabFramebuffer();
#else
                    const QImage previous=widget.grab().toImage();
#endif
                    if(type=="meter.powerSwr") { face->setPowerScale(5); }
                    else if(type=="meter.ananMulti" && check==0) { QVERIFY(face->applyConfiguration({{"displayGroup",2}})); }
                    else if(type=="meter.ananMulti") { face->setAboveS9Frequency(true); }
                    else { QVERIFY(qobject_cast<BarPresetItem*>(item)->applyConfiguration({{"titleColor","#ffff0000"}})); }
                    widget.advanceMeters(1600+check*100);
#ifdef NEREUS_METER_GPU
                    NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(widget,submitted,2000)); const QImage changed=widget.grabFramebuffer();
#else
                    widget.update(); QTest::qWait(15); const QImage changed=widget.grab().toImage();
#endif
                    QVERIFY2(changed!=previous,qPrintable(type+" static check "+QString::number(check))); QVERIFY(!item->takeStaticPresentationChange());
                }
                qInfo()<<"Native"<<QGuiApplication::platformName()<<type<<width<<"DPR"<<widget.devicePixelRatioF();
#ifdef NEREUS_METER_GPU
                qInfo()<<"QRhi API"<<int(widget.api())<<"frames"<<submitted.count();
#endif
            }
        }
    }
};
QTEST_MAIN(TestCompositePresets)
#include "tst_meter_composite_presets.moc"
