// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
// Read-only inspection and separate opt-in trims based on WD5Y 5b8117fb2.
#include "AudioToolsDialog.h"
#include "TxEqDialog.h"
#include "WaveNodeUsbPanel.h"
#include "core/accessories/WaveNodeUsb.h"
#include "models/AudioTools.h"
#include "models/MainPowerMeter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/MmioEndpointsDialog.h"
#include "gui/meters/ResponsiveText.h"
#include "gui/meters/presets/CrossNeedleItem.h"
#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

namespace NereusSDR {
bool AudioToolReceivers::permits(const SliceModel* slice) const
{
    return slice && !slice->isReadOnlyListener() && (!controls || controls(slice));
}

bool audioChainTxBypassed(const TransmitModel& tx, AudioChainTxReading reading)
{
    switch (reading) {
    case AudioChainTxReading::Eq: return !tx.txEqEnabled();
    case AudioChainTxReading::Cfc: return !tx.cfcEnabled();
    case AudioChainTxReading::Compressor: return !tx.cpdrOn();
    case AudioChainTxReading::Leveler: return !tx.txLevelerOn();
    case AudioChainTxReading::Microphone:
    case AudioChainTxReading::Alc: break;
    }
    return false;
}

namespace {
using Q = QObject;
QDialog* window(QWidget* owner, const QString& title)
{
    auto* dialog = new QDialog(owner);
    dialog->setWindowTitle(title);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setMinimumWidth(370);
    return dialog;
}
void inspector(QWidget* parent, RadioModel* model, AudioTools* tools, const AudioToolReceivers& receivers)
{
    const QPointer<SliceModel> rx = receivers.selected();
    const int id = rx ? rx->sliceIndex() : -2;
    auto* dlg = window(parent, Q::tr("Audio Chain · Peak levels"));
    dlg->setObjectName(QLatin1String(kAudioChainDialogName));
    if (rx) {
        Q::connect(rx.data(), &QObject::destroyed, dlg, &QWidget::close);
        Q::connect(model, &RadioModel::sliceRemoved, dlg, [dlg, id](int removed) {
            if (removed == id) { dlg->close(); }
        });
    }
    auto* layout = new QVBoxLayout(dlg);
    auto* timer = new QTimer(dlg);
    for (int channel : {id, kAudioChainTx}) {
        if (channel < kAudioChainTx) { continue; }
        const bool tx = channel == kAudioChainTx;
        auto* group = new QLabel(tx ? Q::tr("TX · after each stage") : Q::tr("RX · Slice %1").arg(channel + 1), dlg);
        layout->addWidget(group);
        auto* form = new QFormLayout();
        layout->addLayout(form);
        const QStringList names = tx
            ? QStringList{Q::tr("Microphone"), Q::tr("EQ"), Q::tr("CFC"), Q::tr("Compressor"), Q::tr("Leveler"), Q::tr("ALC")}
            : QStringList{Q::tr("Demodulated"), Q::tr("EQ"), Q::tr("AGC"), Q::tr("After NR"), Q::tr("Output")};
        QList<QLabel*> rows;
        for (const auto& name : names) {
            auto* value = new QLabel(Q::tr("Waiting"), dlg);
            form->addRow(name, value);
            rows.append(value);
        }
        auto* eqLabel = qobject_cast<QLabel*>(form->labelForField(rows.at(1)));
        const auto stamp = std::make_shared<QElapsedTimer>();
        if (tx && model->ownsLocalDsp()) {
            Q::connect(model, &RadioModel::transmitHolderChanged, dlg, [=] {
                if (model->otherDeviceHoldsRefusal().isEmpty()) { return; }
                stamp->invalidate();
                for (auto* row : rows) { row->setText(Q::tr("Idle")); }
            });
        }
        if (!tx) {
            const auto refresh = [=] {
                if (receivers.permits(rx)) { return; }
                stamp->invalidate();
                if (eqLabel) { eqLabel->setText(Q::tr("EQ")); }
                for (auto* row : rows) { row->setText(Q::tr("Slice control required")); }
            };
            Q::connect(rx.data(), &SliceModel::readOnlyListenerChanged, dlg, refresh);
            if (receivers.watchAccess) { receivers.watchAccess(dlg, refresh); }
            refresh();
        }
        Q::connect(tools, &AudioTools::audioFrame, dlg,
            [=](int bound, const QVector<float>&, int, const QVector<double>& data) {
                if (bound != channel || data.size() != rows.size() || !dlg->isVisible()
                    || (!tx && !receivers.permits(rx))) { return; }
                stamp->start();
                const auto& state = model->transmitModel();
                if (!tx && eqLabel) {
                    const auto key = AudioTools::selectedProfile(channel) + QStringLiteral("/Late");
                    const bool late = AppSettings::instance().value(key).toString() == QStringLiteral("True");
                    eqLabel->setText(late ? Q::tr("EQ · after NR") : Q::tr("EQ"));
                }
                for (int i = 0; i < rows.size(); ++i) {
                    const bool off = tx
                        ? audioChainTxBypassed(state, AudioChainTxReading(i))
                        : ((i == 1 && !AudioTools::receiveEqActive(*rx))
                            || (i == 2 && rx->agcMode() == AGCMode::Off)
                            || (i == 3 && rx->activeNr() == NrSlot::Off));
                    const double db = data.at(i);
                    rows[i]->setText(off ? Q::tr("Bypassed") : !std::isfinite(db) ? Q::tr("Unavailable") :
                        Q::tr("%1 dBFS%2").arg(db, 0, 'f', 1).arg(db >= kAudioChainOverDb ? Q::tr("  OVER") : QString()));
                }
            });
        Q::connect(timer, &QTimer::timeout, tools, [=] {
            if (!dlg->isVisible() || (!tx && !receivers.permits(rx))) { return; }
            if (!stamp->isValid() || stamp->elapsed() > kAudioChainFreshMs) {
                for (auto* row : rows) { row->setText(tx && !model->isTransmitting() ? Q::tr("Idle") : Q::tr("No fresh data")); }
            }
            tools->requestFrame(channel, false, true);
        });
    }
    timer->start(kAudioChainPollMs);
    dlg->show();
}
void guards(QWidget* parent, RadioModel* model, AudioTools* tools)
{
    auto* dlg = window(parent, Q::tr("TX Audio Guards"));
    auto* layout = new QFormLayout(dlg);
    layout->addRow(new QLabel(Q::tr("Temporary audio trims · saved gains stay unchanged"), dlg));
    const QStringList names{Q::tr("Microphone drive"), Q::tr("TX EQ"), Q::tr("CFC"), Q::tr("Compressor")};
    auto* status = new QTimer(dlg);
    status->start(200);
    const auto canEdit = [model, tools] {
        if (model->ownsLocalDsp()) { return model->otherDeviceHoldsRefusal().isEmpty(); }
        return model->isConnected() && !model->isTransmitting()
            && tools->guardReportFresh() && TxEqDialog::settingsPermitted();
    };
    for (int i = 0; i < names.size(); ++i) {
        auto* box = new QCheckBox(names[i], dlg);
        const QString key = AudioTools::guardKey(i);
        box->setChecked(AppSettings::instance().value(key).toString() == QStringLiteral("True"));
        auto* value = new QLabel(dlg);
        const auto update = [=] {
            const QSignalBlocker blocker(box);
            box->setChecked(AppSettings::instance().value(key).toString() == QStringLiteral("True"));
            box->setEnabled(canEdit());
            if (model->ownsLocalDsp()) { box->setToolTip(model->otherDeviceHoldsRefusal()); }
            value->setText(tools->guardReportFresh() ? Q::tr("%1 dB").arg(tools->trim(i), 0, 'f', 1)
                                                      : Q::tr("No fresh data"));
        };
        update();
        Q::connect(model, &RadioModel::transmitHolderChanged, dlg, update);
        Q::connect(tools, &AudioTools::guardChanged, dlg, update);
        Q::connect(status, &QTimer::timeout, dlg, [dlg, update] { if (dlg->isVisible()) { update(); } });
        Q::connect(box, &QCheckBox::toggled, dlg, [=](bool checked) {
            if (canEdit()) {
                AppSettings::instance().setValue(key, checked ? QStringLiteral("True") : QStringLiteral("False"));
            }
        });
        layout->addRow(box, value);
    }
    auto* reset = new QPushButton(Q::tr("Reset temporary trims"), dlg);
    layout->addRow(reset);
    if (model->ownsLocalDsp()) {
        const auto refresh = [=] {
            reset->setEnabled(tools->canRequestGuardReset());
            reset->setToolTip(model->otherDeviceHoldsRefusal());
        };
        refresh();
        Q::connect(model, &RadioModel::transmitHolderChanged, dlg, refresh);
    } else {
        auto* feedback = new QLabel(dlg);
        feedback->setWordWrap(true);
        layout->addRow(feedback);
        reset->setToolTip(Q::tr("Requires current transmit control and fresh readings from a compatible Core."));
        const auto refresh = [=] { reset->setEnabled(tools->canRequestGuardReset()); };
        refresh();
        Q::connect(status, &QTimer::timeout, dlg, [=] {
            if (!dlg->isVisible()) { return; }
            if (!tools->guardReportFresh()) { feedback->clear(); }
            refresh();
            tools->requestFrame(-1, false, true);
        });
        Q::connect(tools, &AudioTools::guardChanged, dlg, refresh);
        auto* clear = new QTimer(feedback);
        clear->setSingleShot(true);
        Q::connect(clear, &QTimer::timeout, feedback, &QLabel::clear);
        Q::connect(tools, &AudioTools::guardResetFinished, dlg, [feedback, clear](bool ok) {
            clear->start(2000);
            feedback->setText(ok ? Q::tr("Temporary trims reset.")
                                 : Q::tr("Reset unconfirmed. Check transmit control and the Core connection."));
        });
    }
    Q::connect(reset, &QPushButton::clicked, tools, &AudioTools::requestGuardReset);
    dlg->show();
}

// Both native views use the same external measurement pair. This preset
// supplies geometry only: no radio binding, smoothing or history.
// The meter face without the white paper around its rounded corners.
QPixmap crossNeedleArt()
{
    // The corner of the face printed in the 1104 x 928 picture.
    constexpr double kCornerPx = 62;
    const QPixmap printed(QStringLiteral(":/meters/cross-needle.png"));
    if (printed.isNull()) { return printed; }
    QPixmap face(printed.size());
    face.fill(Qt::transparent);
    QPainter p(&face);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(printed));
    p.drawRoundedRect(QRectF(printed.rect()), kCornerPx, kCornerPx);
    return face;
}

// The meters found. Where the whole name does not fit, the box shows the
// serial number, which tells two meters apart; the list has the whole names.
class WaveNodeBox final : public QComboBox {
public:
    using QComboBox::QComboBox;

