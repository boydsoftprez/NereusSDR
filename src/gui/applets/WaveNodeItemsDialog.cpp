// =================================================================
// src/gui/applets/WaveNodeItemsDialog.cpp  (NereusSDR)
// =================================================================
// WD5Y overlay: the WaveNode items window. See WaveNodeItemsDialog.h.
//
// Modification history (NereusSDR):
//   2026-12-16 - WD5Y overlay: created. Items are added from a small catalog
//                 of face items and bound to the Zjjg (WaveNode) MMIO values
//                 by the WaveNodeReadoutItem / WaveNodeRoundMeterItem
//                 conventions (fwdpwrN, refpwrN, swrN) or a %Zjjg.name% text
//                 token; any item on the face can be deleted. J.J. Boyd
//                 (KG4VCF), AI-assisted via DeepSeek.
// =================================================================
#include "WaveNodeItemsDialog.h"
#include "WaveNodeApplet.h"

#include "core/AppSettings.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerControlCatalog.h"
#include "gui/meters/MeterItem.h"

#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <memory>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUuid>
#include <QVBoxLayout>

namespace NereusSDR {
namespace {

// The values a WaveNode face normally reads from the Zjjg data source. When
// the helper is running its full variable list is shown as well; this table
// gives every known value a readable description even before it arrives.
struct KnownVariable {
    const char* name;
    const char* description;
};

const KnownVariable kKnownVariables[] = {
    {"fwdpwr1", "Forward power, sensor 1 (W)"},
    {"fwdpwr2", "Forward power, sensor 2 (W)"},
    {"fwdpwr3", "Forward power, sensor 3 (W)"},
    {"fwdpwr4", "Forward power, sensor 4 (W)"},
    {"refpwr1", "Reflected power, sensor 1 (W)"},
    {"refpwr2", "Reflected power, sensor 2 (W)"},
    {"refpwr3", "Reflected power, sensor 3 (W)"},
    {"refpwr4", "Reflected power, sensor 4 (W)"},
    {"swr1", "Standing wave ratio, sensor 1"},
    {"swr2", "Standing wave ratio, sensor 2"},
    {"swr3", "Standing wave ratio, sensor 3"},
    {"swr4", "Standing wave ratio, sensor 4"},
    {"fwdpwravg1", "Forward power average, sensor 1 (W)"},
    {"fwdpwravg2", "Forward power average, sensor 2 (W)"},
    {"fwdpwravg3", "Forward power average, sensor 3 (W)"},
    {"fwdpwravg4", "Forward power average, sensor 4 (W)"},
    {"refpwravg1", "Reflected power average, sensor 1 (W)"},
    {"refpwravg2", "Reflected power average, sensor 2 (W)"},
    {"refpwravg3", "Reflected power average, sensor 3 (W)"},
    {"refpwravg4", "Reflected power average, sensor 4 (W)"},
    {"tempC1", "Temperature, sensor 1 (C)"},
    {"tempC2", "Temperature, sensor 2 (C)"},
    {"tempF1", "Temperature, sensor 1 (F)"},
    {"tempF2", "Temperature, sensor 2 (F)"},
    {"dcvolts", "DC supply volts"},
    {"dcamps", "DC supply amps"},
    {"band", "Antenna band code"},
    {"swrstate", "SWR state text (for example SWR TRIPPED)"},
    {"swrprotectstate", "SWR protect relay state text"},
    {"swrprotect", "SWR protect relay (0/1)"},
    {"swrtrip", "SWR trip flag (0/1)"},
    {"swrlimit", "SWR limit"},
};

const char* const kDialogStyle =
    "QDialog { background: #0f0f1a; color: #c8d8e8; }"
    "QLabel { color: #c8d8e8; }"
    "QLabel#waveNodeItemsHint { color: #8fb0c8; }"
    "QLabel#waveNodeItemsBinding { color: #7fd8a8; }"
    "QListWidget, QTreeWidget {"
    "  background: #0a0a18; color: #c8d8e8;"
    "  border: 1px solid #203040;"
    "  alternate-background-color: #111122;"
    "}"
    "QComboBox { background: #0a0a18; color: #c8d8e8; border: 1px solid #203040; padding: 2px 6px; }"
    "QPushButton {"
    "  background: #1a2a3a; color: #c8d8e8;"
    "  border: 1px solid #205070; border-radius: 3px;"
    "  padding: 3px 10px; min-height: 20px;"
    "}"
    "QPushButton:hover { background: #203040; }"
    "QPushButton:pressed { background: #00b4d8; color: #0f0f1a; }"
    "QPushButton:disabled { color: #607080; border-color: #203040; }";

MmioEndpoint* waveNodeEndpoint()
{
    return ExternalVariableEngine::instance()
        .endpointByFourChar(QStringLiteral("Zjjg"));
}

QString liveValue(const QString& variable)
{
    MmioEndpoint* endpoint = waveNodeEndpoint();
    if (!endpoint || variable.isEmpty()) { return QString(); }
    const QVariant value = endpoint->valueForName(variable);
    if (!value.isValid()) { return QString(); }
    const QString text = value.toString();
    return text.isEmpty() ? QString() : text;
}

// The sensor (1..4) a power/SWR value belongs to, or 1 when the value is not
// a per-sensor power/SWR reading.
int sensorForVariable(const QString& variable, bool* matched = nullptr)
{
    static const QRegularExpression pattern(
        QStringLiteral("^(?:fwdpwr|refpwr|swr|fwdpwravg|refpwravg)([1-4])$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(variable);
    if (match.hasMatch()) {
        if (matched) { *matched = true; }
        return match.captured(1).toInt();
    }
    if (matched) { *matched = false; }
    return 1;
}

// Text overlay text lives in legacyRecord fields 20 and 21 (base64).
void setTextOverlayText(ContentEntry& entry, const QString& text)
{
    QStringList parts = entry.config.value(QStringLiteral("legacyRecord"))
                            .toString().split(QLatin1Char('|'));
    if (parts.size() < 22 || parts.at(0) != QLatin1String("TEXTOVERLAY")) { return; }
    const QString encoded = QString::fromLatin1(text.toUtf8().toBase64());
    parts[20] = encoded;
    parts[21] = encoded;
    entry.config[QStringLiteral("legacyRecord")] = parts.join(QLatin1Char('|'));
    QJsonObject overrides = entry.config.value(QStringLiteral("overrides")).toObject();
    overrides.remove(QStringLiteral("20"));
    overrides.remove(QStringLiteral("21"));
    if (overrides.isEmpty()) { entry.config.remove(QStringLiteral("overrides")); }
    else { entry.config[QStringLiteral("overrides")] = overrides; }
}

QString textOverlayText(const ContentEntry& entry)
{
    const QStringList parts = entry.config.value(QStringLiteral("legacyRecord"))
                                  .toString().split(QLatin1Char('|'));
    if (parts.size() < 22 || parts.at(0) != QLatin1String("TEXTOVERLAY")) { return QString(); }
    return QString::fromUtf8(QByteArray::fromBase64(parts.at(20).toLatin1()));
}

bool textOverlayHasBox(const ContentEntry& entry)
{
    const QStringList parts = entry.config.value(QStringLiteral("legacyRecord"))
                                  .toString().split(QLatin1Char('|'));
    return parts.size() >= 22 && parts.at(0) == QLatin1String("TEXTOVERLAY")
        && parts.at(11).toInt() != 0;
}

// Set a text overlay label against a filled box (text box) or as plain text.
void setTextOverlayBox(ContentEntry& entry, bool box, const QColor& boxColour)
{
    QStringList parts = entry.config.value(QStringLiteral("legacyRecord"))
                            .toString().split(QLatin1Char('|'));
    if (parts.size() < 22 || parts.at(0) != QLatin1String("TEXTOVERLAY")) { return; }
    parts[11] = box ? QStringLiteral("1") : QStringLiteral("0");
    if (box) {
        parts[9] = boxColour.name(QColor::HexArgb);
        parts[10] = parts.at(9);
    }
    entry.config[QStringLiteral("legacyRecord")] = parts.join(QLatin1Char('|'));
    QJsonObject overrides = entry.config.value(QStringLiteral("overrides")).toObject();
    overrides.remove(QStringLiteral("9"));
    overrides.remove(QStringLiteral("10"));
    overrides.remove(QStringLiteral("11"));
    if (overrides.isEmpty()) { entry.config.remove(QStringLiteral("overrides")); }
    else { entry.config[QStringLiteral("overrides")] = overrides; }
}

QString overlayDisplayName(const ContentEntry& entry)
{
    if (entry.name == QLatin1String("Overlay 14,60")) { return QStringLiteral("Amp-In caption"); }
    if (entry.name == QLatin1String("Overlay 68,60")) { return QStringLiteral("Amp-Out caption"); }
    if (entry.name == QLatin1String("Readout Left")) { return QStringLiteral("Numeric Left"); }
    if (entry.name == QLatin1String("Readout Right")) { return QStringLiteral("Numeric Right"); }
    if (entry.name == QLatin1String("RF Left")) { return QStringLiteral("Meter Left"); }
    if (entry.name == QLatin1String("RF Right")) { return QStringLiteral("Meter Right"); }
    if (!entry.name.isEmpty() && !entry.name.startsWith(QLatin1Char('{'))) { return entry.name; }
    return entry.typeId;
}

QString typeDisplayName(const ContentEntry& entry)
{
    const QString& typeId = entry.typeId;
    if (typeId == QLatin1String("TEXTOVERLAY")) {
        return textOverlayHasBox(entry) ? QStringLiteral("text box") : QStringLiteral("text");
    }
    if (typeId == QLatin1String("TEXT")) { return QStringLiteral("text readout"); }
    if (typeId == QLatin1String("WAVENODEREADOUT")) { return QStringLiteral("reading"); }
    if (typeId == QLatin1String("WAVENODEROUND")) { return QStringLiteral("round meter"); }
    if (typeId == QLatin1String("meter.crossNeedle")) { return QStringLiteral("cross-needle meter"); }
    if (typeId == QLatin1String("meter.customBar")) { return QStringLiteral("bar meter"); }
    if (typeId == QLatin1String("OTHERBTNS")) { return QStringLiteral("button"); }
    if (typeId == QLatin1String("SPACER")) { return QStringLiteral("spacer"); }
    if (typeId == QLatin1String("SOLID")) { return QStringLiteral("background panel"); }
    return typeId;
}

} // namespace

WaveNodeItemsDialog::WaveNodeItemsDialog(WaveNodeApplet* applet, QWidget* parent)
    : QDialog(parent)
    , m_applet(applet)
{
    setWindowTitle(QStringLiteral("WaveNode items"));
    setMinimumSize(900, 600);
    resize(980, 680);
    setStyleSheet(QLatin1String(kDialogStyle));

    m_catalogItems = {
        {Kind::TextRow, QStringLiteral("Text"),
         QStringLiteral("One line of plain text (no box). With a data value selected it becomes a live reading "
                        "of that value, for example %Zjjg.fwdpwr1%. Select an item under \"Items on this face\" "
                        "and use Edit text / box… (or double-click it) to change the words, size, colour and box.")},
        {Kind::TextBox, QStringLiteral("Text box"),
         QStringLiteral("Text inside a filled background box. With a data value selected it becomes a live reading "
                        "of that value. Select it and use Edit text / box… (or double-click it) to edit the text, "
                        "font size, text colour, box colour and whether the box is shown.")},
        {Kind::Reading, QStringLiteral("Reading (FWD / SWR / REF)"),
         QStringLiteral("Numeric block showing forward power, SWR and reflected power for one sensor (1-4). "
                        "The sensor comes from the selected data value; with none selected it is sensor 1.")},
        {Kind::RoundMeter, QStringLiteral("Round meter (SWR / power)"),
         QStringLiteral("Round SWR and power dial for one sensor (1-4). The sensor comes from the selected "
                        "data value; with none selected it is sensor 1.")},
        {Kind::Button, QStringLiteral("Button"),
         QStringLiteral("One control button. Choose the control in the list below.")},
        {Kind::Spacer, QStringLiteral("Spacer"),
         QStringLiteral("Empty space that keeps other items apart.")},
        {Kind::Background, QStringLiteral("Background panel"),
         QStringLiteral("Solid colour panel placed behind the other items.")},
    };

    buildUi(m_catalogItems);
    populateButtons();
    populateMmio();
    refreshCurrent();
    updateDetails();
}

void WaveNodeItemsDialog::buildUi(const QVector<CatalogItem>& catalog)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* intro = new QLabel(
        QStringLiteral("Add an item to the WaveNode face from the item list, optionally bound to a WaveNode "
                       "(Zjjg) data value. Select an item under \"Items on this face\" to edit its text or "
                       "box, or delete it."),
        this);
    intro->setObjectName(QStringLiteral("waveNodeItemsHint"));
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(12);
    root->addLayout(columns, 1);

    // --- Left: the item catalog to add ------------------------------------
    auto* left = new QVBoxLayout;
    left->setSpacing(6);
    auto* addTitle = new QLabel(QStringLiteral("Item to add"), this);
    QFont bold = addTitle->font();
    bold.setBold(true);
    addTitle->setFont(bold);
    left->addWidget(addTitle);

    m_catalog = new QListWidget(this);
    m_catalog->setObjectName(QStringLiteral("waveNodeItemsCatalog"));
    for (int i = 0; i < catalog.size(); ++i) {
        auto* row = new QListWidgetItem(catalog.at(i).title, m_catalog);
        row->setData(Qt::UserRole, static_cast<int>(catalog.at(i).kind));
    }
    left->addWidget(m_catalog, 1);

    m_buttonChoice = new QComboBox(this);
    m_buttonChoice->setObjectName(QStringLiteral("waveNodeItemsButtonChoice"));
    left->addWidget(m_buttonChoice);

    m_itemNote = new QLabel(this);
    m_itemNote->setWordWrap(true);
    m_itemNote->setMinimumHeight(48);
    left->addWidget(m_itemNote);

    m_bindingNote = new QLabel(this);
    m_bindingNote->setObjectName(QStringLiteral("waveNodeItemsBinding"));
    m_bindingNote->setWordWrap(true);
    m_bindingNote->setMinimumHeight(36);
    left->addWidget(m_bindingNote);

    m_addButton = new QPushButton(QStringLiteral("Add item"), this);
    m_addButton->setObjectName(QStringLiteral("waveNodeItemsAdd"));
    left->addWidget(m_addButton);

    columns->addLayout(left, 2);

    // --- Right: the WaveNode (Zjjg) MMIO values ---------------------------
    auto* right = new QVBoxLayout;
    right->setSpacing(6);
    auto* mmioTitle = new QLabel(QStringLiteral("WaveNode values (MMIO data source Zjjg)"), this);
    mmioTitle->setFont(bold);
    right->addWidget(mmioTitle);

    m_mmioStatus = new QLabel(this);
    m_mmioStatus->setObjectName(QStringLiteral("waveNodeItemsHint"));
    m_mmioStatus->setWordWrap(true);
    right->addWidget(m_mmioStatus);

    m_mmio = new QTreeWidget(this);
    m_mmio->setObjectName(QStringLiteral("waveNodeItemsMmio"));
    m_mmio->setColumnCount(3);
    m_mmio->setHeaderLabels({QStringLiteral("Value"), QStringLiteral("Reading"), QStringLiteral("Meaning")});
    m_mmio->setRootIsDecorated(false);
    m_mmio->setAlternatingRowColors(true);
    m_mmio->setSelectionMode(QAbstractItemView::SingleSelection);
    right->addWidget(m_mmio, 1);
    columns->addLayout(right, 3);

    // --- Bottom: the items already on the face ----------------------------
    auto* currentTitle = new QLabel(QStringLiteral("Items on this face"), this);
    currentTitle->setFont(bold);
    root->addWidget(currentTitle);

    m_current = new QListWidget(this);
    m_current->setObjectName(QStringLiteral("waveNodeItemsCurrent"));
    m_current->setMaximumHeight(150);
    root->addWidget(m_current);

    auto* buttons = new QHBoxLayout;
    m_editButton = new QPushButton(QStringLiteral("Edit text / box…"), this);
    m_editButton->setObjectName(QStringLiteral("waveNodeItemsEdit"));
    m_editButton->setToolTip(QStringLiteral("Edit the selected text, text box or background panel."));
    m_editButton->setEnabled(false);
    buttons->addWidget(m_editButton);
    m_deleteButton = new QPushButton(QStringLiteral("Delete selected item"), this);
    m_deleteButton->setObjectName(QStringLiteral("waveNodeItemsDelete"));
    buttons->addWidget(m_deleteButton);
    buttons->addStretch();
    m_closeButton = new QPushButton(QStringLiteral("Close"), this);
    m_closeButton->setDefault(true);
    buttons->addWidget(m_closeButton);
    root->addLayout(buttons);

    connect(m_catalog, &QListWidget::currentRowChanged, this, [this](int) { updateDetails(); });
    connect(m_mmio, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem*, QTreeWidgetItem*) { updateDetails(); });
    connect(m_buttonChoice, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { updateDetails(); });
    const auto updateCurrentButtons = [this]() {
        const QListWidgetItem* row = m_current ? m_current->currentItem() : nullptr;
        const QString typeId = row ? row->data(Qt::UserRole + 2).toString() : QString();
        const bool editable = row && (typeId == QLatin1String("TEXTOVERLAY")
                                      || typeId == QLatin1String("TEXT")
                                      || typeId == QLatin1String("SOLID"));
        if (m_editButton) { m_editButton->setEnabled(editable); }
        if (m_deleteButton) { m_deleteButton->setEnabled(row != nullptr); }
    };
    connect(m_current, &QListWidget::currentRowChanged, this, [updateCurrentButtons](int) { updateCurrentButtons(); });
    connect(m_current, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { onEdit(); });
    connect(m_addButton, &QPushButton::clicked, this, [this] { onAdd(); });
    connect(m_editButton, &QPushButton::clicked, this, [this] { onEdit(); });
    connect(m_deleteButton, &QPushButton::clicked, this, [this] { onDelete(); });
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);

