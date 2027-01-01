// =================================================================
// src/gui/setup/hardware/TransvertersTab.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See TransvertersTab.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-24 - The list and the Input box change rows only after a model
//                reset (resetItemsBeforeRowChange), so accessibility cannot
//                read a deleted cell; the wheel scrolls the page instead of
//                changing a value. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): the On box is a transmit setting.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23 - The warning about a Hermes Lite 2's key jack. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Works in a remote window (TransverterFacade), and names the
//                pins tab as the radio's tab is named. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Alt RX with the Hermes Lite 2 I/O board, and no mention of
//                Antenna Control on a radio without it. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - The input the IF band's row gives is the one a slice on the
//                transverter uses. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-22 - The selected row's on box is easy to read. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): original implementation, in
//                place of the XVTR tab. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include "gui/setup/hardware/TransvertersTab.h"

#include "core/BoardCapabilities.h"
#include "core/HardwareProfile.h"
#include "core/IoBoardHl2.h"
#include "core/OcMatrix.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RxJack.h"
#include "core/SkuUiProfile.h"
#include "core/accessories/AlexController.h"
#include "core/accessories/TransverterFacade.h"
#include "gui/QtCocoaAccessibleTableCache.h"
#include "gui/StyleConstants.h"
#include "gui/setup/HotKeySetupCommon.h"
#include "gui/setup/SetupFit.h"
#include "gui/setup/hardware/HardwareTransmitGate.h"
#include "gui/setup/hardware/Hl2KeyJackWarning.h"
#include "gui/setup/hardware/IndicatorColumn.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/GuardedComboBox.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace NereusSDR {

namespace {

enum ListColumn { kColumnEnabled, kColumnName, kColumnCovers, kColumnLo, kColumnInput,
                  kColumnThrough, kColumnCount };

constexpr int kListHeaderHeight = 26;
constexpr int kListRowHeight    = 25;
constexpr int kListRowsShown    = 3;
constexpr int kLabelWidth       = 72;
constexpr int kSpinWidth        = 92;
constexpr int kLoSpinWidth      = 112;
constexpr int kDriveSpinWidth   = 80;
constexpr int kAdjustSpinWidth  = 54;
constexpr int kAdjustPerRow     = 5;

constexpr double kMaxFrequencyMhz = TransverterFacade::kMaxFrequencyMhz;
constexpr double kMinLoMhz        = TransverterFacade::kMinLoMhz;
constexpr double kMaxLoMhz        = TransverterFacade::kMaxLoMhz;
constexpr double kMaxRxGainDb     = TransverterFacade::kMaxRxGainDb;

// The PA Gain page's limits for the same values.
constexpr double kMinDriveGainDb   = 38.8;
constexpr double kMaxDriveGainDb   = 100.0;
constexpr double kMaxDriveAdjustDb = 10.0;

constexpr int kFrequencyDecimals = 3;
constexpr int kLoDecimals        = 6;
constexpr double kHzPerMhz       = 1.0e6;

QLabel* plainLabel(const QString& text, QWidget* parent)
{
    return new QLabel(text, parent);
}

// A ticked box is the selected row's own blue and reads as empty there, so
// on that row its cell keeps the window's background.
QString enabledCellStyle(bool selected)
{
    return QStringLiteral("QWidget#hotKeyCell { background: %1; }")
        .arg(selected ? WorkspacePreview::roleColourName(Style::kAppBg, "app-bg")
                      : QStringLiteral("transparent"));
}

QLabel* helpLabel(QWidget* parent)
{
    auto* const label = new QLabel(parent);
    label->setWordWrap(true);
    label->setStyleSheet(QString::fromLatin1(Style::kSecondaryLabelStyle));
    return label;
}

QDoubleSpinBox* spinBox(const QString& name, double low, double high, double step, int decimals,
                        int width, QWidget* parent)
{
    auto* const spin = new QDoubleSpinBox(parent);
    spin->setObjectName(name);
    spin->setDecimals(decimals);
    spin->setRange(low, high);
    spin->setSingleStep(step);
    spin->setKeyboardTracking(false);
    spin->setFixedWidth(width);
    return spin;
}

// Leaves the box alone while it already shows the value, so a refresh does
// not wipe what is being typed.
template <typename Spin, typename Value>
void showValue(Spin* spin, Value value)
{
    const QSignalBlocker blocker(spin);
    const auto before = spin->value();
    if constexpr (std::is_same_v<Value, int>) {
        if (before == value) { return; }
    } else {
        const double half = 0.5 * std::pow(10.0, -spin->decimals());
        if (std::abs(before - value) < half) { return; }
    }
    spin->setValue(value);
}

QHBoxLayout* rowOf(std::initializer_list<QWidget*> widgets)
{
    auto* const row = new QHBoxLayout;
    row->setSpacing(6);
    for (QWidget* widget : widgets) {
        row->addWidget(widget);
    }
    row->addStretch(1);
    return row;
}

QGridLayout* fieldGrid(QGroupBox* group)
{
    auto* const grid = new QGridLayout(group);
    grid->setContentsMargins(10, 10, 10, 10);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(8);
    grid->setColumnMinimumWidth(0, kLabelWidth);
    grid->setColumnStretch(1, 1);
    return grid;
}

} // namespace