    static QString fitted(const QString& name, const QFontMetrics& metrics, int width)
    {
        const auto fits = [&](const QString& text) { return metrics.horizontalAdvance(text) <= width; };
        if (fits(name)) { return name; }
        QString serial = name;
        const QString prefix = QStringLiteral("WaveNode ");
        if (serial.startsWith(prefix)) { serial.remove(0, prefix.size()); }
        serial = serial.section(QStringLiteral(" · "), 0, 0);
        return metrics.elidedText(serial, Qt::ElideRight, width);
    }

private:
    void paintEvent(QPaintEvent* event) override
    {
        if (currentIndex() < 0) {
            QComboBox::paintEvent(event);
            return;
        }
        QStylePainter p(this);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        p.drawComplexControl(QStyle::CC_ComboBox, option);
        constexpr int kTextPad = 2;   // the style's own, each side of the text
        const int room = style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                 QStyle::SC_ComboBoxEditField, this).width() - 2 * kTextPad;
        option.currentText = fitted(currentText(), fontMetrics(), room);
        p.drawControl(QStyle::CE_ComboBoxLabel, option);
    }
};

// Keeps each reading ("REF 8.0 W") on one line: only the wide gaps between
// readings may break.
QString unbrokenReadings(const QString& text)
{
    const QString gap = QStringLiteral("   ");
    QStringList readings = text.split(gap);
    for (QString& reading : readings) { reading.replace(QLatin1Char(' '), QChar(QChar::Nbsp)); }
    return readings.join(gap);
}