    if (m_catalog->count() > 0) { m_catalog->setCurrentRow(0); }
}

void WaveNodeItemsDialog::populateButtons()
{
    m_buttonChoice->clear();
    for (const ContainerControlDescriptor& control : supportedContainerControls()) {
        m_buttonChoice->addItem(control.title, control.creationId);
    }
}

void WaveNodeItemsDialog::populateMmio()
{
    m_mmio->clear();
    MmioEndpoint* endpoint = waveNodeEndpoint();
    m_guid = endpoint ? endpoint->guid().toString(QUuid::WithoutBraces) : QString();
    if (m_guid.isEmpty()) {
        // The helper may not be running yet; its endpoint record still holds
        // the GUID the WaveNode face binds to.
        const QString stored = AppSettings::instance()
                                   .value(QStringLiteral("Helpers/WaveNodeEndpointGuid"))
                                   .toString();
        if (!QUuid(stored).isNull()) {
            m_guid = QUuid(stored).toString(QUuid::WithoutBraces);
        }
    }

    const QStringList live = endpoint ? endpoint->variableNames() : QStringList();
    QSet<QString> liveSet;
    for (const QString& name : live) { liveSet.insert(name); }

    QSet<QString> known;
    const auto addRow = [this, endpoint](const QString& name, const QString& description, bool reported) {
        auto* row = new QTreeWidgetItem(m_mmio);
        row->setText(0, name);
        row->setText(1, endpoint ? endpoint->valueForName(name).toString() : QString());
        row->setText(2, description.isEmpty()
                            ? (reported ? QStringLiteral("Reported by the WaveNode helper")
                                        : QString())
                            : description);
        row->setData(0, Qt::UserRole, name);
        row->setToolTip(0, name);
        if (!reported) {
            // A known value the helper has not reported yet: grey it a little
            // so the live rows stand out.
            row->setForeground(0, QColor(0x8f, 0xa8, 0xc0));
        }
    };

    for (const KnownVariable& variable : kKnownVariables) {
        const QString name = QString::fromLatin1(variable.name);
        known.insert(name);
        addRow(name, QString::fromLatin1(variable.description), liveSet.contains(name));
    }

    QStringList extra;
    for (const QString& name : live) {
        if (!known.contains(name)) { extra.append(name); }
    }
    extra.sort(Qt::CaseInsensitive);
    for (const QString& name : extra) { addRow(name, QString(), true); }

    // Sort the known rows so the live ones are visible (they carry a reading).
    m_mmio->resizeColumnToContents(0);
    m_mmio->resizeColumnToContents(1);

    if (endpoint) {
        m_mmioStatus->setText(QStringLiteral("Live values from the Zjjg data source (%1 values). Select one to bind the item you add.")
                                  .arg(live.size()));
    } else if (!m_guid.isEmpty()) {
        m_mmioStatus->setText(QStringLiteral("The WaveNode helper is not reporting yet: the known values are listed. "
                                             "Readings appear when it starts."));
    } else {
        m_mmioStatus->setText(QStringLiteral("No WaveNode data source (Zjjg) is configured yet: items are added "
                                             "without a live reading until the helper is enabled."));
    }
}