TransvertersTab::TransvertersTab(RadioModel* model, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_table(&model->transverterTable())
    , m_facade(model->transverterFacade())
{
    setObjectName(QStringLiteral("transvertersTab"));
    Style::applyDarkPageStyle(this);

    auto* const page = new QVBoxLayout(this);
    page->setContentsMargins(11, 10, 11, 10);
    page->setSpacing(10);

    buildList();

    m_tunePower = new QCheckBox(tr("TUNE uses each transverter's remembered power"), this);
    m_tunePower->setObjectName(QStringLiteral("transverterTunePower"));
    m_tunePower->setToolTip(tr("Off: TUNE uses the tune power chosen in Setup > Transmit, as on HF."));
    page->addWidget(m_tunePower);
    connect(m_tunePower, &QCheckBox::toggled, m_facade,
            &TransverterFacade::setTunePowerFromTransverter);

    m_editor = new QWidget(this);
    auto* const groups = new QVBoxLayout(m_editor);
    groups->setContentsMargins(0, 0, 0, 0);
    groups->setSpacing(10);
    auto* const top = new SetupFit::FitRow;
    top->setSpacing(8);
    top->addWidget(buildFrequencies(), 1);
    top->addWidget(buildReceive(), 1);
    groups->addLayout(top);
    auto* const bottom = new SetupFit::FitRow;
    bottom->setSpacing(8);
    bottom->addWidget(buildTransmit(), 1);
    bottom->addWidget(buildPins(), 1);
    groups->addLayout(bottom);
    page->addWidget(m_editor);
    page->addStretch(1);

    // Qt would give these the focus from the wheel alone.
    for (QAbstractSpinBox* const spin : findChildren<QAbstractSpinBox*>()) {
        spin->setFocusPolicy(Qt::StrongFocus);
        spin->installEventFilter(this);
    }
    m_input->setFocusPolicy(Qt::StrongFocus);

    followModel();
    refresh();
}

bool TransvertersTab::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        const auto* const spin = qobject_cast<QAbstractSpinBox*>(watched);
        if (spin != nullptr && !spin->hasFocus()) {
            event->ignore();  // Qt offers it to the page next
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

// ── The list ─────────────────────────────────────────────────────────────

void TransvertersTab::buildList()
{
    auto* const group = new QGroupBox(tr("Transverters"), this);
    auto* const layout = new QVBoxLayout(group);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    m_list = new QTableWidget(0, kColumnCount, group);
    m_list->setObjectName(QStringLiteral("transverterList"));
    m_list->setAccessibleName(tr("Transverters"));
    m_list->setHorizontalHeaderLabels({QString(), tr("Name"), tr("Covers (MHz)"), tr("LO (MHz)"),
                                       tr("Input"), tr("Transmit through")});
    m_list->setStyleSheet(HotKeySetup::listStyle()
                          + QStringLiteral("QTableWidget { font-size: 12px; }"));
    m_list->setShowGrid(false);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->verticalHeader()->setVisible(false);
    m_list->verticalHeader()->setDefaultSectionSize(kListRowHeight);
    QHeaderView* const header = m_list->horizontalHeader();
    header->setFixedHeight(kListHeaderHeight);
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header->setHighlightSections(false);
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setSectionResizeMode(kColumnThrough, QHeaderView::Stretch);
    m_list->setColumnWidth(kColumnEnabled, 28);
    m_list->setColumnWidth(kColumnName, 50);
    m_list->setColumnWidth(kColumnCovers, 152);
    m_list->setColumnWidth(kColumnLo, 96);
    m_list->setColumnWidth(kColumnInput, 130);
    m_list->setFixedHeight(kListHeaderHeight + kListRowsShown * kListRowHeight + 2);
    layout->addWidget(m_list);
    connect(m_list, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        if (!m_refreshing && row >= 0 && row < m_listSlots.size()) {
            selectSlot(m_listSlots.at(row));
        }
    });

    m_add = new QPushButton(tr("Add transverter"), group);
    m_add->setObjectName(QStringLiteral("transverterAdd"));
    m_remove = new QPushButton(tr("Remove"), group);
    m_remove->setObjectName(QStringLiteral("transverterRemove"));
    m_count = plainLabel(QString(), group);
    m_count->setObjectName(QStringLiteral("transverterCount"));
    layout->addLayout(rowOf({m_add, m_remove, m_count}));
    connect(m_add, &QPushButton::clicked, this, [this]() {
        m_addAsked = !m_model->ownsLocalDsp();
        const int slot = m_facade->addSlot();
        if (slot >= 0) {
            selectSlot(slot);
            m_name->setFocus();
            m_name->selectAll();
        }
    });
    connect(m_remove, &QPushButton::clicked, this, [this]() { m_facade->removeSlot(m_slot); });

    static_cast<QVBoxLayout*>(this->layout())->addWidget(group);
}

// ── The editor ───────────────────────────────────────────────────────────

QGroupBox* TransvertersTab::buildFrequencies()
{
    auto* const group = new QGroupBox(tr("Frequencies"), m_editor);
    QGridLayout* const grid = fieldGrid(group);

    m_name = new QLineEdit(group);
    m_name->setObjectName(QStringLiteral("transverterName"));
    m_name->setMaxLength(TransverterTable::kMaxNameLength);
    m_name->setFixedWidth(70);
    m_name->setToolTip(tr("Up to 5 characters. The band buttons and the slice flag show it."));
    m_begin = spinBox(QStringLiteral("transverterBegin"), 0.0, kMaxFrequencyMhz, 1.0,
                      kFrequencyDecimals, kSpinWidth, group);
    m_end = spinBox(QStringLiteral("transverterEnd"), 0.0, kMaxFrequencyMhz, 1.0,
                    kFrequencyDecimals, kSpinWidth, group);
    m_lo = spinBox(QStringLiteral("transverterLo"), kMinLoMhz, kMaxLoMhz, 1.0, kLoDecimals,
                   kLoSpinWidth, group);
    m_loError = spinBox(QStringLiteral("transverterLoError"), TransverterTable::kMinLoErrorKhz,
                        TransverterTable::kMaxLoErrorKhz, 1.0, 3, kSpinWidth, group);
    m_begin->setToolTip(tr("Where the transverter's band starts, in MHz."));
    m_end->setToolTip(tr("Where the transverter's band ends, in MHz."));
    m_lo->setToolTip(tr("The transverter's local oscillator: its band minus the IF the radio tunes."));
    m_loError->setToolTip(tr("Corrects an oscillator that is off frequency."));
    m_ifLine = helpLabel(group);
    m_ifLine->setObjectName(QStringLiteral("transverterIf"));
    m_overlapLine = helpLabel(group);
    m_overlapLine->setObjectName(QStringLiteral("transverterOverlap"));

    grid->addWidget(plainLabel(tr("Name:"), group), 0, 0);
    grid->addLayout(rowOf({m_name}), 0, 1);
    grid->addWidget(plainLabel(tr("Covers:"), group), 1, 0);
    grid->addLayout(rowOf({m_begin, plainLabel(tr("to"), group), m_end}), 1, 1);
    grid->addWidget(plainLabel(tr("LO:"), group), 2, 0);
    grid->addLayout(rowOf({m_lo, plainLabel(tr("MHz"), group)}), 2, 1);
    grid->addWidget(plainLabel(tr("LO error:"), group), 3, 0);
    grid->addLayout(rowOf({m_loError, plainLabel(tr("kHz"), group)}), 3, 1);
    grid->addWidget(m_ifLine, 4, 0, 1, 2);
    grid->addWidget(m_overlapLine, 5, 0, 1, 2);
    grid->setRowStretch(6, 1);

    connect(m_name, &QLineEdit::editingFinished, this, [this]() {
        if (m_refreshing || !m_name->isModified()) {
            return;
        }
        m_name->setModified(false);
        const QString typed = m_name->text().trimmed().toUpper();
        edit([this, &typed](Transverter& t) {
            t.name = typed.isEmpty() ? bandLabel(bandForTransverterSlot(m_slot)) : typed;
        });
    });
    const auto bind = [this](QDoubleSpinBox* spin, double Transverter::*field) {
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, field](double value) {
            edit([field, value](Transverter& t) { t.*field = value; });
        });
    };
    bind(m_begin, &Transverter::beginMhz);
    bind(m_end, &Transverter::endMhz);
    bind(m_lo, &Transverter::loMhz);
    bind(m_loError, &Transverter::loErrorKhz);
    return group;
}