class BridgeFace final : public QWidget {
public:
    explicit BridgeFace(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("waveNodeFace"));
        // The scale can shrink when the numeric reading wraps to two lines.
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_cross.setPowerScale(kForwardW);
        setMeasurement(-1, -1);
    }

    QSize sizeHint() const override { return {200, 100}; }

    void setRound(bool round)
    {
        m_round = round;
        setMeasurement(m_forward, m_reflected);
    }

    void setMeasurement(double forward, double reflected)
    {
        m_forward = forward;
        m_reflected = reflected;
        if (forward < 0 || reflected < 0) {
            setAccessibleName(tr("No fresh measurements"));
        } else if (m_round) {
            const double peak = std::max(forward, reflected);
            m_scale = std::pow(10.0, std::ceil(std::log10(std::max(1.0, peak))));
            setAccessibleName(tr("0 – %1 W").arg(m_scale));
        } else {
            // Keep the printed ratio and the intersection of the two
            // needles intact. Only the dial uses the shared multiplier.
            m_scale = 1;
            while (forward / m_scale > kForwardW || reflected / m_scale > kReflectedW) {
                m_scale *= 10;
            }
            setAccessibleName(tr("Watts ×%1").arg(m_scale));
        }
        update();
    }

    void setOnHidden(std::function<void()> callback) { m_onHidden = std::move(callback); }