QString WaveNodeItemsDialog::selectedVariable() const
{
    if (!m_mmio) { return QString(); }
    const QTreeWidgetItem* row = m_mmio->currentItem();
    if (!row) { return QString(); }
    return row->data(0, Qt::UserRole).toString();
}

void WaveNodeItemsDialog::updateDetails()
{
    if (!m_catalog) { return; }
    const QListWidgetItem* row = m_catalog->currentItem();
    const bool valid = row != nullptr;
    Kind kind = Kind::TextRow;
    if (valid) {
        kind = static_cast<Kind>(row->data(Qt::UserRole).toInt());
        for (const CatalogItem& item : m_catalogItems) {
            if (item.kind == kind) {
                m_itemNote->setText(item.description);
                break;
            }
        }
    } else {
        m_itemNote->clear();
    }

    m_buttonChoice->setVisible(valid && kind == Kind::Button);
    m_addButton->setEnabled(valid);

    const QString variable = selectedVariable();
    QString note;
    if (!valid) {
        note.clear();
    } else if (kind == Kind::TextRow || kind == Kind::TextBox) {
        if (variable.isEmpty()) {
            note = kind == Kind::TextBox
                ? QStringLiteral("No data value selected: adds a plain text box.")
                : QStringLiteral("No data value selected: adds a plain text label.");
        } else {
            const QString value = liveValue(variable);
            note = QStringLiteral("Will show %1%2.")
                       .arg(QStringLiteral("%Zjjg.") + variable + QLatin1Char('%'),
                            value.isEmpty() ? QStringLiteral(" (no reading yet)")
                                            : QStringLiteral(" (reading: ") + value + QLatin1Char(')'));
        }
    } else if (kind == Kind::Reading || kind == Kind::RoundMeter) {
        bool matched = false;
        const int sensor = sensorForVariable(variable, &matched);
        if (matched) {
            note = QStringLiteral("Sensor %1: reads fwdpwr%1, swr%1 and refpwr%1.").arg(sensor);
        } else if (variable.isEmpty()) {
            note = QStringLiteral("No data value selected: sensor 1 (fwdpwr1, swr1, refpwr1).");
        } else {
            note = QStringLiteral("%1 is not a power or SWR value: using sensor 1 (fwdpwr1, swr1, refpwr1).").arg(variable);
        }
    } else if (kind == Kind::Button) {
        note = QStringLiteral("Adds the control chosen above as a face button.");
    } else {
        note = QStringLiteral("No data reading: this item is layout only.");
    }
    m_bindingNote->setText(note);
}

