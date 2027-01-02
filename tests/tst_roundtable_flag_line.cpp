// no-port-check: NereusSDR-original.
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_roundtable_flag_line.cpp  (NereusSDR)
// =================================================================
//
// The Roundtable line on a VFO flag (design 11.2 VFO flag line, U3, U4,
// U7, U8): "Roundtable · 9 · K4ABC" with the room's state glyph, @N when
// messages name you, "N hear you" while you transmit there, the link state
// when Roundtable is not live, and nothing while it is off or not running
// here. Then the flag: the line at its foot, its text fitting the flag's
// width, the fold hiding it, and a click asking for the panel.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01: The callsign and mode this radio decoded, in place of Unknown.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-31: The talker's digital voice mode after the callsign, and the
//               short form when they do not fit. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-10-24: Created (Roundtable plan Task 14). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-24: Roundtable plan Task 15: the keyed room's turn is yours by
//               its talker, as the server sends it. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-10-25: Hidden reads "Hidden · 9 · K4ABC" with the
//               glyph dimmed; live and the other link states are unchanged.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25: The longest lines are measured in the font the line
//               draws each in (VfoWidget::roundtableLineFont), and a text
//               that fits only at Normal is drawn at Normal. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFontInfo>
#include <QFontMetrics>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSignalSpy>

#include "OperatorWording.h"
#include "core/roundtable/RoundtableState.h"
#include "core/session/IStationLink.h"
#include "gui/roundtable/RoundtableTagLayout.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RoundtableModel.h"

using namespace NereusSDR;

namespace {

class NullLink : public IStationLink {
public:
    explicit NullLink(bool roundtable = true) : m_roundtable(roundtable) {}
    bool frequency = false;
    bool roundtableFrequencyAvailable() const override { return frequency; }
    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }
    bool roundtableAvailable() const override { return m_roundtable; }

private:
    bool m_roundtable;
};

QJsonObject summary(const QString& id, qint64 hz, const QString& state, const QJsonArray& talkers,
                    int members)
{
    return QJsonObject{{QStringLiteral("id"), id},         {QStringLiteral("hz"), hz},
                       {QStringLiteral("state"), state},   {QStringLiteral("talkers"), talkers},
                       {QStringLiteral("members"), members}};
}

QJsonObject member(const QString& ref, bool you, bool present)
{
    QJsonObject out{{QStringLiteral("ref"), ref}, {QStringLiteral("callsign"), ref},
                    {QStringLiteral("you"), you}};
    if (!you) {
        out.insert(QStringLiteral("reading"),
                   QJsonObject{{QStringLiteral("present"), present}, {QStringLiteral("t"), 1}});
    }
    return out;
}

// A model on a link that offers Roundtable, live, with slice 0 in a room
// of nine where K4ABC talks and slice 1 in a doubled room.
struct Station {
    NullLink link;
    RoundtableState state;
    RoundtableModel model;

    explicit Station(bool roundtable = true) : link(roundtable)
    {
        model.attachStation(&link, &state);
        state.applyStationValue("linkState", static_cast<int>(RoundtableModel::LinkState::Live));
        state.applyStationValue("sliceRooms",
                                QStringLiteral("{\"0\":\"lsb-7185000\",\"1\":\"lsb-7200000\","
                                               "\"2\":\"lsb-7212000\",\"3\":\"lsb-7230000\"}"));
        model.applyRooms(QJsonObject{
            {QStringLiteral("rooms"),
             QJsonArray{summary(QStringLiteral("lsb-7185000"), 7185000, QStringLiteral("talking"),
                                QJsonArray{QStringLiteral("K4ABC")}, 9),
                        summary(QStringLiteral("lsb-7200000"), 7200000, QStringLiteral("doubled"),
                                QJsonArray{QStringLiteral("K4ABC"), QStringLiteral("N3XYZ")}, 4),
                        summary(QStringLiteral("lsb-7212000"), 7212000, QStringLiteral("unknown"),
                                QJsonArray{}, 3),
                        summary(QStringLiteral("lsb-7230000"), 7230000, QStringLiteral("quiet"),
                                QJsonArray{}, 2)}}});
    }
    ~Station() { model.detach(); }