QGroupBox* TransvertersTab::buildReceive()
{
    auto* const group = new QGroupBox(tr("Receive"), m_editor);
    QGridLayout* const grid = fieldGrid(group);

    m_input = new GuardedComboBox(group);
    m_input->setObjectName(QStringLiteral("transverterInput"));
    m_input->setToolTip(tr("The jack the transverter's receive output is on."));
    m_input->setMinimumWidth(190);
    m_landing = helpLabel(group);
    m_landing->setObjectName(QStringLiteral("transverterLanding"));
    m_rxGain = spinBox(QStringLiteral("transverterRxGain"), -kMaxRxGainDb, kMaxRxGainDb, 0.1, 1,
                       kSpinWidth, group);
    m_rxGain->setToolTip(tr("The transverter's receive gain."));
    m_rxGainHelp = helpLabel(group);
    m_rxGainHelp->setObjectName(QStringLiteral("transverterRxGainHelp"));

    grid->addWidget(plainLabel(tr("Input:"), group), 0, 0);
    grid->addLayout(rowOf({m_input}), 0, 1);
    grid->addWidget(m_landing, 1, 0, 1, 2);
    grid->addWidget(plainLabel(tr("RX gain:"), group), 2, 0);
    grid->addLayout(rowOf({m_rxGain, plainLabel(tr("dB"), group)}), 2, 1);
    grid->addWidget(m_rxGainHelp, 3, 0, 1, 2);
    grid->setRowStretch(4, 1);

    connect(m_input, &QComboBox::activated, this, [this](int index) {
        const RxJack jack = static_cast<RxJack>(m_input->itemData(index).toInt());
        edit([jack](Transverter& t) { t.input = jack; });
    });
    connect(m_rxGain, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        edit([value](Transverter& t) { t.rxGainDb = value; });
    });
    return group;
}

