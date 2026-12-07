// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_rotor_setup_page.cpp  (NereusSDR)
// =================================================================
//
// Rotor control plan Task 7: CAT & Network > Rotor. In a remote window the
// page lists the Core's serial ports, shows the Core's setup and sends
// configureRotor and setRotorPresets to the Core; the Core's refusal shows
// on the page while it is open and as a notice otherwise; a Core too old
// for the rotor greys every control with the reason. In a local window the
// page sets up this process's own rotor and shows its refusals at once.
// No test opens a real serial port or turns a real rotor.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-10-08  J.J. Boyd / KG4VCF  Created (rotor control plan, Task 7).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Final review I3: the page has the ports
//                                    read only while it is on screen.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Re-review N4: the lister's ports are
//                                    shared, and a running scan is waited
//                                    out before they change.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Re-review N6: a remote page asks as
//                                    soon as the Core's rotor arrives.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue 836: a typed port path is saved
//                                    and kept; the box's list scrolls.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-06  J.J. Boyd / KG4VCF  Issue 836 review: typed text is saved
//                                    exactly, with no name filled in; a
//                                    typed port is a link to a /dev device
//                                    (Linux, macOS); Windows is scan-only.
//                                    The link's target is a real tty of
//                                    the test computer, not /dev/null.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Rotor other-programs plan Task 1: the
//                                    "Other programs" group drives the
//                                    window's PstRotator listener.
//                                    AI-assisted via Anthropic Claude Code
//                                    (Opus 5.5).
//   2026-12-05  J.J. Boyd / KG4VCF  Final review M8, M9: the rotor gets the
//                                    273 degree aim, a refused aim turns the
//                                    status the warning color, and a page
//                                    with no listener says why. AI-assisted
//                                    via Anthropic Claude Code (Opus 5.5).
//   2026-12-06  J.J. Boyd / KG4VCF  PR 846 review fixes: the page opens
//                                    ticked on an enabled listener; greyed
//                                    but listening says the window cannot
//                                    turn a rotor; a Core's later refusal
//                                    shows as a warning; a port in use
//                                    starts listening once it frees.
//                                    AI-assisted via Anthropic Claude Code
//                                    (Opus 5.5).
// =================================================================

#include <QtTest/QtTest>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QHostAddress>
#include <QUdpSocket>
#include <QSignalSpy>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleOptionComboBox>
#include <QTemporaryDir>
#include <QRegularExpression>

#include <memory>

#include "core/AppSettings.h"
#include "core/RotorConnection.h"
#include "core/StationRotorController.h"
#include "core/session/IStationLink.h"
#include "gui/SetupDialog.h"
#include "gui/setup/RotorSetupPage.h"
#include "models/PstRotatorListener.h"
#include "models/RadioModel.h"
#include "models/RotorModel.h"
#include "ExpiredAccessibleCells.h"
#include "OperatorWording.h"
#include "SerialTtyForTesting.h"

using namespace NereusSDR;
using RotorLink::RotorModel;

namespace {

const QString kUnknownPort = QStringLiteral("That serial port is not on the Core's computer.");

class RecordingRotorLink final : public IStationLink {
public:
    struct Configure {
        int driver;
        QString serialPort;
        int baud;
        QString host;
        int port;
        int hamlibModel;
        int axes;
        int endStop;
        int rangeDeg;
        double offsetDeg;
    };
    struct Target {
        double az;
        double el;
    };
    bool available{true};
    QList<Configure> configures;
    QList<Target> targets;
    QString refuseTarget;  // non-empty: aims are refused with this
    QStringList presets;
    int refreshes{0};
    quint32 nextId{100};

    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }
    bool stationLinkReady() const override { return true; }
    bool rotorControlAvailable() const override { return available; }
    CommandOutcome requestConfigureRotor(int driver, const QString& serialPort, int baud,
                                         const QString& host, int port, int hamlibModel,
                                         int axes, int endStop, int rangeDeg,
                                         double offsetDeg) override
    {
        if (!available) {
            return IStationLink::requestConfigureRotor(driver, serialPort, baud, host, port,
                                                       hamlibModel, axes, endStop, rangeDeg,
                                                       offsetDeg);
        }
        configures.append({driver, serialPort, baud, host, port, hamlibModel, axes, endStop,
                           rangeDeg, offsetDeg});
        return {true, {}, ++nextId};
    }
    CommandOutcome requestRotorTarget(double az, double el) override
    {
        if (!available) {
            return IStationLink::requestRotorTarget(az, el);
        }
        if (!refuseTarget.isEmpty()) {
            return {false, refuseTarget};
        }
        targets.append({az, el});
        return {true, {}, ++nextId};
    }
    CommandOutcome requestRotorPresets(const QString& text) override
    {
        if (!available) {
            return IStationLink::requestRotorPresets(text);
        }
        presets.append(text);
        return {true, {}, ++nextId};
    }
    CommandOutcome requestRefreshRotorPorts() override
    {
        ++refreshes;
        return {true, {}, ++nextId};
    }
};

#ifndef Q_OS_WIN
// A typed port the Core takes though its scan does not list it, on Linux
// and macOS: a link in `dir` to `tty`, a real serial-named character
// device under /dev (as a udev link's target is). Nothing opens it; the
// tests' transport is silent. Empty when the link cannot be made. On
// Windows the Core takes only the ports its scan lists.
QString typedPortThatQualifies(const QTemporaryDir& dir, const QString& tty,
                               const QString& number)
{
    const QString path = dir.filePath(QStringLiteral("ttyACM-EA4TX") + number);
    return QFile::link(tty, path) ? path : QString();
}
#endif

// A rotor byte stream that never opens: the rotor stays connecting.
class SilentTransport : public RotorTransport {
public:
    void open() override {}
    void close() override {}
    qint64 write(const QByteArray& bytes) override { return bytes.size(); }
    QByteArray readAll() override { return {}; }
};