    void setLink(RoundtableModel::LinkState linkState)
    {
        state.applyStationValue("linkState", static_cast<int>(linkState));
    }

    // You transmit in slice 0's room: you, two stations hearing you and one
    // whose reading of you has gone.
    void keyed()
    {
        model.applyRoom(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("room")},
            {QStringLiteral("id"), QStringLiteral("lsb-7185000")},
            {QStringLiteral("members"),
             QJsonArray{member(QStringLiteral("N0CALL"), true, true), member(QStringLiteral("K4ABC"), false, true),
                        member(QStringLiteral("W5ABC"), false, true),
                        member(QStringLiteral("KC1ABC"), false, false)}},
            {QStringLiteral("now"),
             QJsonArray{QJsonObject{{QStringLiteral("id"), 40}, {QStringLiteral("kind"), QStringLiteral("talking")},
                                    // Yours: you are its talker (`mine` is the name
                                    // you gave a turn, wire spec 6.9).
                                    {QStringLiteral("talkers"),
                                     QJsonArray{QJsonObject{{QStringLiteral("ref"), QStringLiteral("N0CALL")},
                                                            {QStringLiteral("callsign"), QStringLiteral("N0CALL")},
                                                            {QStringLiteral("nth"), 1}}}},
                                    {QStringLiteral("start"), 1}, {QStringLiteral("end"), QJsonValue::Null},
                                    {QStringLiteral("names"), QJsonArray{}}, {QStringLiteral("mine"), QJsonValue::Null}}}},
            {QStringLiteral("earlier"), QJsonArray{}},
            {QStringLiteral("messages"), QJsonArray{}}});
    }
};

int glyph(RoundtableGlyph g)
{
    return static_cast<int>(g);
}

const QString kDot = QStringLiteral(" · ");

} // namespace