void WaveNodeItemsDialog::refreshCurrent(const QString& selectId)
{
    if (!m_current || !m_applet) { return; }
    m_current->clear();
    const QVector<ContentEntry> entries = m_applet->faceEntries();
    for (const ContentEntry& entry : entries) {
        QString label = overlayDisplayName(entry) + QStringLiteral("  —  ") + typeDisplayName(entry);
        QStringList details;
        if (!entry.visible) { details << QStringLiteral("hidden"); }
        const QString variable = entry.context.value(QStringLiteral("mmioVariable")).toString();
        if (!variable.isEmpty()) {
            details << variable;
        } else if (entry.typeId == QLatin1String("TEXTOVERLAY")) {
            const QString text = textOverlayText(entry);
            if (!text.isEmpty()) {
                details << (text.size() > 32 ? text.left(31) + QChar(0x2026) : text);
            }
        }
        if (!details.isEmpty()) { label += QStringLiteral("  [") + details.join(QStringLiteral(", ")) + QLatin1Char(']'); }
        auto* row = new QListWidgetItem(label, m_current);
        row->setData(Qt::UserRole, entry.id);
        row->setData(Qt::UserRole + 1, entry.name);
        row->setData(Qt::UserRole + 2, entry.typeId);
        if (entry.id == selectId) { m_current->setCurrentItem(row); }
    }
    if (m_current->currentItem() == nullptr && m_current->count() > 0) {
        m_current->setCurrentRow(0);
    }
    const auto updateButtons = [this]() {
        const QListWidgetItem* row = m_current ? m_current->currentItem() : nullptr;
        const QString typeId = row ? row->data(Qt::UserRole + 2).toString() : QString();
        const bool editable = row && (typeId == QLatin1String("TEXTOVERLAY")
                                      || typeId == QLatin1String("TEXT")
                                      || typeId == QLatin1String("SOLID"));
        if (m_editButton) { m_editButton->setEnabled(editable); }
        if (m_deleteButton) { m_deleteButton->setEnabled(row != nullptr); }
    };
    updateButtons();
}