QGroupBox* TransvertersTab::buildTransmit()
{
    auto* const group = new QGroupBox(tr("Transmit"), m_editor);
    auto* const layout = new QVBoxLayout(group);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(6);

    m_throughGroup = new QButtonGroup(this);
    for (int i = 0; i < int(m_through.size()); ++i) {
        auto* const button = new QRadioButton(group);
        button->setObjectName(QStringLiteral("transverterThrough%1").arg(i));
        m_throughGroup->addButton(button, i);
        layout->addWidget(button);
        m_through[std::size_t(i)] = button;
    }
    connect(m_throughGroup, &QButtonGroup::idClicked, this, [this](int id) {
        edit([id](Transverter& t) { t.txThrough = static_cast<TransmitThrough>(id); });
    });

    auto* const fields = new QGridLayout;
    fields->setHorizontalSpacing(6);
    fields->setVerticalSpacing(6);
    fields->setColumnMinimumWidth(0, kLabelWidth + 14);
    fields->setColumnStretch(1, 1);
    m_driveGain = spinBox(QStringLiteral("transverterDriveGain"), kMinDriveGainDb, kMaxDriveGainDb,
                          0.1, 1, kDriveSpinWidth, group);
    m_driveGain->setToolTip(tr("The transverter's gain in PA > PA Gain. Higher gives less drive."));
    m_power = new QSpinBox(group);
    m_power->setObjectName(QStringLiteral("transverterPower"));
    m_power->setRange(0, 100);
    m_power->setKeyboardTracking(false);
    m_power->setFixedWidth(kDriveSpinWidth);
    m_power->setToolTip(tr("The RF Power slider remembers this on this transverter"));
    QLabel* const gainLabel = plainLabel(tr("Drive gain:"), group);
    QLabel* const gainUnit = plainLabel(tr("dB"), group);
    QLabel* const powerLabel = plainLabel(tr("Power:"), group);
    QLabel* const powerUnit = plainLabel(tr("%"), group);
    fields->addWidget(gainLabel, 0, 0);
    fields->addLayout(rowOf({m_driveGain, gainUnit}), 0, 1);
    fields->addWidget(powerLabel, 1, 0);
    fields->addLayout(rowOf({m_power, powerUnit}), 1, 1);
    layout->addSpacing(4);
    layout->addLayout(fields);
    m_driveWidgets = {gainLabel, m_driveGain, gainUnit};
    m_powerWidgets = {powerLabel, m_power, powerUnit};

    QLabel* const adjustLabel = plainLabel(tr("Drive adjust (dB):"), group);
    layout->addWidget(adjustLabel);
    m_driveWidgets.append(adjustLabel);
    auto* const steps = new QGridLayout;
    steps->setHorizontalSpacing(4);
    steps->setVerticalSpacing(2);
    for (int step = 0; step < kDriveSteps; ++step) {
        const int percent = (step + 1) * 10;
        const int column = step % kAdjustPerRow;
        const int row = 2 * (step / kAdjustPerRow);
        auto* const label = plainLabel(tr("%1%").arg(percent), group);
        label->setStyleSheet(QString::fromLatin1(Style::kSecondaryLabelStyle));
        QDoubleSpinBox* const spin =
            spinBox(QStringLiteral("transverterAdjust%1").arg(percent), -kMaxDriveAdjustDb,
                    kMaxDriveAdjustDb, 0.1, 1, kAdjustSpinWidth, group);
        spin->setToolTip(tr("Drive correction at %1% power, as in PA > PA Gain.").arg(percent));
        steps->addWidget(label, row, column);
        steps->addWidget(spin, row + 1, column);
        m_driveAdjust[std::size_t(step)] = spin;
        m_driveWidgets.append(label);
        m_driveWidgets.append(spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, step](double value) {
            editDrive([this, step, value](PaProfile& profile) {
                profile.setAdjust(bandForTransverterSlot(m_slot), step, static_cast<float>(value));
            }, step);
        });
    }
    steps->setColumnStretch(kAdjustPerRow, 1);
    layout->addLayout(steps);
    layout->addStretch(1);

    connect(m_driveGain, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        editDrive([this, value](PaProfile& profile) {
            profile.setGainForBand(bandForTransverterSlot(m_slot), static_cast<float>(value));
        }, -1);
    });
    connect(m_power, &QSpinBox::valueChanged, this, [this](int value) {
        if (!m_refreshing && m_slot >= 0) {
            m_facade->setPower(m_slot, value);
        }
    });
    return group;
}

QGroupBox* TransvertersTab::buildPins()
{
    m_pinsGroup = new QGroupBox(tr("Band output pins"), m_editor);
    auto* const layout = new QVBoxLayout(m_pinsGroup);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto* const grid = new QGridLayout;
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(8);
    grid->setColumnMinimumWidth(0, 40);
    grid->addWidget(plainLabel(tr("RX"), m_pinsGroup), 1, 0);
    m_txPinsLabel = plainLabel(tr("TX"), m_pinsGroup);
    grid->addWidget(m_txPinsLabel, 2, 0);
    for (int pin = 0; pin < kPinCount; ++pin) {
        grid->setColumnMinimumWidth(pin + 1, 32);
        grid->addWidget(plainLabel(tr("P%1").arg(pin + 1), m_pinsGroup), 0, pin + 1, Qt::AlignHCenter);
        for (const bool tx : {false, true}) {
            auto* const box = new QCheckBox(m_pinsGroup);
            box->setObjectName(QStringLiteral("transverter%1Pin%2")
                                   .arg(tx ? QStringLiteral("Tx") : QStringLiteral("Rx")).arg(pin + 1));
            box->setAccessibleName(tr("%1 pin %2").arg(tx ? tr("TX") : tr("RX")).arg(pin + 1));
            box->setToolTip(tx ? tr("Pin %1 is on while this transverter transmits.").arg(pin + 1)
                               : tr("Pin %1 is on while this transverter receives.").arg(pin + 1));
            IndicatorColumn::fitToIndicator(box);
            grid->addWidget(box, tx ? 2 : 1, pin + 1, Qt::AlignHCenter);
            (tx ? m_txPins : m_rxPins)[std::size_t(pin)] = box;
            connect(box, &QCheckBox::toggled, this, [this, pin, tx](bool on) {
                if (!m_refreshing && m_slot >= 0) {
                    m_model->ocMatrixMutable().setPin(bandForTransverterSlot(m_slot), pin, tx, on);
                }
            });
        }
    }
    grid->setColumnStretch(kPinCount + 1, 1);
    layout->addLayout(grid);

    m_pinsHelp = helpLabel(m_pinsGroup);
    m_pinsHelp->setObjectName(QStringLiteral("transverterPinsHelp"));
    layout->addWidget(m_pinsHelp);
    m_keyWarning = helpLabel(m_pinsGroup);
    m_keyWarning->setObjectName(QStringLiteral("transverterKeyWarning"));
    m_keyWarning->setStyleSheet(
        QStringLiteral("QLabel { color: %1; }").arg(QLatin1String(Style::kAmberText)));
    layout->addWidget(m_keyWarning);
    m_openOcOutputs = new QPushButton(m_pinsGroup);
    m_openOcOutputs->setObjectName(QStringLiteral("transverterOpenOcOutputs"));
    layout->addLayout(rowOf({m_openOcOutputs}));
    layout->addStretch(1);
    connect(m_openOcOutputs, &QPushButton::clicked, this, &TransvertersTab::ocOutputsRequested);
    return m_pinsGroup;
}