private:
    // Printed endpoints and lower edge of the glass in the original
    // 1104 x 928 resources/meters/cross-needle.png (resources.qrc).
    static constexpr int kForwardW = 30;
    static constexpr int kReflectedW = 6;
    static constexpr int kGlassBottom = 736;
    const QPixmap m_art{crossNeedleArt()};
    CrossNeedleItem m_cross;
    double m_forward = -1;
    double m_reflected = -1;
    double m_scale = 1;
    bool m_round = false;
    std::function<void()> m_onHidden;

    void hideEvent(QHideEvent* event) override
    {
        if (m_onHidden) { m_onHidden(); }
        QWidget::hideEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (m_forward < 0 || m_reflected < 0) {
            p.drawText(rect(), Qt::AlignCenter, accessibleName());
            return;
        }
        if (!m_round) {
            if (m_art.isNull()) {
                p.drawText(rect(), Qt::AlignCenter, tr("Meter artwork unavailable"));
                return;
            }
            QRectF face(QPointF(), QSizeF(m_art.size()).scaled(size(), Qt::KeepAspectRatio));
            face.moveCenter(QRectF(rect()).center());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(face, m_art, m_art.rect());
            QRectF glass = face;
            glass.setHeight(face.height() * kGlassBottom / m_art.height());
            p.save();
            p.setClipRect(glass);
            const auto needle = [&](int channel, double watts, QColor colour) {
                const auto pivot = m_cross.needlePivot(channel, face);
                const auto tip = m_cross.needleTip(channel, watts / m_scale, face);
                p.setPen(QPen(colour, 2.4));
                p.drawLine(pivot, tip);
            };
            needle(0, m_forward, QColor("#27c7b7"));
            needle(1, m_reflected, QColor("#eb954a"));
            p.restore();
            const QRectF band(face.left(), glass.bottom(), face.width(), face.height() - glass.height());
            p.setPen(Qt::white);
            drawObjectText(p, band, accessibleName(), band.height() * 0.5);
            return;
        }
        const double w = width();
        const double h = height();
        const double r = std::min(h * 0.68, w * 0.40);
        // Round has a single left-to-right scale for both readings.
        constexpr double kSpan = 130;
        p.save();
        p.translate(w * 0.50, h * 0.83);
        p.rotate(-kSpan / 2);
        p.setPen(QPen(palette().text().color(), 1));
        for (int t = 0; t <= 10; ++t) {
            p.save();
            p.rotate(t * kSpan / 10);
            p.drawLine(QPointF(0, -r), QPointF(0, -r + (t % 5 == 0 ? 10 : 5)));
            p.restore();
        }
        const auto draw = [&](double watts, QColor colour, double length) {
            p.save();
            p.rotate(kSpan * watts / m_scale);
            p.setPen(QPen(colour, 2.4));
            p.drawLine(QPointF(), QPointF(0, -length));
            p.restore();
        };
        draw(m_forward, QColor("#27c7b7"), r);
        // Leave the forward tip visible when both powers are equal.
        draw(m_reflected, QColor("#eb954a"), r * 0.9);
        p.restore();
        p.drawText(rect(), Qt::AlignHCenter | Qt::AlignBottom, accessibleName());
    }
};
constexpr int kUsbRole = Qt::UserRole + 1;
QWidget* bridge(QWidget* owner, QPointer<RadioModel> model, bool live, bool compact)
{
    auto* panel = new QWidget(owner);
    auto* layout = new QVBoxLayout(panel);
    auto* header = new QHBoxLayout();
    auto* devices = new WaveNodeBox(panel);
    devices->setPlaceholderText(Q::tr("No WaveNode"));
    auto* sensor = new QSpinBox(panel);
    sensor->setRange(1, 4);
    sensor->setPrefix(Q::tr("Sensor "));
    auto* round = new QCheckBox(Q::tr("Round"), panel);
    header->addWidget(devices, 1);
    header->addWidget(sensor);
    header->addWidget(round);
    layout->addLayout(header);
    auto* face = new BridgeFace(panel);
    layout->addWidget(face, 1);
    auto* reading = new QLabel(Q::tr("Choose a WaveNode"), panel);
    reading->setWordWrap(true);
    layout->addWidget(reading);
    const QString caution = Q::tr("These watts have not been checked against a real WaveNode. "
                                  "Compare them with a power you know.");
    // One line in a container, where the dial needs the room.
    auto* unchecked = new QLabel(compact ? Q::tr("Watts not checked on a real meter.") : caution, panel);
    unchecked->setToolTip(compact ? caution : QString());
    unchecked->setObjectName(QStringLiteral("waveNodeUnchecked"));
    unchecked->setWordWrap(true);
    unchecked->hide();
    layout->addWidget(unchecked);
    if (!live || !model) { return panel; }
    Q::connect(round, &QCheckBox::toggled, face, &BridgeFace::setRound);
    // The meter editor accepts the station UUID even when the provider
    // is attached to another computer and has no local four-character ID.
    devices->setContextMenuPolicy(Qt::ActionsContextMenu);
    auto* copy = devices->addAction(Q::tr("Copy MMIO source UUID"));
    copy->setEnabled(false);
    Q::connect(copy, &QAction::triggered, devices, [devices] {
        const QUuid id(devices->currentData().toString());
        if (!id.isNull()) { QApplication::clipboard()->setText(id.toString(QUuid::WithoutBraces)); }
    });
    // A selection change or re-show must never display the previous
    // station / sensor under the new label, even for one refresh period.
    const auto clear = [=] {
        face->setMeasurement(-1, -1);
        reading->setText(Q::tr("Waiting for a WaveNode"));
        unchecked->hide();
        if (model && model->mainPowerMeter()) { model->mainPowerMeter()->setWaveNodeReport(panel, {}); }
    };
    face->setOnHidden(clear);
    Q::connect(devices, &QComboBox::currentIndexChanged, face, clear);
    Q::connect(sensor, &QSpinBox::valueChanged, face, clear);
    const auto describe = [devices, copy, sensor] {
        const QUuid id(devices->currentData().toString());
        copy->setEnabled(!id.isNull());
        devices->setToolTip(id.isNull() ? Q::tr("Waiting for a WaveNode. Set one up in Tools > WaveNode.")
            : Q::tr("Right-click to copy the MMIO source UUID. Use fwdpwr%1, refpwr%1 or swr%1 in a container meter.")
                .arg(sensor->value()));
    };
    Q::connect(devices, &QComboBox::currentIndexChanged, devices, describe);
    Q::connect(sensor, &QSpinBox::valueChanged, devices, describe);
    describe();
    auto* timer = new QTimer(panel);
    Q::connect(timer, &QTimer::timeout, panel, [=] {
        if (!panel->isVisible()) { return; }
        auto* tools = model ? model->findChild<AudioTools*>() : nullptr;
        if (!tools) { clear(); return; }
        const auto sources = tools->waveNode(sensor->value());
        for (const auto& guid : sources.keys()) {
            if (QUuid(guid).isNull()) { continue; }
            const int index = devices->findData(guid);
            const auto name = sources.value(guid).toObject().value("name").toString();
            const QString label = name.isEmpty() ? guid : name;
            if (index < 0) {
                devices->addItem(label, guid);
                if (devices->currentIndex() < 0) { devices->setCurrentIndex(0); }
            }
            else if (devices->itemText(index) != label) { devices->setItemText(index, label); }
            devices->setItemData(devices->findData(guid), sources.value(guid).toObject().value("usb").toBool(),
                                 kUsbRole);
        }
        // A USB meter that was switched off, or a finished replay, leaves the
        // list. An MMIO source can come back, so it stays.
        for (int index = devices->count() - 1; index >= 0; --index) {
            if (devices->itemData(index, kUsbRole).toBool()
                && !sources.contains(devices->itemData(index).toString())) {
                devices->removeItem(index);
            }
        }
        const auto source = sources.value(devices->currentData().toString()).toObject();
        const double f = source.value("fwdpwr").toDouble(-1);
        const double r = source.value("refpwr").toDouble(-1);
        const double s = source.value("swr").toDouble(-1);
        const double peak = source.value("peakpwr").toDouble(-1);
        const QString note = source.value("note").toString();
        const bool usb = source.value("usb").toBool();
        const QString swr = s >= 1 ? QString::number(s, 'f', 2) : Q::tr("unavailable");
        face->setMeasurement(f, r);
        unchecked->setVisible(usb);
        const bool readings = !source.isEmpty() && !(usb && !note.isEmpty()) && f >= 0 && r >= 0;
        const QString words = source.isEmpty() ? Q::tr("Waiting for a WaveNode") :
            usb && !note.isEmpty() ? note :
            usb && (f < 0 || r < 0) ? Q::tr("USB · no reading") :
            usb ? Q::tr("USB · live   FWD %1 W   Peak %2 W   REF %3 W   SWR %4").arg(f, 0, 'f', 1)
                .arg(peak, 0, 'f', 1).arg(r, 0, 'f', 1).arg(swr) :
            f < 0 || r < 0 ? Q::tr("MMIO · missing or stale forward / reflected power") :
            Q::tr("MMIO · live   FWD %1 W   REF %2 W   SWR %3").arg(f, 0, 'f', 1).arg(r, 0, 'f', 1)
                .arg(swr);
        reading->setText(readings ? unbrokenReadings(words) : words);
        if (auto* meter = model->mainPowerMeter()) {
            const auto report = devices->currentIndex() < 0 ? QString()
                : Q::tr("WaveNode · %1 · %2 · %3")
                    .arg(devices->currentText(), sensor->text(), words);
            meter->setWaveNodeReport(panel, report);
        }
    });
    timer->start(200);
    return panel;
}
}
void registerWaveNode(ContainerContentRegistry& registry, RadioModel* radio)
{
    const QString type = QStringLiteral("meter.waveNodePanel");
    registry.registerWidgetFactory(type, {type, QStringLiteral("WaveNode"), false, true, {}},
        [radio](const ContentEntry&, QWidget* parent, ContentRenderMode mode) {
            return bridge(parent, radio, mode == ContentRenderMode::Live, true);
        });
}
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent, AudioToolReceivers receivers)
{
    if (!radio) { return; }
    auto* tools = radio->findChild<AudioTools*>();
    if (!tools) { return; }
    if (!receivers.selected) { receivers.selected = [radio] { return radio->activeSlice(); }; }
    menu->addAction(Q::tr("RX Equalizer…"), parent, [=] {
        auto* slice = receivers.selected();
        if (!slice) { return; }
        const QString name = QStringLiteral("RxEqDialog%1").arg(slice->sliceIndex());
        auto* dlg = parent->findChild<TxEqDialog*>(name);
        if (!dlg) { dlg = new TxEqDialog(radio, parent, slice, receivers); dlg->setObjectName(name); }
        dlg->show();
        dlg->raise();
    });
    menu->addAction(Q::tr("Audio Chain…"), parent, [=] { inspector(parent, radio, tools, receivers); })
        ->setObjectName(QLatin1String(kAudioChainActionName));
    menu->addAction(Q::tr("TX Audio Guards…"), parent, [=] { guards(parent, radio, tools); });
    // Draft previews never edit a live source. This dialog changes only
    // the desktop's own providers and cannot configure a remote Core.
    if (radio->ownsLocalDsp()) {
        menu->addAction(Q::tr("Meter Data Sources (MMIO)…"), parent, [parent] {
            auto* dialog = parent->findChild<MmioEndpointsDialog*>(QString(), Qt::FindDirectChildrenOnly);
            if (!dialog) {
                dialog = new MmioEndpointsDialog(parent);
                dialog->setAttribute(Qt::WA_DeleteOnClose);
            }
            dialog->show();
            dialog->raise();
            dialog->activateWindow();
        });
    }
    menu->addAction(Q::tr("WaveNode…"), parent, [=] {
        auto* dlg = window(parent, Q::tr("WaveNode"));
        auto* layout = new QVBoxLayout(dlg);
        layout->addWidget(bridge(dlg, radio, true, false), 1);
        layout->addWidget(waveNodeUsbPanel(radio->findChild<WaveNodeUsb*>(), !radio->ownsLocalDsp(), dlg));
        dlg->resize(520, 460);
        dlg->show();
    });
}
}