void WaveNodeItemsDialog::onEdit()
{
    if (!m_applet || !m_current) { return; }
    const QListWidgetItem* row = m_current->currentItem();
    if (!row) { return; }
    const QString id = row->data(Qt::UserRole).toString();
    const QString typeId = row->data(Qt::UserRole + 2).toString();
    if (typeId != QLatin1String("TEXTOVERLAY") && typeId != QLatin1String("TEXT")
        && typeId != QLatin1String("SOLID")) {
        QMessageBox::information(this, QStringLiteral("WaveNode items"),
                                 QStringLiteral("Select a text, text box or background panel item to edit."));
        return;
    }
    if (m_applet->editFaceEntryText(id, this)) {
        refreshCurrent(id);
    }
}

void WaveNodeItemsDialog::onAdd()
{
    if (!m_applet || !m_catalog) { return; }
    const QListWidgetItem* row = m_catalog->currentItem();
    if (!row) { return; }
    const Kind kind = static_cast<Kind>(row->data(Qt::UserRole).toInt());
    const QString variable = selectedVariable();

    QString error;
    ContentEntry entry = buildEntry(kind, variable, &error);
    if (entry.typeId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("WaveNode items"),
                                 error.isEmpty() ? QStringLiteral("Could not create this item.") : error);
        return;
    }
    const QString id = entry.id;
    if (!m_applet->addFaceEntry(entry)) {
        QMessageBox::information(this, QStringLiteral("WaveNode items"),
                                 QStringLiteral("Could not add this item to the WaveNode face."));
        return;
    }
    refreshCurrent(id);
}