// ── The model ────────────────────────────────────────────────────────────

void TransvertersTab::followModel()
{
    const auto changed = [this](int slot) {
        m_typed[std::size_t(slot)].reset();
        const bool added = m_addAsked && m_table->slot(slot).used && !m_listSlots.contains(slot);
        refresh();
        if (added) {
            m_addAsked = false;
            selectSlot(slot);
            m_name->setFocus();
            m_name->selectAll();
        }
    };
    connect(m_table, &TransverterTable::slotChanged, this, changed);
    connect(m_table, &TransverterTable::slotRemoved, this, changed);
    const auto refreshNow = [this]() { refresh(); };
    // A remote window's Core came, went, or put its values back.
    connect(m_facade, &TransverterFacade::changed, this, refreshNow);
    connect(m_table, &TransverterTable::tunePowerFromTransverterChanged, this, refreshNow);
    connect(&m_model->transmitModel(), &TransmitModel::powerByBandChanged, this, refreshNow);
    connect(&m_model->ocMatrixMutable(), &OcMatrix::changed, this, refreshNow);
    connect(&m_model->alexControllerMutable(), &AlexController::antennaChanged, this, refreshNow);
    connect(&m_model->ioBoardMutable(), &IoBoardHl2::detectedChanged, this, refreshNow);
    if (PaProfileManager* const profiles = m_model->paProfileManager()) {
        connect(profiles, &PaProfileManager::activeProfileChanged, this, refreshNow);
        connect(profiles, &PaProfileManager::profileSaved, this, refreshNow);
        connect(profiles, &PaProfileManager::profileDataChanged, this, refreshNow);
        connect(profiles, &PaProfileManager::bankLoaded, this, refreshNow);
    }
    connect(m_model, &RadioModel::currentRadioChanged, this, [this]() {
        m_typed.fill(std::nullopt);  // typed for the last radio
        refresh();
    });
    connect(m_model, &RadioModel::coreOnAirChanged, this, refreshNow);
    connect(m_model, &RadioModel::transmitHolderChanged, this, refreshNow);
    connect(m_model, &RadioModel::transmitBandChanged, this, refreshNow);
}

Transverter TransvertersTab::shown(int slot) const
{
    if (slot < 0) {
        return {};
    }
    return m_typed[std::size_t(slot)].value_or(m_table->slot(slot));
}

void TransvertersTab::edit(const std::function<void(Transverter&)>& change)
{
    if (m_refreshing || m_slot < 0) {
        return;
    }
    const int slot = m_slot;
    Transverter next = shown(slot);
    change(next);
    if (next.beginMhz < next.endMhz && !ifTunable(next)) {
        next.enabled = false;
    }
    if (m_facade->setSlot(slot, next)) {
        m_typed[std::size_t(slot)].reset();
    } else {
        m_typed[std::size_t(slot)] = next;
    }
    refresh();
}

void TransvertersTab::setEnabledInTable(int slot, bool on)
{
    if (m_refreshing) {
        return;
    }
    selectSlot(slot);
    edit([on](Transverter& t) { t.enabled = on; });
}

void TransvertersTab::editDrive(const std::function<void(PaProfile&)>& change, int adjustStep)
{
    PaProfileManager* const profiles = m_model->paProfileManager();
    const PaProfile* const active = profiles ? profiles->activeProfile() : nullptr;
    if (m_refreshing || m_slot < 0 || active == nullptr) {
        return;
    }
    PaProfile changed = *active;
    change(changed);
    profiles->saveProfile(active->name(), changed);
    // On the air the radio follows at once, as from PA Gain.
    if (m_model->ownsLocalDsp() && m_model->paOnAirNow()
        && PaProfile::rowForBand(bandForTransverterSlot(m_slot)) == m_model->paOnAirBandIndex()) {
        m_model->applyPaEditOnAir(adjustStep < 0 ? RadioModel::PaProfileAction::SetGain
                                                 : RadioModel::PaProfileAction::SetAdjust,
                                  adjustStep);
    }
}

void TransvertersTab::selectSlot(int slot)
{
    if (slot != m_slot && m_table->slot(slot).used) {
        m_slot = slot;
        refresh();
    }
}

// ── Texts ────────────────────────────────────────────────────────────────

bool TransvertersTab::ifTunable(const Transverter& transverter) const
{
    return TransverterTable::ifTunable(transverter, m_model->boardCapabilities());
}

QString TransvertersTab::ifText(const Transverter& transverter) const
{
    if (transverter.beginMhz >= transverter.endMhz) {
        return transverter.endMhz > 0.0
            ? tr("The range has to end above where it starts. Nothing is saved until it does.")
            : tr("Set the range and LO. A new transverter stays off until the radio can tune its IF.");
    }
    const auto ifMhz = [&transverter](double mhz) {
        return QString::number(TransverterTable::toIfHz(transverter, mhz * kHzPerMhz) / kHzPerMhz,
                               'f', kFrequencyDecimals);
    };
    const QString range = tr("IF %1 to %2 MHz").arg(ifMhz(transverter.beginMhz), ifMhz(transverter.endMhz));
    if (ifTunable(transverter)) {
        return tr("%1, on the %2 row. The radio can tune it.")
            .arg(range, bandLabel(TransverterTable::ifBand(transverter)));
    }
    const Band band = TransverterTable::ifBand(transverter);
    const QString where = band == Band::GEN ? tr("%1.").arg(range)
                                            : tr("%1, on the %2 row.").arg(range, bandLabel(band));
    return tr("%1 The radio cannot tune this IF, so it stays off.").arg(where);
}