// The Core's rotor as JJ's is set up: an ERC (GS-232B) on the Core's
// second port, south end stop, 450 degrees.
RotorModel::State coreRotor()
{
    RotorModel::State s;
    s.connectionPhase = TunerModel::ConnectionPhase::Connected;
    s.driver = RotorModel::Driver::Gs232b;
    s.label = QStringLiteral("Yaesu GS-232B on /dev/ttyCORE2");
    s.serialPort = QStringLiteral("/dev/ttyCORE2");
    s.baud = 9600;
    s.serialPorts = QStringLiteral("/dev/ttyCORE1\n/dev/ttyCORE2");
    s.endStop = RotorModel::EndStop::South;
    s.rangeDeg = 450;
    s.offsetDeg = 2.5;
    s.presets = QStringLiteral("Europe\t45\nJapan\t330");
    return s;
}

QStringList items(const QComboBox* combo)
{
    QStringList out;
    for (int i = 0; i < combo->count(); ++i) {
        out.append(combo->itemText(i));
    }
    return out;
}

void selectData(QComboBox* combo, const QVariant& value)
{
    combo->setCurrentIndex(combo->findData(value));
}

// Re-review N4: the host scan runs the lister on a pool thread. Before a
// test changes what the lister answers, or returns, it waits for a scan
// still running to finish (its hostScanned), so nothing is read while it
// is written or after it has gone.
bool waitForHostScan(StationRotorController* controller)
{
    QSignalSpy scanned(controller, &StationRotorController::hostScanned);
    if (!controller->hostScanRunning()) { return true; }
    return scanned.wait(5000);
}

// A UDP port on 127.0.0.1 that nothing holds right now (never 12000, so a
// GridTracker set up on this computer is left alone).
quint16 freeUdpPort()
{
    QUdpSocket probe;
    if (!probe.bind(QHostAddress(QHostAddress::LocalHost), 0,
                    QAbstractSocket::DontShareAddress)) {
        return 0;
    }
    return probe.localPort();
}

void verifyPlain(const RotorSetupPage& page)
{
    for (const QLabel* label : page.findChildren<QLabel*>()) {
        if (!label->text().isEmpty() && label->textFormat() == Qt::PlainText) {
            QVERIFY2(OperatorWording::isPlain(label->text()), qPrintable(label->text()));
            QVERIFY2(!label->text().contains(QChar(0x2014)), qPrintable(label->text()));
        }
    }
    for (const QWidget* w : page.findChildren<QWidget*>()) {
        if (!w->toolTip().isEmpty()) {
            QVERIFY2(OperatorWording::isPlain(w->toolTip()), qPrintable(w->toolTip()));
        }
    }
}

} // namespace