void WaveNodeItemsDialog::onDelete()
{
    if (!m_applet || !m_current) { return; }
    QListWidgetItem* row = m_current->currentItem();
    if (!row) { return; }
    const QString id = row->data(Qt::UserRole).toString();
    const QString name = row->data(Qt::UserRole + 1).toString();
    const QString shown = name.isEmpty() ? row->text() : name;
    const auto answer = QMessageBox::question(
        this, QStringLiteral("WaveNode items"),
        QStringLiteral("Delete \"%1\" from the WaveNode face?").arg(shown),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) { return; }
    if (m_applet->removeFaceEntry(id)) {
        refreshCurrent();
    }
}

ContentEntry WaveNodeItemsDialog::buildEntry(Kind kind, const QString& variable, QString* error) const
{
    ContainerContentRegistry registry;
    ContentEntry entry;
    QString typeId;
    QRectF rect;
    bool background = false;

    // The offset cascades new items a little so several added in a row do
    // not sit exactly on top of each other.
    const int count = m_applet ? m_applet->faceEntries().size() : 0;
    const double dx = 0.015 * (count % 6);
    const double dy = 0.022 * (count % 5);

    switch (kind) {
    case Kind::TextRow:
        typeId = QStringLiteral("TEXTOVERLAY");
        rect = QRectF(0.355 + dx, 0.300 + dy, 0.280, 0.100);
        break;
    case Kind::TextBox:
        typeId = QStringLiteral("TEXTOVERLAY");
        rect = QRectF(0.355 + dx, 0.300 + dy, 0.300, 0.125);
        break;
    case Kind::Reading:
        typeId = QStringLiteral("WAVENODEREADOUT");
        rect = QRectF(0.355 + dx, 0.430 + dy, 0.250, 0.125);
        break;
    case Kind::RoundMeter:
        typeId = QStringLiteral("WAVENODEROUND");
        rect = QRectF(0.355 + dx, 0.300 + dy, 0.260, 0.260);
        break;
    case Kind::Button: {
        const QVector<ContainerControlDescriptor> controls = supportedContainerControls();
        const int index = m_buttonChoice ? m_buttonChoice->currentIndex() : 0;
        if (index < 0 || index >= controls.size()) {
            if (error) { *error = QStringLiteral("Choose a button control."); }
            return {};
        }
        typeId = controls.at(index).creationId;
        rect = QRectF(0.355 + dx, 0.200 + dy, 0.115, 0.095);
        break;
    }
    case Kind::Spacer:
        typeId = QStringLiteral("SPACER");
        rect = QRectF(0.355 + dx, 0.300 + dy, 0.050, 0.100);
        break;
    case Kind::Background:
        typeId = QStringLiteral("SOLID");
        rect = QRectF(0.320 + dx, 0.240 + dy, 0.360, 0.320);
        background = true;
        break;
    }

    entry = registry.makeEntry(typeId);
    if (entry.typeId.isEmpty()) {
        if (error) { *error = QStringLiteral("This item type is not available."); }
        return {};
    }

    int topOrder = 0;
    if (m_applet) {
        for (const ContentEntry& existing : m_applet->faceEntries()) {
            topOrder = qMax(topOrder, existing.paintOrder);
        }
    }
    const int wantedOrder = background ? 1 : topOrder + 1;

    // Let the registry build the item's default record, then place it.
    {
        std::unique_ptr<MeterItem> item(
            registry.createMeterItem(entry, nullptr, ContentRenderMode::Preview));
        if (item) {
            item->setRect(rect.x(), rect.y(), rect.width(), rect.height());
            item->setZOrder(wantedOrder);
            entry.config[QStringLiteral("legacyRecord")] = item->serialize();
            entry.canvasRect = QRectF(item->x(), item->y(), item->itemWidth(), item->itemHeight());
            entry.paintOrder = item->zOrder();
        } else {
            entry.canvasRect = rect;
            entry.paintOrder = wantedOrder;
        }
    }

    switch (kind) {
    case Kind::TextRow:
    case Kind::TextBox: {
        const QString token = variable.isEmpty()
            ? QStringLiteral("Text")
            : QStringLiteral("%Zjjg.%1%").arg(variable);
        const bool box = kind == Kind::TextBox;
        entry.name = variable.isEmpty()
            ? (box ? QStringLiteral("Text box") : QStringLiteral("Text"))
            : (box ? QStringLiteral("Text box ") : QStringLiteral("Text ")) + variable;
        setTextOverlayText(entry, token);
        setTextOverlayBox(entry, box, QColor(0x16, 0x28, 0x34));
        break;
    }
    case Kind::Reading:
    case Kind::RoundMeter: {
        bool matched = false;
        const int sensor = sensorForVariable(variable, &matched);
        const QString n = QString::number(sensor);
        entry.name = (kind == Kind::Reading ? QStringLiteral("Reading ") : QStringLiteral("Round meter ")) + n;
        // The readout and round meter read their sensor from the record
        // (field 7: 0 = sensor 1, 1 = sensor 2, ...) and their three values
        // from the MMIO context: forward, reflected, SWR.
        QStringList fields = entry.config.value(QStringLiteral("legacyRecord"))
                                 .toString().split(QLatin1Char('|'));
        if (fields.size() >= 8) {
            fields[7] = QString::number(sensor - 1);
            entry.config[QStringLiteral("legacyRecord")] = fields.join(QLatin1Char('|'));
        }
        if (!m_guid.isEmpty()) {
            entry.context[QStringLiteral("mmioGuid")] = m_guid;
            entry.context[QStringLiteral("mmioVariable")] = QStringLiteral("fwdpwr") + n;
            QJsonArray variables;
            variables.append(QJsonObject{{QStringLiteral("guid"), m_guid},
                                         {QStringLiteral("variable"), QStringLiteral("refpwr") + n}});
            variables.append(QJsonObject{{QStringLiteral("guid"), m_guid},
                                         {QStringLiteral("variable"), QStringLiteral("swr") + n}});
            entry.context[QStringLiteral("mmioVariables")] = variables;
        }
        break;
    }
    default:
        // Button, Spacer and Background have no reading binding. A button
        // keeps its control title; Spacer and Background get readable names.
        if (kind == Kind::Spacer) { entry.name = QStringLiteral("Spacer"); }
        else if (kind == Kind::Background) { entry.name = QStringLiteral("Background panel"); }
        break;
    }

    if (entry.id.isEmpty()) {
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    entry.visible = true;
    return entry;
}

} // namespace NereusSDR