QString TransvertersTab::overlapText(const Transverter& transverter) const
{
    if (!transverter.enabled) {
        return {};
    }
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const Transverter& other = m_table->slot(slot);
        if (slot == m_slot || !other.used || !other.enabled
            || other.beginMhz >= transverter.endMhz || transverter.beginMhz >= other.endMhz) {
            continue;
        }
        // Typing picks the lowest slot (TransverterTable::selectFor).
        const bool otherFirst = slot < m_slot;
        return tr("Overlaps %1; typed frequencies pick %2 unless a slice is already on %3.")
            .arg(other.name, otherFirst ? other.name : transverter.name,
                 otherFirst ? transverter.name : other.name);
    }
    return {};
}

QString TransvertersTab::landingText(const Transverter& transverter) const
{
    const BoardCapabilities& caps = m_model->boardCapabilities();
    const SkuUiProfile sku = skuUiProfileFor(m_model->hardwareProfile().model);
    RxJack jack = transverter.input;
    QString row;
    if (jack == RxJack::SameAsIfBand && !sku.hasAntennaTab) {
        jack = RxJack::Ant1;    // one antenna input, and no Antenna Control
    }
    if (jack == RxJack::SameAsIfBand) {
        const Band band = TransverterTable::ifBand(transverter);
        const bool known = transverter.beginMhz < transverter.endMhz
            && (band != Band::GEN || ifTunable(transverter));
        row = known ? tr("Uses the %1 row in Antenna Control. ").arg(bandLabel(band))
                    : tr("Uses the IF band's row in Antenna Control. ");
        const AlexController& alex = m_model->alexController();
        const int rxOnlyAnt = caps.hasAlex
            ? AlexController::rxOnlyAntInUse(alex.rxOnlyAnt(band), /*xvtr=*/true)
            : alex.rxOnlyAnt(band);
        jack = known ? jackFromAlexBand(alex.rxAnt(band), rxOnlyAnt) : RxJack::Ant1;
    }
    const bool second = jackRoute(caps, sku, jack, 1, m_model->ioBoard().isDetected()).adc == 1;
    return row + (second ? tr("Lands on the second receiver (%1 jack).").arg(jackLabel(sku, jack))
                         : tr("Lands on the first receiver."));
}

QString TransvertersTab::transmitText(TransmitThrough through) const
{
    switch (through) {
    case TransmitThrough::XvtrOutput:
        // The Hermes Lite 2 has no transverter output of its own.
        return m_model->boardCapabilities().board == HPSDRHW::HermesLite
            ? tr("RF output, radio PA off") : tr("XVTR output, radio PA off");
    case TransmitThrough::AntennaOutput:
        return tr("Antenna output, radio PA on");
    case TransmitThrough::ReceiveOnly:
        break;
    }
    return tr("Receive only");
}

void TransvertersTab::setTransmitNotOffered(const QString& reason)
{
    if (reason != m_transmitNotOffered) {
        m_transmitNotOffered = reason;
        refresh();
    }
}

QString TransvertersTab::pinsTabName() const
{
    // As HardwarePage names it.
    return m_model->boardCapabilities().hasIoBoardHl2 ? tr("Hermes Lite Control")
                                                      : tr("OC Outputs");
}

QString TransvertersTab::noRadioReason() const
{
    if (const QString reason = m_facade->unavailableReason(); !reason.isEmpty()) {
        return reason;
    }
    return !m_facade->hasRadio() && m_model->currentRadioInfo().macAddress.isEmpty()
        ? tr("Connect to a radio to set up its transverters.") : QString();
}

QString TransvertersTab::driveLockReason() const
{
    // PA Gain's own rule on the air (PaGainByBandPage::applyPaSettingsGate).
    if (!m_model->isCoreOnAir()) {
        return {};
    }
    if (PaProfile::rowForBand(bandForTransverterSlot(m_slot)) != m_model->paOnAirBandIndex()) {
        return RadioModel::paOnAirLockedReason();
    }
    return m_model->holdsTransmitHere() ? QString() : RadioModel::paHolderOnlyReason();
}

// ── Showing it ───────────────────────────────────────────────────────────

void TransvertersTab::refresh()
{
    const QScopedValueRollback<bool> refreshing(m_refreshing, true);
    if (m_slot < 0 || !m_table->slot(m_slot).used) {
        m_slot = -1;
        for (int slot = 0; slot < kTransverterCount && m_slot < 0; ++slot) {
            m_slot = m_table->slot(slot).used ? slot : -1;
        }
    }
    const Transverter transverter = shown(m_slot);
    refreshList();
    refreshFrequencies(transverter);
    refreshReceive(transverter);
    refreshTransmit(transverter);
    refreshPins();
    refreshAvailability(transverter);
}