class TstRotorSetupPage : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }

    void remoteWindowListsTheCoresSerialPorts()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);

        // The Core's ports, not this computer's.
        QCOMPARE(items(page.serialPortComboForTesting()),
                 QStringList({QStringLiteral("/dev/ttyCORE1"), QStringLiteral("/dev/ttyCORE2")}));
        QCOMPARE(page.serialPortComboForTesting()->currentText(), QStringLiteral("/dev/ttyCORE2"));
        // The Core's setup.
        QCOMPARE(page.driverComboForTesting()->currentData().toInt(),
                 static_cast<int>(RotorModel::Driver::Gs232b));
        QCOMPARE(page.baudComboForTesting()->currentData().toInt(), 9600);
        QCOMPARE(page.endStopComboForTesting()->currentData().toInt(),
                 static_cast<int>(RotorModel::EndStop::South));
        QCOMPARE(page.rangeComboForTesting()->currentData().toInt(), 450);
        QCOMPARE(page.offsetSpinForTesting()->value(), 2.5);
        QCOMPARE(page.presetsTableForTesting()->rowCount(), 2);
        QCOMPARE(page.presetsTableForTesting()->item(1, 0)->text(), QStringLiteral("Japan"));
        QCOMPARE(page.presetsTableForTesting()->item(1, 1)->text(), QStringLiteral("330"));
        QVERIFY(page.statusTextForTesting().contains(QStringLiteral("connected")));

        // A port the Core gains shows; the operator's choice stays.
        RotorModel::State more = coreRotor();
        more.serialPorts = QStringLiteral("/dev/ttyCORE1\n/dev/ttyCORE2\n/dev/ttyCORE3");
        window.rotorModel()->setState(more);
        QCOMPARE(page.serialPortComboForTesting()->count(), 3);
        QCOMPARE(page.serialPortComboForTesting()->currentText(), QStringLiteral("/dev/ttyCORE2"));

        // Fields this driver does not use are greyed, not hidden.
        QVERIFY(!page.hostEditForTesting()->isEnabled());
        QVERIFY(!page.hostEditForTesting()->isHidden());
        QVERIFY(!page.hamlibComboForTesting()->isEnabled());
        QVERIFY(page.serialPortComboForTesting()->isEnabled());
        verifyPlain(page);
    }

    void remoteWindowAsksTheCoreForItsPortsWhileOpen()
    {
        // Final review I3: the Core reads its ports only while a view
        // needs them, so a remote page asks when it comes on screen (and
        // every 20 s while there).
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);
        QCOMPARE(link.refreshes, 0);
        page.show();
        QCOMPARE(link.refreshes, 1);
        page.hide();
        page.show();
        QCOMPARE(link.refreshes, 2);
        page.hide();
        // A Core that does not control a rotor is not asked.
        link.available = false;
        page.show();
        QCOMPARE(link.refreshes, 2);
        page.hide();
    }

    void remoteWindowAsksAsSoonAsTheCoresRotorArrives()
    {
        // Re-review N6: a page open before the Core's rotor capability
        // arrives asks the moment it does, not at the next 20 s tick.
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        link.available = false;
        window.attachStation(&link);
        window.reportStationLinkStateChanged();
        RotorSetupPage page(&window);
        page.show();
        QCOMPARE(link.refreshes, 0);
        link.available = true;
        window.reportStationLinkStateChanged();
        QCOMPARE(link.refreshes, 1);
        // Further link reports with the capability unchanged ask nothing.
        window.reportStationLinkStateChanged();
        QCOMPARE(link.refreshes, 1);
        // The link drops and comes back: asked again.
        link.available = false;
        window.reportStationLinkStateChanged();
        link.available = true;
        window.reportStationLinkStateChanged();
        QCOMPARE(link.refreshes, 2);
        // With no setup view open, the capability arriving asks nothing.
        page.hide();
        link.available = false;
        window.reportStationLinkStateChanged();
        link.available = true;
        window.reportStationLinkStateChanged();
        QCOMPARE(link.refreshes, 2);
    }

    void remoteSaveSendsConfigureRotor()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);

        page.serialPortComboForTesting()->setCurrentText(QStringLiteral("/dev/ttyCORE1"));
        selectData(page.baudComboForTesting(), 19200);
        selectData(page.axesComboForTesting(), static_cast<int>(RotorModel::Axes::AzimuthElevation));
        page.offsetSpinForTesting()->setValue(-4.0);
        page.saveButtonForTesting()->click();
        QCOMPARE(link.configures.size(), 1);
        const RecordingRotorLink::Configure& c = link.configures.constFirst();
        QCOMPARE(c.driver, 2);
        QCOMPARE(c.serialPort, QStringLiteral("/dev/ttyCORE1"));
        QCOMPARE(c.baud, 19200);
        QCOMPARE(c.axes, 1);
        QCOMPARE(c.endStop, 2);
        QCOMPARE(c.rangeDeg, 450);
        QCOMPARE(c.offsetDeg, -4.0);
        QCOMPARE(c.hamlibModel, 0);   // driver 4 only
        QCOMPARE(c.port, 4533);

        // The Core has not answered: its old setup does not overwrite the
        // operator's fields.
        window.rotorModel()->setState(coreRotor());
        QCOMPARE(page.serialPortComboForTesting()->currentText(), QStringLiteral("/dev/ttyCORE1"));
        // Accepted: the fields follow the Core again.
        window.reportStationCommandFinished(link.nextId, true, {});
        QCOMPARE(page.serialPortComboForTesting()->currentText(), QStringLiteral("/dev/ttyCORE2"));

        // rotctld started by the Core: the Hamlib model goes with it.
        selectData(page.driverComboForTesting(),
                   static_cast<int>(RotorModel::Driver::RotctldStarted));
        QVERIFY(page.hamlibComboForTesting()->isEnabled());
        QVERIFY(page.portSpinForTesting()->isEnabled());
        selectData(page.hamlibComboForTesting(), 404);   // ERC
        QCOMPARE(page.hamlibModelSpinForTesting()->value(), 404);
        page.saveButtonForTesting()->click();
        QCOMPARE(link.configures.size(), 2);
        QCOMPARE(link.configures.constLast().driver, 4);
        QCOMPARE(link.configures.constLast().hamlibModel, 404);
        // rotctld is not on the Core here: the page says so.
        bool said = false;
        for (const QLabel* label : page.findChildren<QLabel*>()) {
            said = said || label->text() == StationRotorController::rotctldMissingReason();
        }
        QVERIFY(said);

        // rotctld already running: host and port.
        selectData(page.driverComboForTesting(), static_cast<int>(RotorModel::Driver::Rotctld));
        QVERIFY(page.hostEditForTesting()->isEnabled());
        QVERIFY(!page.serialPortComboForTesting()->isEnabled());
        page.hostEditForTesting()->setText(QStringLiteral("192.0.2.7"));
        page.portSpinForTesting()->setValue(4600);
        page.saveButtonForTesting()->click();
        QCOMPARE(link.configures.constLast().driver, 3);
        QCOMPARE(link.configures.constLast().host, QStringLiteral("192.0.2.7"));
        QCOMPARE(link.configures.constLast().port, 4600);
        QCOMPARE(link.configures.constLast().serialPort, QString());
    }

    void remoteRefusalShowsOnThePageWhileOpen()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        QSignalSpy refused(&window, &RadioModel::accessoryRequestRefused);
        RotorSetupPage page(&window);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));

        page.saveButtonForTesting()->click();
        const quint32 id = link.nextId;
        // StationClient's order: the accessory refusal, then the result.
        window.reportStationAccessoryRefusal(QStringLiteral("rotor"), kUnknownPort, id);
        window.reportStationCommandFinished(id, false, kUnknownPort);
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.at(0).at(0).toString(), QStringLiteral("rotor"));
        QVERIFY(refused.at(0).at(2).toBool());   // shown on the page: no notice
        QCOMPARE(page.messageTextForTesting(), kUnknownPort);

        // Closed: the refusal is a notice (MainWindow toasts shownOnPage false).
        page.saveButtonForTesting()->click();
        QVERIFY(page.messageTextForTesting().isEmpty());
        page.hide();
        const quint32 second = link.nextId;
        window.reportStationAccessoryRefusal(QStringLiteral("rotor"), kUnknownPort, second);
        window.reportStationCommandFinished(second, false, kUnknownPort);
        QCOMPARE(refused.count(), 2);
        QVERIFY(!refused.at(1).at(2).toBool());
    }

    // With accessibility on, the Core's new ports, a baud rate the list
    // lacks, new presets and the preset buttons all change rows after the
    // macOS bridge may have deleted the cells; each list is reset first.
    void rowChangesSurviveExpiredAccessibleCells()
    {
        ExpiredAccessibleCells::ActiveScope accessibility;
        QVERIFY(QAccessible::isActive());
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);
        QComboBox* ports = page.serialPortComboForTesting();
        QComboBox* baud = page.baudComboForTesting();
        QTableWidget* table = page.presetsTableForTesting();

        QVERIFY(ExpiredAccessibleCells::expire(ports->view()) > 0);
        QVERIFY(ExpiredAccessibleCells::expire(baud->view()) > 0);
        QVERIFY(ExpiredAccessibleCells::expire(table) > 0);
        RotorModel::State more = coreRotor();
        more.serialPorts = QStringLiteral("/dev/ttyCORE1\n/dev/ttyCORE2\n/dev/ttyCORE3");
        more.baud = 14400;
        more.presets = QStringLiteral("Europe\t45\nJapan\t330\nVK\t240");
        window.rotorModel()->setState(more);
        QCOMPARE(items(ports), QStringList({QStringLiteral("/dev/ttyCORE1"),
                                            QStringLiteral("/dev/ttyCORE2"),
                                            QStringLiteral("/dev/ttyCORE3")}));
        QCOMPARE(ports->currentText(), QStringLiteral("/dev/ttyCORE2"));
        QCOMPARE(baud->currentData().toInt(), 14400);
        QCOMPARE(table->rowCount(), 3);
        QCOMPARE(table->item(2, 0)->text(), QStringLiteral("VK"));

        QVERIFY(ExpiredAccessibleCells::expire(table) > 0);
        page.addPresetButtonForTesting()->click();
        QCOMPARE(table->rowCount(), 4);
        QCOMPARE(table->currentRow(), 3);

        table->setCurrentCell(1, 0);
        QVERIFY(ExpiredAccessibleCells::expire(table) > 0);
        page.removePresetButtonForTesting()->click();
        QCOMPARE(table->rowCount(), 3);
        QCOMPARE(table->item(1, 0)->text(), QStringLiteral("VK"));
    }

    void remotePresetsGoToTheCore()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);
        QTableWidget* table = page.presetsTableForTesting();

        page.addPresetButtonForTesting()->click();
        QCOMPARE(table->rowCount(), 3);
        table->item(2, 0)->setText(QStringLiteral("Long\tpath"));
        table->item(2, 1)->setText(QStringLiteral("360"));
        page.savePresetsButtonForTesting()->click();
        QCOMPARE(link.presets,
                 QStringList({QStringLiteral("Europe\t45\nJapan\t330\nLong path\t0")}));

        // An empty or unreadable heading is refused here, never north.
        table->item(2, 1)->setText(QString());
        table->item(2, 0)->setText(QStringLiteral("Nowhere"));
        page.savePresetsButtonForTesting()->click();
        QCOMPARE(link.presets.size(), 1);
        QCOMPARE(page.messageTextForTesting(), StationRotorController::notANumberReason());
        table->item(2, 1)->setText(QStringLiteral("400"));
        page.savePresetsButtonForTesting()->click();
        QCOMPARE(link.presets.size(), 1);
        QCOMPARE(page.messageTextForTesting(), StationRotorController::outOfRangeReason());

        table->setCurrentCell(2, 0);
        page.removePresetButtonForTesting()->click();
        page.savePresetsButtonForTesting()->click();
        QCOMPARE(link.presets.size(), 2);
        QCOMPARE(link.presets.constLast(), QStringLiteral("Europe\t45\nJapan\t330"));
        QVERIFY(page.messageTextForTesting().isEmpty());
    }

    void coreTooOldGreysEverythingWithTheReason()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        link.available = false;
        window.attachStation(&link);
        RotorSetupPage page(&window);
        const QString reason = IStationLink::rotorUnavailableReason();
        QCOMPARE(page.availabilityTextForTesting(), reason);
        for (QGroupBox* box : page.findChildren<QGroupBox*>()) {
            QVERIFY2(!box->isEnabled(), qPrintable(box->title()));
            QVERIFY2(!box->isHidden(), qPrintable(box->title()));
            QCOMPARE(box->toolTip(), reason);
        }
        QVERIFY(!page.saveButtonForTesting()->isEnabled());
        QVERIFY(!page.saveButtonForTesting()->isHidden());
        page.saveButtonForTesting()->click();
        page.savePresetsButtonForTesting()->click();
        QVERIFY(link.configures.isEmpty());
        QVERIFY(link.presets.isEmpty());
        verifyPlain(page);
    }

    void otherProgramsGroupIsGreyedWhenTheWindowCannotTurnARotor()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        link.available = false;
        window.attachStation(&link);
        PstRotatorListener listener(&window, window.rotorModel());
        RotorSetupPage page(&window, &listener);
        QGroupBox* box = page.otherProgramsGroupForTesting();
        QVERIFY(box != nullptr);
        QVERIFY(!box->isEnabled());
        QVERIFY(!box->isHidden());
        QCOMPARE(box->toolTip(), IStationLink::rotorUnavailableReason());
    }

    void otherProgramsGroupDrivesTheListener()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        PstRotatorListener listener(&window, window.rotorModel());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        listener.setPort(port);
        RotorSetupPage page(&window, &listener);

        QGroupBox* box = page.otherProgramsGroupForTesting();
        QVERIFY(box != nullptr);
        QCOMPARE(box->title(), QStringLiteral("Other programs"));
        QVERIFY(box->isEnabled());
        QCheckBox* check = page.otherProgramsCheckForTesting();
        QSpinBox* spin = page.otherProgramsPortForTesting();
        QCOMPARE(check->text(), QStringLiteral("Let other programs on this computer turn the rotor"));
        QCOMPARE(spin->minimum(), 1024);
        QCOMPARE(spin->maximum(), 65535);
        QCOMPARE(spin->value(), int(port));

        // Off: the port is greyed, never hidden.
        QVERIFY(!check->isChecked());
        QVERIFY(!spin->isEnabled());
        QVERIFY(!spin->isHidden());
        QCOMPARE(page.otherProgramsStatusForTesting(), QStringLiteral("Off."));

        // Ticking it applies at once.
        check->setChecked(true);
        QVERIFY(listener.enabled());
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        QVERIFY(spin->isEnabled());
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1.").arg(port));

        // A port changed on the page goes to the listener.
        const quint16 other = freeUdpPort();
        QVERIFY(other != 0 && other != port);
        spin->setValue(other);
        QCOMPARE(listener.port(), other);
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1.").arg(other));

        // The label follows the listener (stateChanged), and the aim
        // reached the rotor.
        listener.handleDatagram("<PST><AZIMUTH>273</AZIMUTH></PST>");
        QCOMPARE(link.targets.size(), 1);
        QCOMPARE(link.targets[0].az, 273.0);
        QCOMPARE(link.targets[0].el, -1.0);
        QCOMPARE(page.otherProgramsStatusForTesting(), listener.statusText());
        QVERIFY(listener.statusText().contains(QStringLiteral("273°")));
        listener.setEnabled(false);
        QVERIFY(!check->isChecked());
        QVERIFY(!spin->isEnabled());
        QCOMPARE(page.otherProgramsStatusForTesting(), QStringLiteral("Off."));
        verifyPlain(page);
    }

    void otherProgramsRefusalShowsAsAWarning()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        link.refuseTarget = QStringLiteral("The rotor is not connected.");
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        PstRotatorListener listener(&window, window.rotorModel());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        listener.setPort(port);
        listener.setEnabled(true);
        RotorSetupPage page(&window, &listener);
        auto* status = page.findChild<QLabel*>(QStringLiteral("rotorSetupOtherProgramsStatus"));
        QVERIFY(status != nullptr);
        QVERIFY(status->styleSheet().contains(QStringLiteral("#7ec850")));

        listener.handleDatagram("<PST><AZIMUTH>45</AZIMUTH></PST>");
        QVERIFY(link.targets.isEmpty());
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1. Last aim (45° from another program) "
                                "was not carried out: the rotor is not connected.")
                     .arg(port));
        QVERIFY(status->styleSheet().contains(QStringLiteral("#ffcc66")));
        listener.setEnabled(false);
    }

    void otherProgramsWithoutAListenerSaysWhy()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        RotorSetupPage page(&window);
        QGroupBox* box = page.otherProgramsGroupForTesting();
        QVERIFY(!box->isEnabled());
        QVERIFY(!box->isHidden());
        QCOMPARE(box->toolTip(), QStringLiteral("This window can't listen for other programs."));
    }

    // The screen walk's case: the page opens on a listener already ticked.
    void otherProgramsOpensTickedOnAnEnabledListener()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        PstRotatorListener listener(&window, window.rotorModel());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        listener.setPort(port);
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        RotorSetupPage page(&window, &listener);
        QVERIFY(page.otherProgramsGroupForTesting()->isEnabled());
        QVERIFY(page.otherProgramsCheckForTesting()->isChecked());
        QVERIFY(page.otherProgramsPortForTesting()->isEnabled());
        QCOMPARE(page.otherProgramsPortForTesting()->value(), int(port));
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1.").arg(port));
        listener.setEnabled(false);
    }

    // Greyed because this window cannot turn a rotor: still listening, but
    // the status does not read green as if an aim would be carried out.
    void otherProgramsListeningWhileGreyedSaysTheWindowCannotTurnARotor()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        link.available = false;
        window.attachStation(&link);
        PstRotatorListener listener(&window, window.rotorModel());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        listener.setPort(port);
        listener.setEnabled(true);
        RotorSetupPage page(&window, &listener);
        QVERIFY(!page.otherProgramsGroupForTesting()->isEnabled());
        QVERIFY(page.otherProgramsCheckForTesting()->isChecked());
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1, but this window cannot turn a rotor now.")
                     .arg(port));
        auto* status = page.findChild<QLabel*>(QStringLiteral("rotorSetupOtherProgramsStatus"));
        QVERIFY(status != nullptr);
        QVERIFY(status->styleSheet().contains(QStringLiteral("#9aa5b1")));
        QVERIFY(!status->styleSheet().contains(QStringLiteral("#7ec850")));

        // Once the window can turn one, the plain Listening status is back.
        link.available = true;
        window.rotorModel()->setState(coreRotor());
        emit window.stationLinkStateChanged();
        QVERIFY(page.otherProgramsGroupForTesting()->isEnabled());
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1.").arg(port));
        QVERIFY(status->styleSheet().contains(QStringLiteral("#7ec850")));
        listener.setEnabled(false);
    }

    // A remote Core refuses an aim after it was sent: the status says so,
    // with the Core's reason, in the warning style.
    void otherProgramsCoresLaterRefusalShowsAsAWarning()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        PstRotatorListener listener(&window, window.rotorModel());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        listener.setPort(port);
        listener.setEnabled(true);
        RotorSetupPage page(&window, &listener);
        auto* status = page.findChild<QLabel*>(QStringLiteral("rotorSetupOtherProgramsStatus"));
        QVERIFY(status != nullptr);

        listener.handleDatagram("<PST><AZIMUTH>326</AZIMUTH></PST>");
        QCOMPARE(link.targets.size(), 1);
        QVERIFY2(page.otherProgramsStatusForTesting().startsWith(
                     QStringLiteral("Listening on port %1. Last aim: 326° from another "
                                    "program at ").arg(port)),
                 qPrintable(page.otherProgramsStatusForTesting()));
        QVERIFY(status->styleSheet().contains(QStringLiteral("#7ec850")));

        window.reportStationCommandFinished(link.nextId, false,
                                            QStringLiteral("The rotor is not connected."));
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Listening on port %1. Last aim (326° from another program) "
                                "was not carried out: the rotor is not connected.")
                     .arg(port));
        QVERIFY(status->styleSheet().contains(QStringLiteral("#ffcc66")));
        listener.setEnabled(false);
    }

    // Port in use: the page says listening starts by itself, and it does
    // once the other program lets the port go.
    void otherProgramsPortInUseStartsListeningOnceItFrees()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        window.rotorModel()->setState(coreRotor());
        const quint16 port = freeUdpPort();
        QVERIFY(port != 0);
        auto holder = std::make_unique<QUdpSocket>();
        QVERIFY(holder->bind(QHostAddress(QHostAddress::LocalHost), port,
                             QAbstractSocket::DontShareAddress));
        PstRotatorListener listener(&window, window.rotorModel());
        listener.setRetryIntervalForTesting(50);
        listener.setPort(port);
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("cannot listen on 127\\.0\\.0\\.1 port")));
        listener.setEnabled(true);
        RotorSetupPage page(&window, &listener);
        QVERIFY(page.otherProgramsCheckForTesting()->isChecked());
        QCOMPARE(page.otherProgramsStatusForTesting(),
                 QStringLiteral("Port %1 is already in use by another program, perhaps "
                                "PstRotator. Close that program or choose another port. "
                                "Listening starts by itself once the port is free.")
                     .arg(port));

        QTest::ignoreMessage(QtInfoMsg,
                             QRegularExpression(QStringLiteral("now that it is free")));
        holder.reset();
        QTRY_COMPARE(page.otherProgramsStatusForTesting(),
                     QStringLiteral("Listening on port %1.").arg(port));
        listener.setEnabled(false);
    }

    void localWindowSetsUpItsOwnRotor()
    {
        RadioModel radio;
        radio.enableStationRotor();
        StationRotorController* controller = radio.stationRotorController();
        QVERIFY(controller != nullptr);
        // Shared with the lister, which a scan copies onto a pool thread.
        const auto ports = std::make_shared<QStringList>(
            QStringList{QStringLiteral("COM4"), QStringLiteral("COM7")});
        controller->setSerialPortListerForTesting([ports] { return *ports; });
        controller->connection()->setTransportFactoryForTesting([](const RotorTransportTarget&) {
            return std::unique_ptr<RotorTransport>(std::make_unique<SilentTransport>());
        });
        radio.rotorModel()->bindController(controller);
        RotorSetupPage page(&radio);
        // Final review I3: with no rotor set up the ports are read only
        // while the page is on screen.
        QVERIFY(!radio.rotorModel()->hostRefreshActive());
        page.show();
        QVERIFY(radio.rotorModel()->hostRefreshActive());
        QCOMPARE(page.availabilityTextForTesting(), QStringLiteral("This computer runs the rotor."));
        QTRY_COMPARE(items(page.serialPortComboForTesting()),
                     QStringList({QStringLiteral("COM4"), QStringLiteral("COM7")}));
        // The contract's defaults with no rotor set up.
        QCOMPARE(page.driverComboForTesting()->currentData().toInt(), 0);
        QCOMPARE(page.endStopComboForTesting()->currentData().toInt(),
                 static_cast<int>(RotorModel::EndStop::North));
        QCOMPARE(page.rangeComboForTesting()->currentData().toInt(), 360);
        QCOMPARE(page.baudComboForTesting()->currentData().toInt(), 9600);
        QVERIFY(!page.axesComboForTesting()->isEnabled());

        selectData(page.driverComboForTesting(), static_cast<int>(RotorModel::Driver::Gs232b));
        page.serialPortComboForTesting()->setCurrentText(QStringLiteral("COM7"));
        selectData(page.endStopComboForTesting(), static_cast<int>(RotorModel::EndStop::South));
        selectData(page.rangeComboForTesting(), 450);
        page.saveButtonForTesting()->click();
        QVERIFY(page.messageTextForTesting().isEmpty());
        QCOMPARE(controller->config().driver, RotorDriver::Gs232b);
        QCOMPARE(controller->config().serialPort, QStringLiteral("COM7"));
        QCOMPARE(controller->config().endStop, RotorRoute::EndStop::South);
        QCOMPARE(controller->config().rangeDeg, 450.0);
        QCOMPARE(radio.rotorModel()->serialPort(), QStringLiteral("COM7"));
        QCOMPARE(page.serialPortComboForTesting()->currentText(), QStringLiteral("COM7"));

        // The port goes away: the rotor's own refusal shows at once.
        QVERIFY(waitForHostScan(controller));
        *ports = QStringList{QStringLiteral("COM4")};
        page.offsetSpinForTesting()->setValue(1.0);
        page.saveButtonForTesting()->click();
        QCOMPARE(page.messageTextForTesting(), kUnknownPort);
        QCOMPARE(controller->config().offsetDeg, 0.0);

        // Presets on this process's rotor.
        page.addPresetButtonForTesting()->click();
        QTableWidget* table = page.presetsTableForTesting();
        table->item(0, 0)->setText(QStringLiteral("Europe"));
        table->item(0, 1)->setText(QStringLiteral("45"));
        page.savePresetsButtonForTesting()->click();
        QCOMPARE(controller->presets(), QStringLiteral("Europe\t45"));

        // No rotor: disconnected and forgotten.
        selectData(page.driverComboForTesting(), static_cast<int>(RotorModel::Driver::None));
        page.saveButtonForTesting()->click();
        QCOMPARE(controller->config().driver, RotorDriver::None);
        QCOMPARE(page.statusTextForTesting(), QStringLiteral("No rotor is set up."));
        verifyPlain(page);
        // Off screen, with no rotor set up, the ports are no longer read.
        QVERIFY(radio.rotorModel()->hostRefreshActive());
        page.hide();
        QVERIFY(!radio.rotorModel()->hostRefreshActive());
        QVERIFY(waitForHostScan(controller));
    }

    // Issue 836: the port box takes a typed path, such as a udev symlink
    // the scan never lists, keeps it, and its drop-down scrolls.
    void serialPortBoxTakesATypedPathAndKeepsIt()
    {
        RadioModel radio;
        radio.enableStationRotor();
        StationRotorController* controller = radio.stationRotorController();
        QVERIFY(controller != nullptr);
        const auto ports = std::make_shared<QStringList>(
            QStringList{QStringLiteral("COM4"), QStringLiteral("COM7")});
        controller->setSerialPortListerForTesting([ports] { return *ports; });
        controller->connection()->setTransportFactoryForTesting([](const RotorTransportTarget&) {
            return std::unique_ptr<RotorTransport>(std::make_unique<SilentTransport>());
        });
        radio.rotorModel()->bindController(controller);
#ifdef Q_OS_WIN
        // Windows takes only the ports its scan lists: a typed COM57 is
        // refused as before.
        const QString path = QStringLiteral("COM57");
#else
        const QString tty = TestSupport::serialTtyForTesting();
        if (tty.isEmpty()) {
            QSKIP("No tty character device under /dev on this computer.");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = typedPortThatQualifies(dir, tty, QStringLiteral("57"));
        QVERIFY(!path.isEmpty());
#endif

        auto page = std::make_unique<RotorSetupPage>(&radio);
        page->show();
        QComboBox* box = page->serialPortComboForTesting();
        QTRY_COMPARE(items(box), QStringList({QStringLiteral("COM4"), QStringLiteral("COM7")}));
        QVERIFY(box->isEditable());
        QVERIFY(box->lineEdit() != nullptr);

        // Fusion (the app's style) drops a non-editable box down as a
        // screen-tall menu with no scroll bar, which cut the list off; an
        // editable one gets a list that scrolls.
        const std::unique_ptr<QStyle> fusion(QStyleFactory::create(QStringLiteral("Fusion")));
        QVERIFY(fusion);
        QStyleOptionComboBox option;
        option.initFrom(box);
        option.editable = false;
        QVERIFY(fusion->styleHint(QStyle::SH_ComboBox_Popup, &option, box));
        option.editable = box->isEditable();
        QVERIFY(!fusion->styleHint(QStyle::SH_ComboBox_Popup, &option, box));

        // Typed, saved and opened, though the scan does not list it.
        selectData(page->driverComboForTesting(), static_cast<int>(RotorModel::Driver::Gs232b));
        box->lineEdit()->selectAll();
        QTest::keyClicks(box->lineEdit(), path);
        QCOMPARE(box->currentText(), path);
        page->saveButtonForTesting()->click();
#ifdef Q_OS_WIN
        QCOMPARE(page->messageTextForTesting(), kUnknownPort);
        QCOMPARE(controller->config().driver, RotorDriver::None);
        verifyPlain(*page);
#else
        QVERIFY2(page->messageTextForTesting().isEmpty(),
                 qPrintable(page->messageTextForTesting()));
        QCOMPARE(controller->config().serialPort, path);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Rotor/SerialPort")).toString(),
                 path);
        QCOMPARE(radio.rotorModel()->serialPort(), path);
        QCOMPARE(box->currentText(), path);

        // Opened again, the saved path shows though it is not in the list.
        page.reset();
        RotorSetupPage again(&radio);
        QCOMPARE(again.serialPortComboForTesting()->currentText(), path);
        QCOMPARE(items(again.serialPortComboForTesting()),
                 QStringList({path, QStringLiteral("COM4"), QStringLiteral("COM7")}));
        verifyPlain(again);
#endif
        QVERIFY(waitForHostScan(controller));
    }

    // Issue 836 review: typing the start of a listed port's name does not
    // fill in the rest; what was typed is what is saved.
    void serialPortBoxSavesTypedTextExactly()
    {
        RadioModel radio;
        radio.enableStationRotor();
        StationRotorController* controller = radio.stationRotorController();
        QVERIFY(controller != nullptr);
#ifdef Q_OS_WIN
        // Both listed: typed COM1 must not become COM12.
        const QString typed = QStringLiteral("COM1");
        const QStringList listed{QStringLiteral("COM12"), typed};
#else
        // Only the longer name is listed; the typed link is taken as typed.
        const QString tty = TestSupport::serialTtyForTesting();
        if (tty.isEmpty()) {
            QSKIP("No tty character device under /dev on this computer.");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString typed = typedPortThatQualifies(dir, tty, QStringLiteral("1"));
        QVERIFY(!typed.isEmpty());
        const QStringList listed{typed + QStringLiteral("2")};
#endif
        controller->setSerialPortListerForTesting([listed] { return listed; });
        controller->connection()->setTransportFactoryForTesting([](const RotorTransportTarget&) {
            return std::unique_ptr<RotorTransport>(std::make_unique<SilentTransport>());
        });
        radio.rotorModel()->bindController(controller);

        RotorSetupPage page(&radio);
        page.show();
        QComboBox* box = page.serialPortComboForTesting();
        QTRY_COMPARE(items(box), listed);
        QVERIFY(box->completer() == nullptr);

        selectData(page.driverComboForTesting(), static_cast<int>(RotorModel::Driver::Gs232b));
        box->lineEdit()->selectAll();
        QTest::keyClicks(box->lineEdit(), typed);
        QCOMPARE(box->lineEdit()->text(), typed);
        QCOMPARE(box->currentText(), typed);
        page.saveButtonForTesting()->click();
        QVERIFY2(page.messageTextForTesting().isEmpty(),
                 qPrintable(page.messageTextForTesting()));
        QCOMPARE(controller->config().serialPort, typed);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Rotor/SerialPort")).toString(),
                 typed);
        QVERIFY(waitForHostScan(controller));
    }

    void remoteSerialPortBoxShowsAndSendsATypedPath()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        RotorModel::State s = coreRotor();
        s.serialPort = QStringLiteral("/dev/ttyACM-EA4TX");
        window.rotorModel()->setState(s);
        RotorSetupPage page(&window);
        QComboBox* box = page.serialPortComboForTesting();
        QVERIFY(box->isEditable());
        QCOMPARE(box->currentText(), QStringLiteral("/dev/ttyACM-EA4TX"));
        QCOMPARE(items(box), QStringList({QStringLiteral("/dev/ttyACM-EA4TX"),
                                          QStringLiteral("/dev/ttyCORE1"),
                                          QStringLiteral("/dev/ttyCORE2")}));
        verifyPlain(page);

        box->lineEdit()->selectAll();
        QTest::keyClicks(box->lineEdit(), QStringLiteral("/dev/ttyUSB-ACOM600S"));
        // The Core's ports arriving again leave the typed text alone.
        window.rotorModel()->setState(s);
        QCOMPARE(box->currentText(), QStringLiteral("/dev/ttyUSB-ACOM600S"));
        page.saveButtonForTesting()->click();
        QCOMPARE(link.configures.size(), 1);
        QCOMPARE(link.configures.constFirst().serialPort, QStringLiteral("/dev/ttyUSB-ACOM600S"));
    }

    // Bench fix: in the Settings window at the size JJ uses, every field
    // row has its natural height and every help label shows all its lines
    // (the page scrolls; nothing is squeezed).
    // Bench fix: the status line shows the heading while it is fresh.
    void statusLineShowsTheLiveHeading()
    {
        RadioModel window(RadioModel::Role::Remote);
        RecordingRotorLink link;
        window.attachStation(&link);
        RotorModel::State s = coreRotor();
        s.positionFresh = true;
        s.azimuthDeg = 301.4;
        window.rotorModel()->setState(s);
        RotorSetupPage page(&window);
        QCOMPARE(page.statusTextForTesting(),
                 QStringLiteral("Yaesu GS-232B on /dev/ttyCORE2: connected, heading 301°"));

        // A heading that moves updates the line (position only, no state).
        s.azimuthDeg = 359.6;
        window.rotorModel()->setState(s);
        QCOMPARE(page.statusTextForTesting(),
                 QStringLiteral("Yaesu GS-232B on /dev/ttyCORE2: connected, heading 0°"));

        // Stale: no heading claimed.
        s.positionFresh = false;
        window.rotorModel()->setState(s);
        QCOMPARE(page.statusTextForTesting(),
                 QStringLiteral("Yaesu GS-232B on /dev/ttyCORE2: connected"));
        verifyPlain(page);
    }

    void pageLaysOutAtItsNaturalHeightInTheSettingsWindow()
    {
        RadioModel model;
        SetupDialog dialog(&model);
        dialog.resize(1180, 880);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        dialog.selectPage(QStringLiteral("Rotor"));
        auto* page = dialog.findChild<RotorSetupPage*>();
        QVERIFY(page != nullptr);
        QCoreApplication::processEvents();

        int fields = 0;
        for (QWidget* w : page->findChildren<QWidget*>()) {
            const bool field = qobject_cast<QComboBox*>(w) != nullptr
                || qobject_cast<QAbstractSpinBox*>(w) != nullptr
                || qobject_cast<QLineEdit*>(w) != nullptr;
            if (!field || w->isHidden() || qobject_cast<QAbstractSpinBox*>(w->parentWidget())
                || qobject_cast<QComboBox*>(w->parentWidget())) {
                continue;
            }
            ++fields;
            QVERIFY2(w->height() >= w->minimumSizeHint().height(),
                     qPrintable(QStringLiteral("%1 is %2 px tall, needs %3")
                                    .arg(w->objectName())
                                    .arg(w->height())
                                    .arg(w->minimumSizeHint().height())));
        }
        QVERIFY(fields >= 11);

        int notes = 0;
        for (QLabel* label : page->findChildren<QLabel*>()) {
            if (label->isHidden() || !label->wordWrap() || label->text().isEmpty()) {
                continue;
            }
            ++notes;
            QVERIFY2(label->height() >= label->heightForWidth(label->width()),
                     qPrintable(QStringLiteral("\"%1\" is %2 px tall, needs %3")
                                    .arg(label->text().left(40))
                                    .arg(label->height())
                                    .arg(label->heightForWidth(label->width()))));
        }
        QVERIFY(notes >= 3);
    }

    void localSetupOutsideTheTablesIsRefused()
    {
        RadioModel radio;
        radio.enableStationRotor();
        RotorCommandSink::Setup setup;
        setup.driver = 2;
        setup.serialPort = QStringLiteral("COM4");
        setup.rangeDeg = 400;
        QString reason;
        QVERIFY(!radio.requestConfigureRotor(setup, &reason));
        QCOMPARE(reason, QStringLiteral("That rotor setup is not valid."));
        setup.rangeDeg = 360;
        setup.driver = 4;
        setup.hamlibModel = 0;
        QVERIFY(!radio.requestConfigureRotor(setup, &reason));
        QCOMPARE(reason, QStringLiteral("That rotor setup is not valid."));
        QCOMPARE(radio.lastRotorCommandId(), quint32(0));
    }
};

QTEST_MAIN(TstRotorSetupPage)
#include "tst_rotor_setup_page.moc"