class TestRoundtableFlagLine : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.memlock.info=false\n"
                                                        "qt.qpa.fonts.warning=false"));

    }

    void aLiveRoomReadsMembersAndWhoTalks()
    {
        Station station;
        const RoundtableFlagLine line = roundtableFlagLineFor(&station.model, 0);
        QVERIFY(line.visible);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot
                                + QStringLiteral("K4ABC"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Talking));
        QCOMPARE(line.mentions, 0);
        QVERIFY(!line.dimmed);

        const RoundtableFlagLine doubled = roundtableFlagLineFor(&station.model, 1);
        QCOMPARE(doubled.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("4") + kDot
                                   + QStringLiteral("Double"));
        QCOMPARE(doubled.glyph, glyph(RoundtableGlyph::Doubled));
        const RoundtableFlagLine unknown = roundtableFlagLineFor(&station.model, 2);
        QCOMPARE(unknown.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("3") + kDot
                                   + QStringLiteral("Unknown"));
        QCOMPARE(unknown.glyph, glyph(RoundtableGlyph::Unknown));
        const RoundtableFlagLine quiet = roundtableFlagLineFor(&station.model, 3);
        QCOMPARE(quiet.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("2") + kDot
                                 + QStringLiteral("Quiet"));
        QCOMPARE(quiet.glyph, glyph(RoundtableGlyph::Quiet));

        // A slice in no room yet.
        const RoundtableFlagLine nobody = roundtableFlagLineFor(&station.model, 5);
        QVERIFY(nobody.visible);
        QCOMPARE(nobody.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("Nobody here"));
        QCOMPARE(nobody.glyph, glyph(RoundtableGlyph::Quiet));
    }

    // Digital voice design 8.2: "Roundtable · 7 · W1TLK · NORA V2".
    void aDigitalVoiceTalkerShowsTheirMode()
    {
        Station station;
        station.link.frequency = true;
        constexpr qint64 kHz = 14225000;
        const auto lineFor = [&](const QString& family, const QString& voice, const char* call = "W1TLK") {
            const QString id = QStringLiteral("%1-%2").arg(family).arg(kHz);
            const auto person = [&](const char* ref, const char* callsign, bool keyed) {
                QJsonObject out{{QStringLiteral("sourceRoom"), id},   {QStringLiteral("ref"), QLatin1String(ref)},
                                {QStringLiteral("callsign"), QLatin1String(callsign)}, {QStringLiteral("hz"), kHz},
                                {QStringLiteral("family"), family},   {QStringLiteral("keyed"), keyed}};
                if (!voice.isEmpty()) { out.insert(QStringLiteral("voice"), voice); }
                return out;
            };
            station.model.applyRooms(QJsonObject{
                {QStringLiteral("frequencyVersion"), 1},
                {QStringLiteral("rooms"),
                 QJsonArray{QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("family"), family},
                                        {QStringLiteral("state"), QStringLiteral("talking")},
                                        {QStringLiteral("stations"),
                                         QJsonArray{person("t", call, true), person("r", "K4ABC", false)}}}}}});
            return roundtableFlagLineFor(&station.model, 0, kHz, family);
        };
        const QString u = QStringLiteral("fdvu");
        const QString head = QStringLiteral("Roundtable") + kDot + QStringLiteral("2") + kDot + QStringLiteral("W1TLK");
        const std::pair<const char*, const char*> modes[] = {
            {"NORAV2", "NORA V2"}, {"PACEV1", "PACE V1"}, {"MONDRIAN1", "MONDRIAN"}, {"RADEV1", "RADE V1"},
            {"RADEV2", "RADE V2"}, {"", "FreeDV"}, {"SOMETHINGNEW", "FreeDV"}};
        for (const auto& [voice, mode] : modes) {
            QCOMPARE(lineFor(u, QString::fromLatin1(voice)).text, head + kDot + QString::fromLatin1(mode));
        }
        QCOMPARE(lineFor(QStringLiteral("usb"), QStringLiteral("RADEV1")).text, head);
        // Only the mode changed: the flag is drawn again.
        QVERIFY(lineFor(u, QStringLiteral("NORAV2")) != lineFor(u, QStringLiteral("PACEV1")));

        // The longest callsign and mode, with messages waiting: a short form fits.
        for (const bool hidden : {false, true}) {
            if (hidden) { station.setLink(RoundtableModel::LinkState::Hidden); }
            RoundtableFlagLine line = lineFor(u, QStringLiteral("MONDRIAN1"), "KC1ABC/MM");
            line.mentions = 12;
            const int room = VfoWidget::roundtableLineTextRoom(line, 250);
            const QString shown = VfoWidget::roundtableLineText(line, room);
            QVERIFY(shown.contains(QStringLiteral("KC1ABC/MM") + kDot + QStringLiteral("MONDRIAN")));
            // Hidden is dropped only where the font is too wide for it. The
            // dimmed glyph still says it.
            QFont normal = VfoWidget::roundtableLineFont(line.shortText, 0);
            const bool hiddenFits = QFontMetrics(normal).horizontalAdvance(line.shortText) <= room;
            QCOMPARE(shown.startsWith(QStringLiteral("Hidden")), hidden && hiddenFits);
            QCOMPARE(line.dimmed, hidden);
            const QFont font = VfoWidget::roundtableLineFont(shown, room);
            QVERIFY(QFontMetrics(font).horizontalAdvance(shown) <= room);
            // With room for it, the whole line.
            QCOMPARE(VfoWidget::roundtableLineText(line, 600), line.text);
        }
    }

    // "Roundtable · 1 · VA3WTB · PACE V1": the unknown glyph with the name this
    // radio decoded, in each form a known talker's line has.
    void aNameThisRadioDecodedStandsForUnknown()
    {
        Station station;
        const QJsonObject name{{"callsign", "VA3WTB"}, {"mode", "PACE V1"}};
        const auto legacy = [&station](const QJsonObject& decoded) {
            QJsonObject room = summary(QStringLiteral("lsb-7212000"), 7212000, QStringLiteral("unknown"), {}, 3);
            if (!decoded.isEmpty()) { room.insert("decoded", decoded); }
            station.model.applyRooms(QJsonObject{{"rooms", QJsonArray{room}}});
            return roundtableFlagLineFor(&station.model, 2);
        };
        const QString head = QStringLiteral("Roundtable") + kDot + QStringLiteral("3") + kDot;
        QCOMPARE(legacy({}).text, head + QStringLiteral("Unknown"));
        QVERIFY(!legacy({}).decoded);
        QCOMPARE(legacy(name).text, head + QStringLiteral("VA3WTB") + kDot + QStringLiteral("PACE V1"));
        QCOMPARE(legacy(name).glyph, glyph(RoundtableGlyph::Unknown));
        QVERIFY(legacy(name) != legacy({}));

        // By exact frequency: from the directory, then from the turn in view.
        station.link.frequency = true;
        constexpr qint64 kHz = 7160000;
        const QString id = QStringLiteral("fdvu-7160000");
        const QJsonObject you{{"sourceRoom", id}, {"ref", "me"}, {"callsign", "KG4VCF"}, {"hz", kHz},
                              {"family", "fdvu"}, {"keyed", false}, {"you", true}};
        QJsonObject room{{"id", id}, {"family", "fdvu"}, {"hz", kHz}, {"state", "unknown"},
                         {"stations", QJsonArray{you}}, {"decoded", name}};
        station.model.applyRooms(QJsonObject{{"frequencyVersion", 1}, {"rooms", QJsonArray{room}}});
        const QString want = QStringLiteral("Roundtable") + kDot + QStringLiteral("1") + kDot
            + QStringLiteral("VA3WTB") + kDot + QStringLiteral("PACE V1");
        QCOMPARE(roundtableFlagLineFor(&station.model, 0, kHz, QStringLiteral("fdvu")).text, want);
        room.remove("decoded");
        station.model.applyRooms(QJsonObject{{"frequencyVersion", 1}, {"rooms", QJsonArray{room}}});
        const auto inView = [&](const QJsonObject& decoded) {
            QJsonObject turn{{"id", 7}, {"kind", "unknown"}, {"hz", kHz}, {"sourceRoom", id}, {"start", 1},
                             {"end", QJsonValue::Null}, {"talkers", QJsonArray{}}};
            if (!decoded.isEmpty()) { turn.insert("decoded", decoded); }
            station.model.applyRoom(QJsonObject{{"id", id}, {"view", "frequency"}, {"family", "fdvu"}, {"hz", kHz},
                {"members", QJsonArray{you}}, {"now", QJsonArray{turn}}, {"earlier", QJsonArray{}},
                {"messages", QJsonArray{}}});
            return roundtableFlagLineFor(&station.model, 0, kHz, QStringLiteral("fdvu"));
        };
        QCOMPARE(inView({}).text, QStringLiteral("Roundtable") + kDot + QStringLiteral("1") + kDot
                                      + QStringLiteral("Unknown"));
        const RoundtableFlagLine line = inView(name);
        QCOMPARE(line.text, want);
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Unknown));
        // Tight: the short form keeps the name and the mode.
        QVERIFY(!line.shortText.isEmpty());
        QVERIFY(line.shortText.contains(QStringLiteral("VA3WTB") + kDot + QStringLiteral("PACE V1")));

        QWidget host;
        host.resize(400, 600);
        auto* flag = new VfoWidget(&host);
        host.show();
        flag->setRoundtableLine(line);
        QWidget* button = nullptr;
        for (QWidget* w : flag->findChildren<QWidget*>()) {
            if (w->accessibleName() == want + QStringLiteral(", decoded by your radio")) { button = w; }
        }
        QVERIFY(button != nullptr);
        const QString dir = qEnvironmentVariable("NEREUS_FLAG_CAPTURE_DIR");
        if (!dir.isEmpty()) {
            QDir().mkpath(dir);
            QImage image(button->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            button->render(&image, QPoint(), QRegion(), QWidget::RenderFlags());
            QVERIFY(image.save(dir + QStringLiteral("/flag-decoded.png")));
        }
    }

    void messagesThatNameYouShowAsAtN()
    {
        Station station;
        station.state.applyStationValue("mentionCounts", QStringLiteral("{\"lsb-7185000\":2}"));
        const RoundtableFlagLine line = roundtableFlagLineFor(&station.model, 0);
        QCOMPARE(line.mentions, 2);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot
                                + QStringLiteral("K4ABC"));
        QCOMPARE(roundtableFlagLineFor(&station.model, 1).mentions, 0);
    }

    void keyedReadsHowManyHearYou()
    {
        Station station;
        station.keyed();
        const RoundtableFlagLine line = roundtableFlagLineFor(&station.model, 0);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("2 hear you"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::You));
        // Another slice's line is unchanged.
        QCOMPARE(roundtableFlagLineFor(&station.model, 1).glyph, glyph(RoundtableGlyph::Doubled));
    }

    void theLinkStateShowsWhenNotLive()
    {
        using LinkState = RoundtableModel::LinkState;
        Station station;
        station.setLink(LinkState::Connecting);
        RoundtableFlagLine line = roundtableFlagLineFor(&station.model, 0);
        QVERIFY(line.visible);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("Connecting"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Waiting));

        station.setLink(LinkState::Reconnecting);
        line = roundtableFlagLineFor(&station.model, 0);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("Reconnecting"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Waiting));

        station.setLink(LinkState::Offline);
        line = roundtableFlagLineFor(&station.model, 0);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("Offline"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Offline));
        QVERIFY(!line.dimmed);

        station.setLink(LinkState::Off);
        QVERIFY(!roundtableFlagLineFor(&station.model, 0).visible);
    }

    void hiddenShowsTheRoomDimmedWithHidden()
    {
        // Hidden still sees everything (D21): the room, the talker and the
        // count as when live, Hidden in place of Roundtable ("You are
        // hidden" on the panel), the glyph dimmed.
        using LinkState = RoundtableModel::LinkState;
        Station station;
        station.state.applyStationValue("mentionCounts", QStringLiteral("{\"lsb-7185000\":1}"));
        station.setLink(LinkState::Hidden);
        RoundtableFlagLine line = roundtableFlagLineFor(&station.model, 0);
        QVERIFY(line.visible);
        QCOMPARE(line.text, QStringLiteral("Hidden") + kDot
                                + QStringLiteral("9") + kDot + QStringLiteral("K4ABC"));
        QCOMPARE(line.glyph, glyph(RoundtableGlyph::Talking));
        QVERIFY(line.dimmed);
        QCOMPARE(line.mentions, 1);
        const RoundtableFlagLine nobody = roundtableFlagLineFor(&station.model, 5);
        QCOMPARE(nobody.text, QStringLiteral("Hidden") + kDot
                                  + QStringLiteral("Nobody here"));
        QVERIFY(nobody.dimmed);

        // Live again: no Hidden, nothing dimmed.
        station.setLink(LinkState::Live);
        line = roundtableFlagLineFor(&station.model, 0);
        QCOMPARE(line.text, QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot
                                + QStringLiteral("K4ABC"));
        QVERIFY(!line.dimmed);
    }

    void theFlagDrawsAHiddenLinesGlyphDimmed()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        host.show();
        QAbstractButton* button = flagWidget->roundtableLineButtonForTest();
        QVERIFY(button != nullptr);
        RoundtableFlagLine line;
        line.visible = true;
        line.glyph = glyph(RoundtableGlyph::Talking);
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot + QStringLiteral("K4ABC");
        const auto glyphCenter = [&]() {
            QImage image(button->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            // On black, as on the flag's dark ground (no palette background).
            button->render(&image, QPoint(), QRegion(), QWidget::RenderFlags());
            // The glyph: 5 px in, 9 px across, on the line's middle.
            return QColor(image.pixel(5 + 4, button->height() / 2));
        };
        flagWidget->setRoundtableLine(line);
        const QColor live = glyphCenter();
        QCOMPARE(live, roundtableGlyphColor(line.glyph));

        line.dimmed = true;
        line.text = QStringLiteral("Hidden") + kDot + QStringLiteral("9")
            + kDot + QStringLiteral("K4ABC");
        flagWidget->setRoundtableLine(line);
        const QColor dimmed = glyphCenter();
        // Still green, at about kRoundtableDimmedAlpha of the live green.
        QVERIFY2(dimmed.green() < live.green() * 0.6 && dimmed.green() > live.green() * 0.3,
                 qPrintable(dimmed.name()));
        QVERIFY2(dimmed.green() > dimmed.red() && dimmed.green() > dimmed.blue(), qPrintable(dimmed.name()));
        QCOMPARE(button->accessibleName(), line.text);
    }

    void nothingWithoutRoundtable()
    {
        QVERIFY(!roundtableFlagLineFor(nullptr, 0).visible);
        Station noRoundtable(false);
        QVERIFY(!roundtableFlagLineFor(&noRoundtable.model, 0).visible);
        RoundtableModel detached;
        QVERIFY(!roundtableFlagLineFor(&detached, 0).visible);
    }

    void everyTextIsPlain()
    {
        using LinkState = RoundtableModel::LinkState;
        Station station;
        station.state.applyStationValue("mentionCounts", QStringLiteral("{\"lsb-7185000\":1}"));
        QStringList texts;
        for (int slice = 0; slice < 6; ++slice) {
            texts.append(roundtableFlagLineFor(&station.model, slice).text);
        }
        for (LinkState linkState :
             {LinkState::Connecting, LinkState::Reconnecting, LinkState::Offline, LinkState::Hidden}) {
            station.setLink(linkState);
            texts.append(roundtableFlagLineFor(&station.model, 0).text);
        }
        station.setLink(LinkState::Live);
        station.keyed();
        texts.append(roundtableFlagLineFor(&station.model, 0).text);
        for (const QString& text : texts) {
            QVERIFY2(OperatorWording::isPlain(text), qPrintable(text));
        }
    }

    void theFlagShowsTheLineAtItsFoot()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        VfoWidget& flag = *flagWidget;
        host.show();
        QAbstractButton* button = flag.roundtableLineButtonForTest();
        QVERIFY(button != nullptr);
        QVERIFY(button->isHidden());
        const int before = flag.height();

        RoundtableFlagLine line;
        line.visible = true;
        line.glyph = glyph(RoundtableGlyph::Talking);
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot + QStringLiteral("K4ABC");
        flag.setRoundtableLine(line);
        QVERIFY(button->isVisible());
        QCOMPARE(flag.roundtableLine(), line);
        QVERIFY(flag.height() > before);
        // At the foot of the flag, within its width.
        QVERIFY(button->geometry().left() >= 0);
        QVERIFY(button->geometry().right() < flag.width());
        for (QWidget* child : flag.findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (child != button && child->isVisible() && !child->isWindow()) {
                QVERIFY2(child->geometry().bottom() <= button->geometry().top(),
                         qPrintable(child->objectName()));
            }
        }
        QCOMPARE(button->accessibleName(), line.text);

        line.visible = false;
        flag.setRoundtableLine(line);
        QVERIFY(button->isHidden());
        QCOMPARE(flag.height(), before);
    }

    void theLongestLinesFitTheFlag()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        VfoWidget& flag = *flagWidget;
        host.show();
        QAbstractButton* button = flag.roundtableLineButtonForTest();
        RoundtableFlagLine line;
        line.visible = true;
        line.glyph = glyph(RoundtableGlyph::Talking);
        line.mentions = 12;
        flag.setRoundtableLine(line);
        QCOMPARE(flag.width(), 252);

        // The line's room, as the widget lays it out (VfoWidget.cpp
        // RoundtableLineButton): 5 px pads, a 9 px glyph, the @N badge 8 px
        // wider than its ExtraBold text.
        const int room = VfoWidget::roundtableLineTextRoom(line, button->width());
        QFont badge;
        badge.setPixelSize(11);
        badge.setWeight(QFont::ExtraBold);
        const int badgeW = std::max(15, QFontMetrics(badge).horizontalAdvance(QStringLiteral("@12")) + 8);
        QCOMPARE(room, button->width() - (5 + 9 + 5) - 5 - badgeW - 5);
        const QStringList longest{
            QStringLiteral("Roundtable") + kDot + QStringLiteral("99") + kDot + QStringLiteral("KC1ABC/MM"),
            QStringLiteral("Roundtable") + kDot + QStringLiteral("Reconnecting"),
            QStringLiteral("Roundtable") + kDot + QStringLiteral("Nobody here"),
            QStringLiteral("Roundtable") + kDot + QStringLiteral("99") + kDot + QStringLiteral("Unknown"),
            QStringLiteral("Roundtable") + kDot + QStringLiteral("99") + kDot + QStringLiteral("Double"),
            QStringLiteral("Roundtable") + kDot + QStringLiteral("99 hear you"),
            QStringLiteral("Hidden") + kDot + QStringLiteral("99") + kDot
                + QStringLiteral("KC1ABC/MM"),
            QStringLiteral("Hidden") + kDot + QStringLiteral("99") + kDot
                + QStringLiteral("Unknown"),
            QStringLiteral("Hidden") + kDot + QStringLiteral("99") + kDot
                + QStringLiteral("Double"),
            QStringLiteral("Hidden") + kDot + QStringLiteral("Nobody here")};
        for (const QString& text : longest) {
            // In the font the widget draws this text in.
            const QFont font = VfoWidget::roundtableLineFont(text, room);
            QCOMPARE(font.pixelSize(), 11);
            const int width = QFontMetrics(font).horizontalAdvance(text);
            const QFontInfo info(font);
            QVERIFY2(width <= room,
                     qPrintable(QStringLiteral("%1: %2 > %3 in %4 '%5' weight %6 (asked %7)")
                                    .arg(text)
                                    .arg(width)
                                    .arg(room)
                                    .arg(info.family(), info.styleName())
                                    .arg(info.weight())
                                    .arg(static_cast<int>(font.weight()))));
        }
    }

    void aLineTooWideAtSemiboldDrawsAtNormal()
    {
        // The weight is chosen by what fits, whatever faces the machine
        // has: a text that fits its room at semibold keeps semibold; one
        // that fits only at Normal is drawn at Normal.
        const QString text = QStringLiteral("Roundtable") + kDot + QStringLiteral("99") + kDot
                             + QStringLiteral("KC1ABC/MM");
        QFont semibold;
        semibold.setPixelSize(11);
        semibold.setWeight(QFont::DemiBold);
        QFont normal = semibold;
        normal.setWeight(QFont::Normal);
        const int atSemibold = QFontMetrics(semibold).horizontalAdvance(text);
        const int atNormal = QFontMetrics(normal).horizontalAdvance(text);

        QCOMPARE(static_cast<int>(VfoWidget::roundtableLineFont(text, atSemibold).weight()), static_cast<int>(QFont::DemiBold));
        QCOMPARE(static_cast<int>(VfoWidget::roundtableLineFont(text, atSemibold + 40).weight()),
                 static_cast<int>(QFont::DemiBold));
        QCOMPARE(static_cast<int>(VfoWidget::roundtableLineFont(text, atSemibold - 1).weight()), static_cast<int>(QFont::Normal));
        QVERIFY2(atNormal < atSemibold,
                 qPrintable(QStringLiteral("Normal %1, semibold %2 in %3").arg(atNormal).arg(atSemibold)
                                .arg(QFontInfo(semibold).family())));
        const QFont drawn = VfoWidget::roundtableLineFont(text, atNormal);
        QCOMPARE(static_cast<int>(drawn.weight()), static_cast<int>(QFont::Normal));
        QCOMPARE(drawn.pixelSize(), 11);
        QVERIFY(QFontMetrics(drawn).horizontalAdvance(text) <= atNormal);
    }

    // While the inspector shows the line's frequency it reads open, as the board
    // has it. Closed draws exactly as it did, and nothing else about it moves.
    void theLineReadsOpenAndClosedDrawsAsBefore()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        VfoWidget& flag = *flagWidget;
        host.show();
        RoundtableFlagLine line;
        line.visible = true;
        line.glyph = glyph(RoundtableGlyph::Talking);
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot + QStringLiteral("K4ABC");
        flag.setRoundtableLine(line);
        QAbstractButton* button = flag.roundtableLineButtonForTest();
        QVERIFY(button != nullptr);
        const auto drawn = [&]() {
            QImage image(button->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            button->render(&image, QPoint(), QRegion(), QWidget::RenderFlags());
            return image;
        };
        const auto captured = [&](const QString& stem) {
            const QString dir = qEnvironmentVariable("NEREUS_FLAG_CAPTURE_DIR");
            if (!dir.isEmpty()) {
                QDir().mkpath(dir);
                button->grab().save(QStringLiteral("%1/%2.png").arg(dir, stem));
            }
        };
        const auto chevronBox = [&]() {
            const int width = 16;
            return QRect(button->width() - width, 2, width - 2, button->height() - 4);
        };
        const QSize size = button->size();
        const QImage closed = drawn();
        captured(QStringLiteral("line-closed"));
        QVERIFY(!flag.roundtableLineOpen());

        flag.setRoundtableLineOpen(true);
        QVERIFY(flag.roundtableLineOpen());
        const QImage open = drawn();
        captured(QStringLiteral("line-open"));
        QVERIFY(open != closed);
        QCOMPARE(button->size(), size);
        QCOMPARE(button->accessibleName(), line.text);
        QCOMPARE(button->accessibleDescription(), QStringLiteral("Inspector open"));
        // The chevron brightens: its strongest point is lighter than closed's.
        const auto brightest = [&](const QImage& image) {
            int best = 0;
            const QRect box = chevronBox();
            for (int y = box.top(); y <= box.bottom(); ++y) {
                for (int x = box.left(); x <= box.right(); ++x) {
                    best = std::max(best, qGray(image.pixel(x, y)));
                }
            }
            return best;
        };
        QVERIFY(brightest(open) > brightest(closed));
        // A new line's words do not close it; only the state says so.
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("8") + kDot + QStringLiteral("K4ABC");
        flag.setRoundtableLine(line);
        QVERIFY(flag.roundtableLineOpen());
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("9") + kDot + QStringLiteral("K4ABC");
        flag.setRoundtableLine(line);

        flag.setRoundtableLineOpen(false);
        QCOMPARE(drawn(), closed);
        QCOMPARE(button->accessibleDescription(), QString());

        // With @N there is no chevron, and the line still reads open.
        line.mentions = 2;
        flag.setRoundtableLine(line);
        const QImage badge = drawn();
        flag.setRoundtableLineOpen(true);
        QVERIFY(drawn() != badge);
        captured(QStringLiteral("line-open-mentions"));

        // It is still a line you click.
        QSignalSpy clicked(&flag, &VfoWidget::roundtableLineClicked);
        QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
        QCOMPARE(clicked.count(), 1);
    }

    void aClickAsksForThePanel()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        VfoWidget& flag = *flagWidget;
        host.show();
        RoundtableFlagLine line;
        line.visible = true;
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("Connecting");
        flag.setRoundtableLine(line);
        QSignalSpy clicked(&flag, &VfoWidget::roundtableLineClicked);
        QAbstractButton* button = flag.roundtableLineButtonForTest();
        QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
        QCOMPARE(clicked.count(), 1);
    }

    void theFoldHidesTheLine()
    {
        QWidget host;
        host.resize(400, 600);
        auto* flagWidget = new VfoWidget(&host);
        VfoWidget& flag = *flagWidget;
        host.show();
        QAbstractButton* button = flag.roundtableLineButtonForTest();
        RoundtableFlagLine line;
        line.visible = true;
        line.text = QStringLiteral("Roundtable") + kDot + QStringLiteral("Offline");
        flag.setRoundtableLine(line);
        flag.setCollapsed(true);
        QVERIFY(button->isHidden());
        flag.setCollapsed(false);
        QVERIFY(button->isVisible());

        // Roundtable stops while folded: the line stays gone on unfold.
        flag.setCollapsed(true);
        line.visible = false;
        flag.setRoundtableLine(line);
        QVERIFY(button->isHidden());
        flag.setCollapsed(false);
        QVERIFY(button->isHidden());

        // And starts while folded: it comes back on unfold, not before.
        flag.setCollapsed(true);
        line.visible = true;
        flag.setRoundtableLine(line);
        QVERIFY(button->isHidden());
        flag.setCollapsed(false);
        QVERIFY(button->isVisible());
    }
};

QTEST_MAIN(TestRoundtableFlagLine)
#include "tst_roundtable_flag_line.moc"