void TransvertersTab::refreshList()
{
    QList<int> used;
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        if (m_table->slot(slot).used) {
            used.append(slot);
        }
    }
    if (used != m_listSlots || m_list->rowCount() == 0) {
        m_listSlots = used;
        m_enabledBoxes.clear();
        m_list->clearSpans();
        // Drops the cell widgets too; every row is built again below.
        resetItemsBeforeRowChange(m_list);
        m_list->setRowCount(0);
        m_list->setRowCount(std::max(1, int(used.size())));
        for (int row = 0; row < used.size(); ++row) {
            auto* const cell = new QWidget;
            HotKeySetup::makeCellClear(cell);
            auto* const layout = new QHBoxLayout(cell);
            layout->setContentsMargins(0, 0, 0, 0);
            auto* const box = new QCheckBox(cell);
            box->setObjectName(QStringLiteral("transverterEnabled%1").arg(used.at(row)));
            box->setStyleSheet(QStringLiteral("QCheckBox { background: transparent; }"));
            IndicatorColumn::fitToIndicator(box);
            layout->addWidget(box, 0, Qt::AlignCenter);
            m_list->setCellWidget(row, kColumnEnabled, cell);
            m_enabledBoxes.append(box);
            for (int column = kColumnName; column < kColumnCount; ++column) {
                auto* const item = new QTableWidgetItem;
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                m_list->setItem(row, column, item);
            }
            connect(box, &QCheckBox::toggled, this,
                    [this, slot = used.at(row)](bool on) { setEnabledInTable(slot, on); });
        }
        if (used.isEmpty()) {
            auto* const empty = new QTableWidgetItem(tr("No transverters."));
            empty->setFlags(Qt::ItemIsEnabled);
            m_list->setItem(0, 0, empty);
            m_list->setSpan(0, 0, 1, kColumnCount);
        }
    }

    // With accessibility on, macOS drops the cells VoiceOver holds each time
    // the table announces a change, and they then read as nothing. The cells
    // read their text from the items, so new text is only painted.
    const QSignalBlocker quietItems(itemViewResetsActive() ? m_list->model() : nullptr);
    const SkuUiProfile sku = skuUiProfileFor(m_model->hardwareProfile().model);
    for (int row = 0; row < used.size(); ++row) {
        const Transverter t = shown(used.at(row));
        const auto number = [](double mhz, int decimals) { return QString::number(mhz, 'f', decimals); };
        const QStringList texts{
            t.name,
            tr("%1 to %2").arg(number(t.beginMhz, kFrequencyDecimals), number(t.endMhz, kFrequencyDecimals)),
            number(t.loMhz, kLoDecimals), jackLabel(sku, t.input), transmitText(t.txThrough)};
        const QColor color = WorkspacePreview::roleColour(
            QColor(QLatin1String(t.enabled ? Style::kTextPrimary : Style::kDisabledText)),
            t.enabled ? "text" : "text-inactive");
        for (int column = kColumnName; column < kColumnCount; ++column) {
            QTableWidgetItem* const item = m_list->item(row, column);
            item->setText(texts.at(column - kColumnName));
            item->setToolTip(texts.at(column - kColumnName));
            item->setForeground(color);
        }
        QCheckBox* const box = m_enabledBoxes.at(row);
        const QSignalBlocker blocker(box);
        const bool complete = t.beginMhz < t.endMhz && ifTunable(t);
        box->setChecked(t.enabled);
        // On or off says whether it transmits.
        const bool offered = m_transmitNotOffered.isEmpty();
        box->setEnabled(offered && (complete || t.enabled));
        box->parentWidget()->setStyleSheet(enabledCellStyle(used.at(row) == m_slot));
        box->setAccessibleName(tr("%1 on").arg(t.name));
        box->setToolTip(!offered ? m_transmitNotOffered
                        : complete ? tr("Off keeps the settings but takes %1 out of use.").arg(t.name)
                                   : ifText(t));
    }
    m_list->viewport()->update();
    if (const int row = int(used.indexOf(m_slot)); row >= 0 && m_list->currentRow() != row) {
        m_list->setCurrentCell(row, kColumnName);
    }
    m_count->setText(tr("%1 of %2").arg(used.size()).arg(kTransverterCount));
}

void TransvertersTab::refreshFrequencies(const Transverter& transverter)
{
    if (!m_name->isModified() || !m_name->hasFocus()) {
        m_name->setText(transverter.name);
    }
    showValue(m_begin, transverter.beginMhz);
    showValue(m_end, transverter.endMhz);
    showValue(m_lo, transverter.loMhz);
    showValue(m_loError, transverter.loErrorKhz);

    const bool tunable = ifTunable(transverter);
    m_ifLine->setText(transverter.used ? ifText(transverter) : QString());
    m_ifLine->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 11px; }")
                                .arg(QLatin1String(tunable ? Style::kGreenText : Style::kAmberText)));
    m_overlapLine->setText(overlapText(transverter));
    m_overlapLine->setVisible(!m_overlapLine->text().isEmpty());
}

void TransvertersTab::refreshReceive(const Transverter& transverter)
{
    const SkuUiProfile sku = skuUiProfileFor(m_model->hardwareProfile().model);
    QList<RxJack> jacks{RxJack::SameAsIfBand};
    jacks.append(offeredJacks(m_model->boardCapabilities(), sku,
                              m_model->ioBoard().isDetected()));
    const bool offered = jacks.contains(transverter.input);
    const bool needsIoBoard = transverter.input == RxJack::Hl2AltRx
        && m_model->boardCapabilities().hasIoBoardHl2;
    const QString notOffered = needsIoBoard
        ? tr("Alt RX needs the I/O board, which was not found.")
        : tr("This radio has no such jack.");
    if (!offered) {
        jacks.append(transverter.input);
    }
    const QSignalBlocker blocker(m_input);
    bool same = m_input->count() == jacks.size();
    for (int i = 0; same && i < jacks.size(); ++i) {
        same = m_input->itemData(i).toInt() == int(jacks.at(i))
            && m_input->itemText(i) == jackLabel(sku, jacks.at(i));
    }
    if (!same) {
        resetItemsBeforeRowChange(m_input);
        m_input->clear();
        for (const RxJack jack : jacks) {
            m_input->addItem(jackLabel(sku, jack), int(jack));
        }
        if (!offered) {
            HotKeySetup::disableComboItem(m_input, m_input->count() - 1, notOffered);
        }
    }
    m_input->setCurrentIndex(m_input->findData(int(transverter.input)));
    m_landing->setText(offered ? landingText(transverter) : notOffered);

    showValue(m_rxGain, transverter.rxGainDb);
    const QString gain = QString::number(std::abs(transverter.rxGainDb), 'f', 1);
    m_rxGainHelp->setText(
        transverter.rxGainDb == 0.0 ? tr("Meters read what the radio hears at the IF.")
        : transverter.rxGainDb > 0.0
            ? tr("Meters, the panadapter scale, squelch and CAT read %1 dB lower, as at the "
                 "transverter's antenna.").arg(gain)
            : tr("Meters, the panadapter scale, squelch and CAT read %1 dB higher, as at the "
                 "transverter's antenna.").arg(gain));
}

void TransvertersTab::refreshTransmit(const Transverter& transverter)
{
    for (int i = 0; i < int(m_through.size()); ++i) {
        m_through[std::size_t(i)]->setText(transmitText(static_cast<TransmitThrough>(i)));
    }
    m_through[std::size_t(transverter.txThrough)]->setChecked(true);
    if (m_slot < 0) {
        return;
    }
    const Band band = bandForTransverterSlot(m_slot);
    showValue(m_power, m_model->transmitModel().powerForBand(band));
    const PaProfileManager* const profiles = m_model->paProfileManager();
    if (const PaProfile* const active = profiles ? profiles->activeProfile() : nullptr) {
        showValue(m_driveGain, double(active->getGainForBand(band, /*driveValue=*/-1)));
        for (int step = 0; step < kDriveSteps; ++step) {
            showValue(m_driveAdjust[std::size_t(step)], double(active->getAdjust(band, step)));
        }
    }
}

void TransvertersTab::refreshPins()
{
    for (int pin = 0; pin < kPinCount; ++pin) {
        const Band band = bandForTransverterSlot(m_slot);
        const OcMatrix& matrix = m_model->ocMatrix();
        m_rxPins[std::size_t(pin)]->setChecked(m_slot >= 0 && matrix.pinEnabled(band, pin, false));
        m_txPins[std::size_t(pin)]->setChecked(m_slot >= 0 && matrix.pinEnabled(band, pin, true));
    }
    m_pinsHelp->setText(tr("The same pins as %1 > Transverters. TX pin actions for all "
                           "transverters are set there.").arg(pinsTabName()));
    m_openOcOutputs->setText(tr("Open %1").arg(pinsTabName()));
    m_keyWarning->setText(Hl2KeyJackWarning::textFor(*m_model, {m_slot}));
    m_keyWarning->setVisible(!m_keyWarning->text().isEmpty());
}

void TransvertersTab::refreshAvailability(const Transverter& transverter)
{
    const auto gate = [](QWidget* widget, const QString& reason) {
        HardwareTransmitGate::apply(widget, reason.isEmpty(), reason);
    };
    const QString noRadio = noRadioReason();
    const bool full = m_listSlots.size() >= kTransverterCount;
    gate(m_add, !noRadio.isEmpty() ? noRadio
                : full ? tr("All %1 transverters are used. Remove one first.").arg(kTransverterCount)
                       : QString());
    gate(m_tunePower, !noRadio.isEmpty() ? noRadio : m_transmitNotOffered);
    {
        const QSignalBlocker blocker(m_tunePower);
        m_tunePower->setChecked(m_table->tunePowerFromTransverter());
    }
    // Removing one clears its pins and drive, which stay put on the air.
    const QString onAir = m_model->isCoreOnAir() ? RadioModel::onAirReason() : QString();
    const QString none = m_slot < 0 ? tr("Add a transverter first.") : QString();
    gate(m_remove, !none.isEmpty() ? none
                   : !m_transmitNotOffered.isEmpty() ? m_transmitNotOffered : onAir);
    gate(m_editor, none);
    if (!none.isEmpty()) {
        return;
    }

    const QString receiveOnly = transverter.txThrough == TransmitThrough::ReceiveOnly
        ? tr("%1 is receive only.").arg(transverter.name) : QString();
    const PaProfileManager* const profiles = m_model->paProfileManager();
    const QString noProfile = profiles != nullptr && profiles->activeProfile() != nullptr
        ? QString() : tr("Connect to the radio to change its drive.");
    // The range and LO say where it transmits.
    for (QWidget* const widget :
         {static_cast<QWidget*>(m_begin), static_cast<QWidget*>(m_end),
          static_cast<QWidget*>(m_lo), static_cast<QWidget*>(m_loError)}) {
        gate(widget, m_transmitNotOffered);
    }
    for (QRadioButton* button : m_through) {
        gate(button, m_transmitNotOffered);
    }
    const QString power = !receiveOnly.isEmpty() ? receiveOnly : m_transmitNotOffered;
    for (QWidget* widget : std::as_const(m_powerWidgets)) {
        gate(widget, power);
    }
    for (QWidget* widget : std::as_const(m_driveWidgets)) {
        gate(widget, !power.isEmpty() ? power
                     : !noProfile.isEmpty() ? noProfile : driveLockReason());
    }
    const BoardCapabilities& caps = m_model->boardCapabilities();
    gate(m_pinsGroup, caps.ocOutputCount > 0 || caps.hasIoBoardHl2
                          ? QString() : tr("This radio has no band output pins."));
    gate(m_txPinsLabel, !power.isEmpty() ? power : onAir);
    for (QCheckBox* box : m_txPins) {
        gate(box, !power.isEmpty() ? power : onAir);
    }
}

} // namespace NereusSDR
