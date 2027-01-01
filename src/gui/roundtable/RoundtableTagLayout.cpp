// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableTagLayout.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableTagLayout.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01: An unknown turn this station's own radio decoded shows the
//               callsign and the mode (`decoded`). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-12-31: The digital voice mode of each station: beside the talker on
//               the line, the card and the flag, and the others listed by mode.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-18: Keep explicit member flags for doubles. J.J. Boyd (KG4VCF),
//               AI-assisted via OpenAI Codex.
//   2026-12-17: The card's rows mark the talkers of a live turn that is not
//               ending as keyed, as its head names them, when the server's
//               member flag lags the turn. Brian Sutton (W4KZO), AI-assisted
//               via Claude Code / Opus 5.5.
//   2026-12-13: placeRoundtableDetails takes the details' width, which the
//               inspector's grip zooms. Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-11-18: The line and the details hold still while reports come and
//               go (JJ: "roundtable jumps around the screen"): one reading
//               place per station on the frequency (stationPlaces), a dash for
//               a station with no reading, a fixed head and status place, a
//               preferred side, and the view's "Your pan" row always there.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Review fixes: the line on one side only
//               (RoundtableStripLineSide), the details' upward anchor and
//               opaque backing, one "Last heard" text. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-16: The details open over the waterfall: placeRoundtableDetails
//               replaces placeRoundtableInspector. A reading's width in the
//               line no longer follows its live values. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-16: Your frequency's line in the strip (placeRoundtableStripLine,
//               paintRoundtableStripLine, roundtableStripLineParts) replaces the
//               card on the spectrum; placeRoundtableCard, paintRoundtableCard and
//               the card's height plan are gone. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-11-16: roundtableStripShownFor, whether the pans show the Roundtable
//               strip. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-14: Roundtable panadapter overlay S-meter readings are 12 px
//               in the same fixed font. The row line is 14 px so the taller
//               glyphs are not clipped. Brian Sutton, AI-assisted via xAI Grok.
//   2026-11-04: A fold's list in the inspector (overlay design D37). J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-04: The one inspector's words (overlay design D19, D22, D34, D35, D37):
//               RoundtableViewModel::mine, "Viewing · +1.4 kHz", the Also here fold,
//               a body that scrolls behind a fixed head, and
//               placeRoundtableInspector. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-11-04: The view's and the card's empty lines read "Nobody here" and "No
//               readings". J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-04: A pending flag says Double by the pending card's rule, shared in
//               nearestKeyedTruth. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-04: A tag reads only its own turns; a pending card says Double from
//               the start; a doubled summary names per endpoint; Tune's "writes
//               nothing" rule. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-03: The view of another frequency (overlay design D22, D23) shares
//               the card's frame and reading row: paintCardFrame, paintCardRow.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-03: The live card and tags on the pan: placeRoundtableCard,
//               paintRoundtableCard, roundtableMergeDoubleTags. The text-row
//               card path is gone. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-03: Overlay redesign truth rules and structured card model
//               (design D1 to D9, D12, D13, D19). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-03: Verify live double members and share sample-independent room structure signatures.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-02: Passive active-frequency reports and authoritative combined
//               doubles. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code (Roundtable plan Task 14).
//   2026-10-24: Roundtable plan Task 15: your own turn is found from the
//               talkers and your row (roundtableTurnIsYours), not from
//               `mine`. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-25: Hidden shows as Hidden: the flag line's "Hidden" and the
//               dimmed marking, its color the workspace look's role (JJ's
//               answer of 2026-10-25). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
// =================================================================

#include "RoundtableTagLayout.h"

#include "core/AppSettings.h"
#include "core/roundtable/RoundtableWire.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RoundtableModel.h"
#include "models/roundtable/VoiceSwitch.h"

#include <QDateTime>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocale>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QSet>
#include <QTimeZone>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// S9 is -73 dBm, 6 dB an S-unit (the mockup's sText).
constexpr double kS9Dbm = -73.0;
constexpr double kDbPerSUnit = 6.0;

// D3: how far from the dial a turn or a station still counts, inclusive.
constexpr qint64 kNearbyHz = 5000;
// D4: how long "Double ended 3s ago" stays.
constexpr qint64 kDoubleEndedNoteMs = 8000;
// D13: past this a reading is old.
constexpr qint64 kOldReadingMs = 20000;
// D11: the meter runs on the flag's S scale.
constexpr double kMeterFloorDbm = -121.0;
constexpr double kMeterSpanDb = 88.0;
// D12: a held peak falls this fast.
constexpr double kPeakFallDbPerSecond = 2.0;
// The tracker forgets everything past this many listeners. A lost tick comes
// straight back, so a long session cannot grow it without bound.
constexpr int kPeakTrackerMaxEntries = 1024;

// One tag on the pan before it is placed.
struct Visible {
    double x = 0.0;
    qint64 hz = 0;
    QString roomId;
    bool pinned = false;  // mine, active or mentionsMe: never folds
    bool active = false;
    double width = 0.0;
};

// A tag or a fold, centered on x.
struct Item {
    double x = 0.0;
    QStringList roomIds;
    bool folded = false;
    double width = 0.0;
};

// Whether a group's tags can sit side by side, each no further than the
// group's widest tag from its own frequency. Side by side, tag k's center sits
// at start + c_k, c_k being the widths and gaps before it; the best start puts
// the largest move as small as it can be, half the spread of x_k - c_k.
bool slidesApart(const QList<Visible>& visible, const QList<int>& group, double gap)
{
    double lowest = 0.0;
    double highest = 0.0;
    double center = 0.0;
    double widest = 0.0;
    for (int k = 0; k < group.size(); ++k) {
        const Visible& tag = visible.at(group.at(k));
        if (k > 0) {
            center += (visible.at(group.at(k - 1)).width + tag.width) / 2.0 + gap;
        }
        const double offset = tag.x - center;
        lowest = k == 0 ? offset : std::min(lowest, offset);
        highest = k == 0 ? offset : std::max(highest, offset);
        widest = std::max(widest, tag.width);
    }
    return (highest - lowest) / 2.0 <= widest;
}

// Tags that would overlap their neighbor share a group, which reaches
// `reach` pixels at most. A group whose unpinned tags number two or more
// folds them when they cannot move aside, or always when `forceFold`.
QList<Item> groupTags(const QList<Visible>& visible, double foldWidth, double gap, double reach,
                      bool forceFold)
{
    QList<QList<int>> groups;
    for (int i = 0; i < visible.size(); ++i) {
        if (!groups.isEmpty()) {
            const QList<int>& group = groups.last();
            const double fromLast = visible.at(i).x - visible.at(group.last()).x;
            const double fromFirst = visible.at(i).x - visible.at(group.first()).x;
            const double step = (visible.at(group.last()).width + visible.at(i).width) / 2.0 + gap;
            if (fromLast < step && fromFirst < reach) {
                groups.last().append(i);
                continue;
            }
        }
        groups.append(QList<int>{i});
    }

    QList<Item> items;
    for (const QList<int>& group : groups) {
        QList<int> unpinned;
        for (int index : group) {
            if (!visible.at(index).pinned) {
                unpinned.append(index);
            }
        }
        const bool fold = unpinned.size() >= 2
            && (forceFold || !slidesApart(visible, group, gap));
        for (int index : group) {
            if (!fold || visible.at(index).pinned) {
                items.append(Item{visible.at(index).x, QStringList{visible.at(index).roomId}, false,
                                  visible.at(index).width});
            }
        }
        if (fold) {
            Item folded;
            folded.folded = true;
            folded.width = foldWidth;
            double sum = 0.0;
            for (int index : unpinned) {
                sum += visible.at(index).x;
                folded.roomIds.append(visible.at(index).roomId);
            }
            folded.x = sum / unpinned.size();
            items.append(folded);
        }
    }
    std::stable_sort(items.begin(), items.end(),
                     [](const Item& a, const Item& b) { return a.x < b.x; });
    return items;
}

// A stretch of the pan tags may use, its left and right edges.
struct Stretch {
    double left = 0.0;
    double right = 0.0;
};

// The pan less the keep-out stretches, each side `gap` from an edge or a
// keep-out.
QList<Stretch> stretchesOf(double width, double gap, QList<RoundtableKeepOut> keepOut)
{
    std::sort(keepOut.begin(), keepOut.end(),
              [](const RoundtableKeepOut& a, const RoundtableKeepOut& b) { return a.left < b.left; });
    QList<Stretch> out;
    double left = gap;
    const auto close = [&](double right) {
        if (right > left) {
            out.append(Stretch{left, right});
        }
    };
    for (const RoundtableKeepOut& block : keepOut) {
        if (block.right <= 0.0 || block.left >= width || block.right <= block.left) {
            continue;
        }
        close(std::min(block.left - gap, width - gap));
        left = std::max(left, block.right + gap);
    }
    close(width - gap);
    return out;
}

// How many of `items`, in order, the stretches hold side by side. An item that
// finds no room is passed over, and the next may still fit.
qsizetype itemsThatFit(const QList<Item>& items, const QList<Stretch>& stretches, double gap)
{
    qsizetype placed = 0;
    qsizetype current = 0;
    double used = 0.0;  // of the current stretch, with a gap after each tag in it
    for (const Item& item : items) {
        qsizetype s = current;
        double taken = used;
        while (s < stretches.size() && taken + item.width > stretches.at(s).right - stretches.at(s).left) {
            ++s;
            taken = 0.0;
        }
        if (s < stretches.size()) {
            current = s;
            used = taken + item.width + gap;
            ++placed;
        }
    }
    return placed;
}

// The stretch nearest x that is wide enough for `width`; -1 when none is.
qsizetype nearestStretch(const QList<Stretch>& stretches, double x, double width)
{
    qsizetype best = -1;
    double bestDistance = -1.0;
    for (qsizetype k = 0; k < stretches.size(); ++k) {
        const Stretch& stretch = stretches.at(k);
        if (stretch.right - stretch.left < width) {
            continue;
        }
        const double distance = x < stretch.left ? stretch.left - x : x > stretch.right ? x - stretch.right : 0.0;
        if (bestDistance < 0.0 || distance < bestDistance) {
            best = k;
            bestDistance = distance;
        }
    }
    return best;
}

RoundtableGlyph glyphOfState(const QString& state)
{
    if (state == QLatin1String("talking")) {
        return RoundtableGlyph::Talking;
    }
    if (state == QLatin1String("doubled")) {
        return RoundtableGlyph::Doubled;
    }
    if (state == QLatin1String("unknown")) {
        return RoundtableGlyph::Unknown;
    }
    return RoundtableGlyph::Quiet;
}

QString callsignOf(const QJsonValue& talker)
{
    // The summary lists callsigns; a room view lists {ref, callsign, nth}.
    return talker.isObject() ? talker.toObject().value(QStringLiteral("callsign")).toString()
                             : talker.toString();
}

// The room view's open turn that is yours, when you are transmitting there.
bool youAreTalking(const QJsonObject& room)
{
    for (const QJsonValue& value : room.value(QStringLiteral("now")).toArray()) {
        const QJsonObject turn = value.toObject();
        if (room.value(QStringLiteral("view")).toString() == QLatin1String("frequency")
            && turn.value(QStringLiteral("hz")).toInteger() != room.value(QStringLiteral("hz")).toInteger()) { continue; }
        if (roundtableTurnIsYours(room, turn, true)) {
            return true;
        }
    }
    return false;
}

QString labelOf(RoundtableGlyph glyph, const QJsonArray& talkers)
{
    switch (glyph) {
    case RoundtableGlyph::You:
        return QStringLiteral("You");
    case RoundtableGlyph::Talking:
        if (!talkers.isEmpty() && !callsignOf(talkers.first()).isEmpty()) {
            return callsignOf(talkers.first());
        }
        return QStringLiteral("Unknown");
    case RoundtableGlyph::Doubled:
        return QStringLiteral("Double");
    case RoundtableGlyph::Unknown:
        return QStringLiteral("Unknown");
    default:
        return QStringLiteral("Quiet");
    }
}

// An unknown turn's tag: the station this radio decoded there, else Unknown.
void setUnknownLabel(RoundtableTag& tag, const RoundtableDecodedName& decoded)
{
    tag.label = decoded.isEmpty() ? labelOf(RoundtableGlyph::Unknown, {}) : decoded.callsign;
    tag.decodedMode = decoded.isEmpty() ? QString() : decoded.mode;
}

QString familyOfContext(const QString& context)
{
    return RoundtableModel::isFrequencyContext(context) ? context.mid(10).section(QLatin1Char('-'), 0, 0) : QString();
}

QString personName(const QJsonObject& person)
{
    QString name = person.value(QStringLiteral("callsign")).toString();
    const int nth = person.value(QStringLiteral("nth")).toInt(1);
    if (nth > 1) { name += QStringLiteral(" (%1)").arg(nth); }
    return name;
}

// How far a turn sits from `hz`.
qint64 turnDistance(const QJsonObject& view, const QJsonObject& turn, qint64 hz)
{
    const qint64 turnHz = turn.value(QStringLiteral("hz")).toInteger();
    // A legacy room's turns name no frequency: the room is the frequency.
    if (turnHz <= 0) { return 0; }
    if (turn.value(QStringLiteral("kind")).toString() == QLatin1String("doubled")) {
        // Doubles use the RF room center on the wire. An explicit
        // endpoint or a source-scoped receiver/turn association can
        // connect that authoritative overlap to this exact dial.
        const QString source = turn.value(QStringLiteral("sourceRoom")).toString();
        for (const QJsonValue& endpoint : turn.value(QStringLiteral("talkers")).toArray()) {
            const QJsonObject person = endpoint.toObject();
            if (person.value(QStringLiteral("sourceRoom")).toString() == source
                && person.value(QStringLiteral("hz")).toInteger() == hz) {
                return 0;
            }
        }
        for (const QJsonValue& value : view.value(QStringLiteral("members")).toArray()) {
            const QJsonObject member = value.toObject();
            if (member.value(QStringLiteral("sourceRoom")).toString() == source
                && member.value(QStringLiteral("hz")).toInteger() == hz
                && member.value(QStringLiteral("reading")).toObject().value(QStringLiteral("turn")) == turn.value(QStringLiteral("id"))) {
                return 0;
            }
        }
    }
    return std::llabs(turnHz - hz);
}

struct ChosenTurn {
    QJsonObject turn;
    bool historical = false;
};

// D3: the exact-Hz turn, else the nearest live turn within the window, and on
// a tie the one that started last. Only when no live turn is near, the turn
// that ended last. `scoped` views skip a turn with no source room: its turn id
// means nothing outside one.
ChosenTurn chooseTurn(const QJsonObject& view, qint64 hz, bool scoped)
{
    ChosenTurn chosen;
    qint64 bestDistance = -1;
    qint64 bestStart = 0;
    for (const QJsonValue& value : view.value(QStringLiteral("now")).toArray()) {
        const QJsonObject turn = value.toObject();
        if (turn.value(QStringLiteral("end")).isDouble()
            || (scoped && turn.value(QStringLiteral("sourceRoom")).toString().isEmpty())) {
            continue;
        }
        const qint64 distance = turnDistance(view, turn, hz);
        const qint64 start = turn.value(QStringLiteral("start")).toInteger();
        if (distance > kNearbyHz) { continue; }
        if (bestDistance < 0 || distance < bestDistance || (distance == bestDistance && start > bestStart)) {
            chosen.turn = turn;
            bestDistance = distance;
            bestStart = start;
        }
    }
    if (!chosen.turn.isEmpty()) { return chosen; }
    qint64 newest = -1;
    for (const QJsonValue& value : view.value(QStringLiteral("earlier")).toArray()) {
        const QJsonObject turn = value.toObject();
        if ((scoped && turn.value(QStringLiteral("sourceRoom")).toString().isEmpty())
            || turnDistance(view, turn, hz) > kNearbyHz) {
            continue;
        }
        const qint64 end = turn.value(QStringLiteral("end")).toInteger();
        if (end > newest) {
            chosen.turn = turn;
            chosen.historical = true;
            newest = end;
        }
    }
    return chosen;
}

// Who a turn's talkers are: a live double's current participants, or everyone
// for any other turn. `scoped` is false for a legacy room, whose talkers carry
// no source room to check against.
struct TurnPeople {
    QSet<QString> ids;
    QStringList names;
    QList<qint64> hz;  // each participant's own frequency, where the turn names it
    bool complete = true;
    QString you;
    QString voice;  // of the first talker the turn names a known mode for
};

TurnPeople peopleOf(const QJsonObject& view, const QJsonObject& turn, bool scoped)
{
    TurnPeople people;
    const QString source = turn.value(QStringLiteral("sourceRoom")).toString();
    const QJsonArray talkers = scoped ? roundtableTurnParticipants(view, turn, &people.complete)
                                      : turn.value(QStringLiteral("talkers")).toArray();
    for (const QJsonValue& value : talkers) {
        const QJsonObject talker = value.toObject();
        const QString ref = talker.value(QStringLiteral("ref")).toString();
        const QString name = personName(talker);
        const QString id = talker.value(QStringLiteral("sourceRoom")).toString(source) + QLatin1Char('/')
            + (ref.isEmpty() ? name : ref);
        if (!people.ids.contains(id)) {
            people.ids.insert(id);
            if (!name.isEmpty()) { people.names.append(name); }
            if (people.voice.isEmpty()) {
                people.voice = knownVoiceName(talker.value(QStringLiteral("voice")).toString(),
                                              view.value(QStringLiteral("family")).toString());
            }
            if (talker.value(QStringLiteral("hz")).isDouble()) { people.hz.append(talker.value(QStringLiteral("hz")).toInteger()); }
            // The wire marks you on a member, never on a talker.
            for (const QJsonValue& memberValue : view.value(QStringLiteral("members")).toArray()) {
                const QJsonObject member = memberValue.toObject();
                if (member.value(QStringLiteral("you")).toBool() && !ref.isEmpty()
                    && member.value(QStringLiteral("ref")).toString() == ref
                    && (!scoped || member.value(QStringLiteral("sourceRoom")).toString()
                                       == talker.value(QStringLiteral("sourceRoom")).toString(source))) {
                    people.you = name;
                    break;
                }
            }
        }
    }
    return people;
}

// The listeners with a usable reading of this turn, nearest first. A raw
// overlap sample describes combined RF, never one transmitter.
QList<QJsonObject> turnReporters(const QJsonObject& view, const QJsonObject& turn, const QString& family,
                                 const QSet<QString>& talkerIds, bool historical)
{
    const QString source = turn.value(QStringLiteral("sourceRoom")).toString();
    QList<QJsonObject> reporters;
    for (const QJsonValue& value : view.value(QStringLiteral("members")).toArray()) {
        const QJsonObject member = value.toObject();
        const QString memberSource = member.value(QStringLiteral("sourceRoom")).toString();
        const QString id = memberSource + QLatin1Char('/') + member.value(QStringLiteral("ref")).toString();
        const QJsonObject reading = member.value(QStringLiteral("reading")).toObject();
        const QJsonValue dbmField = reading.value(QStringLiteral("dbm"));
        const double dbm = dbmField.toDouble(-400);
        // Turn ids are local to a source room; they cannot cross that scope.
        if (memberSource == source && !talkerIds.contains(id) && (historical || !member.value(QStringLiteral("keyed")).toBool())
            && (!member.contains(QStringLiteral("family")) || member.value(QStringLiteral("family")).toString() == family)
            && reading.value(QStringLiteral("turn")) == turn.value(QStringLiteral("id"))
            && reading.value(QStringLiteral("present")).toBool() && dbmField.isDouble() && std::isfinite(dbm)
            && dbm >= RoundtableWire::kMinDbm && dbm <= RoundtableWire::kMaxDbm) {
            reporters.append(member);
        }
    }
    std::stable_sort(reporters.begin(), reporters.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const double da = a.value(QStringLiteral("km")).isDouble() ? a.value(QStringLiteral("km")).toDouble() : 1e20;
        const double db = b.value(QStringLiteral("km")).isDouble() ? b.value(QStringLiteral("km")).toDouble() : 1e20;
        return da < db;
    });
    return reporters;
}

// Every station in these summaries, as the directory lists them.
QJsonArray stationsOfRooms(const QJsonArray& rooms)
{
    QJsonArray stations;
    for (const QJsonValue& room : rooms) {
        for (const QJsonValue& station : room.toObject().value(QStringLiteral("stations")).toArray()) {
            stations.append(station);
        }
    }
    return stations;
}

QJsonArray directoryStations(const RoundtableModel* model)
{
    return stationsOfRooms(model->rooms());
}

// The keyed stations within the window, nearest first, each person once however
// many of their slices the directory lists.
QList<QJsonObject> keyedNear(const QJsonArray& stations, qint64 hz, const QString& family)
{
    QList<QJsonObject> keyed;
    QSet<QString> seen;
    for (const QJsonValue& value : stations) {
        const QJsonObject station = value.toObject();
        if (!station.value(QStringLiteral("keyed")).toBool()
            || station.value(QStringLiteral("family")).toString() != family
            || std::llabs(station.value(QStringLiteral("hz")).toInteger() - hz) > kNearbyHz) {
            continue;
        }
        const QString id = station.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
            + station.value(QStringLiteral("ref")).toString();
        if (!seen.contains(id)) {
            seen.insert(id);
            keyed.append(station);
        }
    }
    std::stable_sort(keyed.begin(), keyed.end(), [hz](const QJsonObject& a, const QJsonObject& b) {
        return std::llabs(a.value(QStringLiteral("hz")).toInteger() - hz)
            < std::llabs(b.value(QStringLiteral("hz")).toInteger() - hz);
    });
    return keyed;
}

// What one frequency is by its state in the directory: "doubled", "talking",
// "unknown" or "quiet", with who is keyed.
struct FrequencyTruth {
    QString state = QStringLiteral("quiet");
    QStringList keyed;
    QString voice{};  // the digital voice mode of the one keyed station named
    RoundtableDecodedName decoded{};  // who this radio decoded, while unknown
};

// Who a doubled room's summary is about: who is keyed there now, with their slice
// numbers. Nobody keyed in the directory yet: the summary's talkers carry no slice
// number and may have left, so only those still listed here are named, as the
// directory names them, once per endpoint: two of one callsign keep both (D5).
QStringList doubledRoomNames(const QJsonObject& summary, const QJsonArray& stations, const QStringList& keyed)
{
    if (!keyed.isEmpty()) { return keyed; }
    const QString id = summary.value(QStringLiteral("id")).toString();
    QStringList unnamed;
    for (const QJsonValue& talker : summary.value(QStringLiteral("talkers")).toArray()) {
        unnamed.append(talker.toString());
    }
    QStringList names;
    for (const QJsonValue& stationValue : stations) {
        const QJsonObject station = stationValue.toObject();
        if (station.value(QStringLiteral("sourceRoom")).toString() == id
            && unnamed.removeOne(station.value(QStringLiteral("callsign")).toString())) {
            names.append(personName(station));
        }
    }
    return names;
}

// D1's directory rule, read only from the source rooms this frequency's own
// stations sit in: a double in the room next door says nothing about this one.
// Two keyed stations in one of them are a double; so is a summary that says so,
// which holds while one participant is left (D5).
FrequencyTruth directoryTruth(const QJsonArray& rooms, const QJsonArray& stations, qint64 hz, const QString& family)
{
    QSet<QString> sources;
    QStringList keyedHere;
    QSet<QString> seenHere;
    for (const QJsonValue& value : stations) {
        const QJsonObject station = value.toObject();
        if (station.value(QStringLiteral("hz")).toInteger() != hz
            || station.value(QStringLiteral("family")).toString() != family) {
            continue;
        }
        sources.insert(station.value(QStringLiteral("sourceRoom")).toString());
        const QString id = station.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
            + station.value(QStringLiteral("ref")).toString();
        if (station.value(QStringLiteral("keyed")).toBool() && !seenHere.contains(id)) {
            seenHere.insert(id);
            keyedHere.append(personName(station));
        }
    }
    const QList<QJsonObject> near = keyedNear(stations, hz, family);
    QHash<QString, QStringList> keyedBySource;
    for (const QJsonObject& station : near) {
        const QString source = station.value(QStringLiteral("sourceRoom")).toString();
        if (!source.isEmpty() && sources.contains(source)) { keyedBySource[source].append(personName(station)); }
    }
    for (const QJsonObject& station : near) {
        const QStringList names = keyedBySource.value(station.value(QStringLiteral("sourceRoom")).toString());
        if (names.size() >= 2) { return {QStringLiteral("doubled"), names}; }
    }
    bool unknown = false;
    RoundtableDecodedName decoded;
    for (const QJsonValue& value : rooms) {
        const QJsonObject summary = value.toObject();
        const QString id = summary.value(QStringLiteral("id")).toString();
        if (!sources.contains(id) || (summary.contains(QStringLiteral("family"))
                                      && summary.value(QStringLiteral("family")).toString() != family)) {
            continue;
        }
        const QString state = summary.value(QStringLiteral("state")).toString();
        if (state == QLatin1String("doubled")) {
            return {QStringLiteral("doubled"), doubledRoomNames(summary, stations, keyedBySource.value(id))};
        }
        unknown = unknown || state == QLatin1String("unknown");
        if (decoded.isEmpty()) { decoded = roundtableDecodedName(summary); }
    }
    if (!keyedHere.isEmpty()) { return {QStringLiteral("talking"), keyedHere}; }
    if (unknown) { return {QStringLiteral("unknown"), {}, {}, decoded}; }
    return {};
}

// D3: the turn the stream will bring, for a frequency with no word of its own. A
// keyed station in a room the summary calls doubled is on that double, and so are
// two keyed in one source room, so the card and flag say so from the start rather
// than naming one and then changing their mind. Keyed neighbors in different rooms
// are not a double. Tags never read this: they stay under directoryTruth (D1).
FrequencyTruth nearestKeyedTruth(const QJsonArray& rooms, const QJsonArray& stations, qint64 hz, const QString& family)
{
    const QList<QJsonObject> keyed = keyedNear(stations, hz, family);
    if (keyed.isEmpty()) { return {}; }
    const QString source = keyed.first().value(QStringLiteral("sourceRoom")).toString();
    QStringList inSource;
    for (const QJsonObject& station : keyed) {
        if (station.value(QStringLiteral("sourceRoom")).toString() == source) {
            inSource.append(personName(station));
        }
    }
    if (!source.isEmpty()) {
        for (const QJsonValue& value : rooms) {
            const QJsonObject summary = value.toObject();
            if (summary.value(QStringLiteral("id")).toString() == source
                && summary.value(QStringLiteral("state")).toString() == QLatin1String("doubled")) {
                return {QStringLiteral("doubled"), doubledRoomNames(summary, stations, inSource)};
            }
        }
        if (inSource.size() >= 2) { return {QStringLiteral("doubled"), inSource}; }
    }
    return {QStringLiteral("talking"), QStringList{personName(keyed.first())},
            knownVoiceName(keyed.first().value(QStringLiteral("voice")).toString(), family)};
}

// A read whose stream has not arrived has an empty view of its own: it knows
// nothing yet, and says nothing against the directory.
bool viewIsPending(const QJsonObject& view)
{
    return view.value(QStringLiteral("members")).toArray().isEmpty()
        && view.value(QStringLiteral("now")).toArray().isEmpty();
}

// The view only when it covers this family: another family's view says nothing
// about this frequency.
QJsonObject viewForFamily(const QJsonObject& view, const QString& family)
{
    return view.value(QStringLiteral("family")).toString() == family ? view : QJsonObject();
}

// The view as one tag reads it (D1, D20). A view lists every room of the family
// within 5 kHz: a neighbor's turn belongs on the view and the card (D3), never on
// this tag, whose own turns are those on its exact frequency or in its stations'
// source rooms.
QJsonObject viewOfTag(const QJsonObject& view, const RoundtableTag& tag)
{
    if (view.isEmpty()) { return view; }
    QSet<QString> sources;
    for (const QJsonValue& station : tag.stations) {
        sources.insert(station.toObject().value(QStringLiteral("sourceRoom")).toString());
    }
    QJsonObject own = view;
    for (const QString& list : {QStringLiteral("now"), QStringLiteral("earlier")}) {
        QJsonArray kept;
        for (const QJsonValue& value : view.value(list).toArray()) {
            const QJsonObject turn = value.toObject();
            if (sources.contains(turn.value(QStringLiteral("sourceRoom")).toString())
                || turnDistance(view, turn, tag.hz) == 0) {
                kept.append(value);
            }
        }
        own.insert(list, kept);
    }
    return own;
}

// What one frequency is now: its open turn when a view knows, otherwise what the
// directory knows.
FrequencyTruth frequencyTruth(const QJsonObject& view, const QJsonArray& rooms, const QJsonArray& stations, qint64 hz,
                              const QString& family)
{
    const QJsonObject known = viewForFamily(view, family);
    const ChosenTurn chosen = known.isEmpty() ? ChosenTurn() : chooseTurn(known, hz, true);
    if (chosen.turn.isEmpty() && viewIsPending(known)) {
        return directoryTruth(rooms, stations, hz, family);
    }
    if (chosen.turn.isEmpty() || chosen.historical) { return {}; }
    const QString kind = chosen.turn.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("unknown")) {
        return {QStringLiteral("unknown"), {}, {}, roundtableDecodedName(chosen.turn)};
    }
    return {kind == QLatin1String("doubled") ? QStringLiteral("doubled") : QStringLiteral("talking"),
            peopleOf(known, chosen.turn, true).names};
}

// sourceRoom/ref, as the people and the readings are told apart.
QString stationId(const QJsonObject& person)
{
    return person.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
        + person.value(QStringLiteral("ref")).toString();
}

// The order the line and the view give the stations: by callsign, you last. The
// server's member order is not promised to hold, and a report must never move a place.
bool stationBefore(const RoundtableCardPerson& a, const RoundtableCardPerson& b)
{
    if (a.you != b.you) { return b.you; }
    const int byName = QString::compare(a.name, b.name, Qt::CaseInsensitive);
    if (byName != 0) { return byName < 0; }
    return a.id < b.id;
}

// One reading place per station on the frequency, in onFrequency's order: its
// reading when it has one of this turn, else its callsign with no reading. A
// reading from a station the list does not hold keeps a place after them. So the
// places follow who is on the frequency, never who has reported.
void stationPlaces(RoundtableCardModel& card)
{
    QVector<RoundtableCardRow> readings = card.rows;
    QVector<RoundtableCardRow> places;
    places.reserve(card.onFrequency.size() + readings.size());
    for (const RoundtableCardPerson& person : std::as_const(card.onFrequency)) {
        const auto found = std::find_if(readings.begin(), readings.end(), [&person](const RoundtableCardRow& row) {
            return !person.id.isEmpty() && row.id == person.id;
        });
        if (found != readings.end()) {
            places.append(*found);
            readings.erase(found);
            continue;
        }
        RoundtableCardRow empty;
        empty.call = person.name;
        empty.you = person.you;
        empty.id = person.id;
        empty.reported = false;
        empty.dbm = kMeterFloorDbm;
        empty.peakDbm = kMeterFloorDbm;
        places.append(empty);
    }
    std::stable_sort(readings.begin(), readings.end(), [](const RoundtableCardRow& a, const RoundtableCardRow& b) {
        return QString::compare(a.call, b.call, Qt::CaseInsensitive) < 0;
    });
    places += readings;
    card.rows = places;
}

} // namespace

RoundtableDecodedName roundtableDecodedName(const QJsonObject& turnOrSummary)
{
    const QLatin1String unknown("unknown");
    if (turnOrSummary.value(QStringLiteral("kind")).toString() != unknown
        && turnOrSummary.value(QStringLiteral("state")).toString() != unknown) {
        return {};
    }
    const QJsonObject decoded = turnOrSummary.value(QStringLiteral("decoded")).toObject();
    const QString callsign = decoded.value(QStringLiteral("callsign")).toString();
    if (callsign.isEmpty()) { return {}; }
    return {callsign, decoded.value(QStringLiteral("mode")).toString()};
}

QString roundtableDecodedNoteText()
{
    return QStringLiteral("Decoded by your radio \u00b7 not on Roundtable");
}

QString roundtableDecodedSpokenText(const RoundtableDecodedName& name)
{
    QStringList parts{name.callsign};
    if (!name.mode.isEmpty()) { parts.append(name.mode); }
    parts.append(QStringLiteral("decoded by your radio"));
    return parts.join(QStringLiteral(", "));
}

double roundtableMeterFraction(double dbm)
{
    return std::clamp((dbm - kMeterFloorDbm) / kMeterSpanDb, 0.0, 1.0);
}

double RoundtablePeakTracker::update(const QString& sourceRoom, const QString& ref, qint64 turnId, double dbm, qint64 nowMs)
{
    auto room = m_rooms.find(sourceRoom);
    if (room != m_rooms.end()) {
        const auto held = room.value().find(ref);
        if (held != room.value().end()) {
            Held& entry = held.value();
            if (entry.turnId == turnId) {
                const double elapsedSeconds = static_cast<double>(std::max<qint64>(0, nowMs - entry.atMs)) / 1000.0;
                entry.peakDbm = std::max(entry.peakDbm - kPeakFallDbPerSecond * elapsedSeconds, dbm);
            } else {
                entry.turnId = turnId;
                entry.peakDbm = dbm;
            }
            entry.atMs = nowMs;
            return entry.peakDbm;
        }
    }
    if (m_entries >= kPeakTrackerMaxEntries) {
        m_rooms.clear();
        m_entries = 0;
    }
    m_rooms[sourceRoom].insert(ref, Held{turnId, dbm, nowMs});
    ++m_entries;
    return dbm;
}

bool roundtableTuneWritesNothing(qint64 hz, const QString& family, qint64 sliceHz, const QString& sliceFamily)
{
    // FreeDV moves the frequency only: which FreeDV mode is the operator's.
    return hz == sliceHz
        && (family == sliceFamily || family == QLatin1String("fdvu") || family == QLatin1String("fdvl"));
}

bool roundtableIsDouble(const QJsonObject& view, const QJsonArray& rooms, qint64 hz, const QString& family)
{
    return frequencyTruth(view, rooms, stationsOfRooms(rooms), hz, family).state == QLatin1String("doubled");
}

RoundtableCardModel roundtableCardModelFor(const RoundtableModel* model, const QList<int>& sliceIds,
                                           const QString& activeContext, quint64 hz, RoundtablePeakTracker* peaks)
{
    using Kind = RoundtableCardModel::Kind;
    using LinkState = RoundtableModel::LinkState;
    RoundtableCardModel card;
    card.hz = hz;
    if (model == nullptr) { return card; }
    const qint64 now = RoundtableModel::nowMs();
    const qint64 dial = static_cast<qint64>(hz);

    // D7: a dropped link freezes, and says which way it dropped.
    const LinkState link = model->linkState();
    card.frozen = roundtableTagDisplayFor(model) == RoundtableTagDisplay::Frozen;
    QString linkNote;
    if (link == LinkState::Reconnecting) {
        linkNote = QStringLiteral("Reconnecting");
    } else if (link == LinkState::Offline) {
        linkNote = model->linkSince() > 0
            ? QStringLiteral("Offline since %1 UTC")
                  .arg(QDateTime::fromMSecsSinceEpoch(model->linkSince(), QTimeZone::utc()).toString(QStringLiteral("HH:mm")))
            : QStringLiteral("Offline");
    } else if (link == LinkState::Hidden) {
        linkNote = QStringLiteral("You are hidden");
    }
    card.note = linkNote;

    // A frequency card reads its own context; a legacy room card reads the
    // room the first of this station's slices sits in.
    QString context = activeContext;
    for (int sliceId : sliceIds) {
        if (!context.isEmpty()) { break; }
        context = model->sliceRoomId(sliceId);
    }
    if (context.isEmpty()) { return card; }
    const bool scoped = RoundtableModel::isFrequencyContext(context);
    QJsonObject view = model->room(context);
    const QString family = scoped ? familyOfContext(context) : view.value(QStringLiteral("family")).toString();
    view = viewForFamily(view, family);
    card.digital = isDigitalVoiceFamily(family);
    const QJsonArray stations = scoped ? directoryStations(model) : QJsonArray();

    QSet<QString> seenPeople;
    for (const QJsonValue& value : stations) {
        const QJsonObject station = value.toObject();
        if (station.value(QStringLiteral("hz")).toInteger() != dial
            || station.value(QStringLiteral("family")).toString() != family) {
            continue;
        }
        const QString id = station.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
            + station.value(QStringLiteral("ref")).toString();
        if (!seenPeople.contains(id)) {
            seenPeople.insert(id);
            card.people.append(personName(station));
        }
    }

    // A view's list: each station against the viewed frequency (D22). Until the
    // stream arrives the directory says who is nearby, as the server's members do.
    const QJsonArray members = view.value(QStringLiteral("members")).toArray();
    const QJsonArray& listed = members.isEmpty() ? stations : members;
    QSet<QString> seenListed;
    for (const QJsonValue& value : listed) {
        const QJsonObject person = value.toObject();
        const qint64 personHz = person.value(QStringLiteral("hz")).toInteger(dial);
        if (std::abs(personHz - dial) > kNearbyHz
            || (person.contains(QStringLiteral("family")) && person.value(QStringLiteral("family")).toString() != family)) {
            continue;
        }
        const QString id = stationId(person);
        if (!seenListed.contains(id)) {
            seenListed.insert(id);
            card.onFrequency.append(RoundtableCardPerson{personName(person), person.value(QStringLiteral("keyed")).toBool(),
                                                         person.value(QStringLiteral("you")).toBool(), personHz - dial, id,
                                                         knownVoiceName(person.value(QStringLiteral("voice")).toString(), family)});
        }
    }
    std::stable_sort(card.onFrequency.begin(), card.onFrequency.end(), stationBefore);

    const ChosenTurn chosen = view.isEmpty() ? ChosenTurn() : chooseTurn(view, dial, scoped);
    if (chosen.turn.isEmpty()) {
        // Known only from the directory (D1): who is keyed, with no readings. A
        // read whose stream has not arrived has an empty view of its own.
        if (viewIsPending(view)) {
            const FrequencyTruth truth = directoryTruth(model->rooms(), stations, dial, family);
            if (truth.state == QLatin1String("doubled")) {
                card.kind = Kind::Double;
                card.keyed = truth.keyed;
            } else if (truth.state == QLatin1String("unknown")) {
                card.kind = Kind::Unknown;
                card.decoded = truth.decoded;
            } else {
                const FrequencyTruth nearest = nearestKeyedTruth(model->rooms(), stations, dial, family);
                if (nearest.state == QLatin1String("doubled")) {
                    card.kind = Kind::Double;
                    card.keyed = nearest.keyed;
                } else if (nearest.state == QLatin1String("talking")) {
                    card.kind = Kind::Talking;
                    card.keyed = nearest.keyed;
                    card.voice = nearest.voice;
                }
            }
        }
        stationPlaces(card);
        return card;
    }

    const QJsonObject& turn = chosen.turn;
    const bool doubled = turn.value(QStringLiteral("kind")).toString() == QLatin1String("doubled");
    const TurnPeople people = peopleOf(view, turn, scoped);
    card.keyed = people.names;
    card.keyedYou = people.you;
    card.decoded = roundtableDecodedName(turn);
    // A single talker's member flag can lag the turn (logs of 2026-12-17).
    // On unkey the server marks the turn ending until a VOX rekey or timeout.
    // Doubles retain departed talkers, so only the member flags say who is
    // still keyed (roundtable/server/nereus_roundtable/turns.py, _key and _unkey).
    if (!chosen.historical && turn.value(QStringLiteral("kind")).toString() == QLatin1String("talking")
        && !turn.value(QStringLiteral("ending")).toBool()) {
        for (RoundtableCardPerson& person : card.onFrequency) {
            if (people.ids.contains(person.id)) { person.keyed = true; }
        }
    }
    // The one talker's mode: as its turn says, else as the station itself does.
    if (!doubled && turn.value(QStringLiteral("kind")).toString() != QLatin1String("unknown")) {
        card.voice = people.voice;
        for (const RoundtableCardPerson& person : std::as_const(card.onFrequency)) {
            if (card.voice.isEmpty() && people.ids.contains(person.id)) { card.voice = person.voice; }
        }
    }
    const qint64 start = turn.value(QStringLiteral("start")).toInteger();
    if (chosen.historical) {
        card.kind = doubled ? Kind::LastDouble : Kind::LastTalker;
        card.endedAgoMs = std::max<qint64>(0, now - turn.value(QStringLiteral("end")).toInteger());
    } else {
        if (doubled) {
            card.kind = Kind::Double;
        } else if (roundtableTurnIsYours(view, turn, true)) {
            card.kind = Kind::You;
        } else if (turn.value(QStringLiteral("kind")).toString() == QLatin1String("unknown") || people.names.isEmpty()) {
            card.kind = Kind::Unknown;
            card.keyed.clear();
        } else {
            card.kind = Kind::Talking;
        }
        // The clock stops where the link dropped: past that nothing is known.
        const qint64 clockEnd = card.frozen && model->linkSince() > 0 ? model->linkSince() : now;
        card.clockMs = std::max<qint64>(0, clockEnd - start);
        // A double's turn hz is its room's center: Tune goes to who is on it.
        const qint64 turnHz = turn.value(QStringLiteral("hz")).toInteger();
        card.liveHz = turnHz > 0 ? turnHz : dial;
        if (doubled && !people.hz.isEmpty()) {
            card.liveHz = *std::min_element(people.hz.cbegin(), people.hz.cend(), [dial](qint64 a, qint64 b) {
                return std::llabs(a - dial) < std::llabs(b - dial);
            });
        }
    }

    // D4: the remaining talker's new turn says the double just ended. Its rows
    // come only from readings of this turn, so none carry over. A link note
    // takes the one line while the link is not live.
    if (!chosen.historical && !doubled && linkNote.isEmpty()) {
        qint64 newestEnd = -1;
        for (const QJsonValue& value : view.value(QStringLiteral("earlier")).toArray()) {
            const QJsonObject earlier = value.toObject();
            if (earlier.value(QStringLiteral("kind")).toString() == QLatin1String("doubled")
                && earlier.value(QStringLiteral("sourceRoom")) == turn.value(QStringLiteral("sourceRoom"))
                && turnDistance(view, earlier, dial) <= kNearbyHz) {
                newestEnd = std::max(newestEnd, earlier.value(QStringLiteral("end")).toInteger());
            }
        }
        const qint64 ago = std::max<qint64>(0, now - newestEnd);
        if (newestEnd >= 0 && ago < kDoubleEndedNoteMs) {
            card.note = QStringLiteral("Double ended %1s ago").arg(ago / 1000);
        }
    }

    // D2, D9, D12, D13: present listeners, never a transmitter; combined RF has
    // no path; a tick only on a fresh reading of a live turn on a live link.
    const qint64 turnId = turn.value(QStringLiteral("id")).toInteger();
    const bool ticks = peaks != nullptr && !chosen.historical && !card.frozen;
    for (const QJsonObject& member : turnReporters(view, turn, family, people.ids, chosen.historical)) {
        const QJsonObject reading = member.value(QStringLiteral("reading")).toObject();
        RoundtableCardRow row;
        row.call = personName(member);
        row.id = stationId(member);
        row.dbm = reading.value(QStringLiteral("dbm")).toDouble();
        row.ageMs = std::max<qint64>(0, now - reading.value(QStringLiteral("t")).toInteger());
        row.offsetHz = member.value(QStringLiteral("offsetHz")).toInt();
        row.you = member.value(QStringLiteral("you")).toBool();
        row.old = row.ageMs > kOldReadingMs;
        row.peakDbm = row.dbm;
        if (!doubled) {
            // As the panel: a reading's own path first, then the member's.
            const QJsonValue km = reading.contains(QStringLiteral("km")) ? reading.value(QStringLiteral("km"))
                                                                         : member.value(QStringLiteral("km"));
            const QJsonValue bearing = reading.contains(QStringLiteral("bearingDeg"))
                ? reading.value(QStringLiteral("bearingDeg")) : member.value(QStringLiteral("bearingDeg"));
            if (km.isDouble()) { row.km = qRound(km.toDouble()); }
            if (bearing.isDouble()) { row.bearingDeg = bearing.toInt(); }
        }
        if (ticks) {
            row.peakDbm = peaks->update(member.value(QStringLiteral("sourceRoom")).toString(),
                                        member.value(QStringLiteral("ref")).toString(), turnId, row.dbm, now);
            row.hasPeak = !row.old;
        }
        card.rows.append(row);
    }
    stationPlaces(card);
    return card;
}

bool roundtableTurnIsYours(const QJsonObject& room, const QJsonObject& turn, bool open)
{
    if (turn.isEmpty() || turn.value(QStringLiteral("kind")).toString() == QLatin1String("doubled")) {
        return false;
    }
    const bool frequency = room.value(QStringLiteral("view")).toString() == QLatin1String("frequency");
    const QString roomId = room.value(QStringLiteral("id")).toString();
    const QString turnSource = turn.value(QStringLiteral("sourceRoom")).toString();
    bool legacyKeyed = false;
    for (const QJsonValue& value : room.value(QStringLiteral("members")).toArray()) {
        const QJsonObject you = value.toObject();
        const QString ref = you.value(QStringLiteral("ref")).toString();
        const QString source = you.value(QStringLiteral("sourceRoom")).toString();
        if (!you.value(QStringLiteral("you")).toBool() || ref.isEmpty()) { continue; }
        for (const QJsonValue& value : turn.value(QStringLiteral("talkers")).toArray()) {
            const QJsonObject talker = value.toObject();
            const QString talkerSource = talker.value(QStringLiteral("sourceRoom")).toString();
            if (talker.value(QStringLiteral("ref")).toString() == ref && talkerSource == source
                && (!frequency || !source.isEmpty())) {
                return true;
            }
        }
        // An old single RF room may not have named its on-air talker yet.
        // That fallback never crosses an explicit room boundary and is never
        // used by a neighborhood containing independent simultaneous turns.
        if (!frequency && (source.isEmpty() || source == roomId)
            && (turnSource.isEmpty() || turnSource == roomId) && you.value(QStringLiteral("keyed")).toBool()) {
            legacyKeyed = true;
        }
    }
    return open && legacyKeyed;
}

QList<RoundtableTagPlacement> layoutRoundtableTags(const QList<RoundtableTag>& tags, double hzPerPixel,
                                                   qint64 leftHz, double width, double tagWidth,
                                                   double gap)
{
    return layoutRoundtableTags(tags, hzPerPixel, leftHz, width, tagWidth, gap, {});
}

QList<RoundtableTagPlacement> layoutRoundtableTags(const QList<RoundtableTag>& tags, double hzPerPixel,
                                                   qint64 leftHz, double width, double tagWidth,
                                                   double gap, const QList<RoundtableKeepOut>& keepOut)
{
    QList<RoundtableTagPlacement> out;
    if (!(hzPerPixel > 0.0) || !(width > 0.0) || !(tagWidth > 0.0)) {
        return out;
    }
    gap = std::max(0.0, gap);

    QList<Visible> visible;
    for (const RoundtableTag& tag : tags) {
        const double x = static_cast<double>(tag.hz - leftHz) / hzPerPixel;
        if (x < 0.0 || x > width) {
            continue;
        }
        visible.append(Visible{x, tag.hz, tag.roomId, tag.mine || tag.active || tag.mentionsMe, tag.active,
                               tag.width > 0.0 ? tag.width : tagWidth});
    }
    std::stable_sort(visible.begin(), visible.end(), [](const Visible& a, const Visible& b) {
        return a.hz != b.hz ? a.hz < b.hz : a.roomId < b.roomId;
    });

    const QList<Stretch> stretches = stretchesOf(width, gap, keepOut);
    if (stretches.isEmpty()) {
        return out;
    }
    // A tag wider than every stretch has no clear spot, and is left off.
    double roomiest = 0.0;
    for (const Stretch& stretch : stretches) {
        roomiest = std::max(roomiest, stretch.right - stretch.left);
    }
    visible.removeIf([roomiest](const Visible& tag) { return tag.width > roomiest; });

    // First only the groups that cannot move aside fold. If the tags still
    // don't fit across the pan, every overlapping group folds, and then the
    // groups reach further each round until they fit or span the pan.
    double widest = tagWidth;
    for (const Visible& tag : std::as_const(visible)) {
        widest = std::max(widest, tag.width);
    }
    double reach = widest + gap;
    bool forceFold = false;
    QList<Item> items;
    for (;;) {
        items = groupTags(visible, tagWidth, gap, reach, forceFold);
        if (itemsThatFit(items, stretches, gap) == items.size() || reach > width) {
            break;
        }
        if (!forceFold) {
            forceFold = true;
        } else {
            reach *= 1.5;
        }
    }

    // A narrow free strip can hold fewer items than the pinned tags plus
    // folds. Discard unpinned items first so an earlier geometric fold cannot
    // consume the selected cochannel's only slot.
    const auto pinned = [&](const Item& item) {
        return std::any_of(visible.cbegin(), visible.cend(), [&](const Visible& tag) {
            return tag.pinned && item.roomIds.contains(tag.roomId);
        });
    };
    while (itemsThatFit(items, stretches, gap) < items.size()) {
        auto removable = std::find_if(items.rbegin(), items.rend(), [&](const Item& item) { return !pinned(item); });
        if (removable == items.rend()) {
            removable = std::find_if(items.rbegin(), items.rend(), [&](const Item& item) {
                return std::none_of(visible.cbegin(), visible.cend(), [&](const Visible& tag) {
                    return tag.active && item.roomIds.contains(tag.roomId);
                });
            });
        }
        if (removable == items.rend()) { break; }
        items.erase(std::next(removable).base());
    }

    // Each tag to the stretch nearest its frequency that still has room,
    // keeping their order: a stretch already passed is not gone back to.
    // Tags that find no room are left out (only when even the widest folds
    // do not fit, a narrow pan).
    QList<QList<qsizetype>> byStretch(stretches.size());
    QList<double> used(stretches.size(), 0.0);
    qsizetype current = 0;
    for (qsizetype k = 0; k < items.size(); ++k) {
        const double itemWidth = items.at(k).width;
        const qsizetype nearest = nearestStretch(stretches, items.at(k).x, itemWidth);
        if (nearest < 0) {
            continue;
        }
        qsizetype target = std::max(nearest, current);
        while (target < stretches.size()
               && used.at(target) + itemWidth > stretches.at(target).right - stretches.at(target).left) {
            ++target;
        }
        if (target >= stretches.size()) {
            continue;
        }
        byStretch[target].append(k);
        used[target] += itemWidth + gap;
        current = target;
    }

    // Within a stretch, side by side, as near their frequencies as the
    // space allows: pushed right off its left edge and their left
    // neighbors, then back left off its right edge and their right
    // neighbors.
    for (qsizetype s = 0; s < stretches.size(); ++s) {
        const QList<qsizetype>& members = byStretch.at(s);
        QList<double> lefts;
        double edge = stretches.at(s).left;
        for (qsizetype k : members) {
            const double left = std::max(items.at(k).x - items.at(k).width / 2.0, edge);
            lefts.append(left);
            edge = left + items.at(k).width + gap;
        }
        edge = stretches.at(s).right;
        for (qsizetype m = members.size() - 1; m >= 0; --m) {
            lefts[m] = std::min(lefts.at(m), edge - items.at(members.at(m)).width);
            edge = lefts.at(m) - gap;
        }
        for (qsizetype m = 0; m < members.size(); ++m) {
            const Item& item = items.at(members.at(m));
            out.append(RoundtableTagPlacement{QRectF(lefts.at(m), 0.0, item.width, 0.0), item.roomIds,
                                              item.folded});
        }
    }
    return out;
}

// The mockup's sText: S1 to S9, then S9 +N.
QString roundtableSUnitText(double dbm)
{
    const int over = static_cast<int>(std::lround(dbm - kS9Dbm));
    if (over < 1) {
        const int units = static_cast<int>(std::lround(9.0 - (kS9Dbm - dbm) / kDbPerSUnit));
        return QStringLiteral("S%1").arg(std::clamp(units, 0, 9));
    }
    return QStringLiteral("S9 +%1").arg(over);
}

QString roundtableRoomStructureSignature(QJsonObject room)
{
    QJsonArray members;
    for (const QJsonValue& value : room.value(QStringLiteral("members")).toArray()) {
        QJsonObject member = value.toObject();
        if (member.value(QStringLiteral("reading")).isObject()) {
            QJsonObject reading = member.value(QStringLiteral("reading")).toObject();
            for (const QString& field : {QStringLiteral("dbm"), QStringLiteral("t"), QStringLiteral("km"), QStringLiteral("bearingDeg")}) {
                reading.remove(field);
            }
            member.insert(QStringLiteral("reading"), reading);
        }
        member.remove(QStringLiteral("km"));
        member.remove(QStringLiteral("bearingDeg"));
        members.append(member);
    }
    room.insert(QStringLiteral("members"), members);
    return QString::fromUtf8(QJsonDocument(room).toJson(QJsonDocument::Compact));
}

QJsonArray roundtableTurnParticipants(const QJsonObject& view, const QJsonObject& turn, bool* identitiesComplete)
{
    const QString source = turn.value(QStringLiteral("sourceRoom")).toString();
    const bool liveDouble = turn.value(QStringLiteral("kind")).toString() == QLatin1String("doubled")
        && !turn.value(QStringLiteral("end")).isDouble();
    bool complete = true;
    QJsonArray participants;
    for (const QJsonValue& value : turn.value(QStringLiteral("talkers")).toArray()) {
        const QJsonObject person = value.toObject();
        const QString personSource = person.value(QStringLiteral("sourceRoom")).toString(source);
        if (!source.isEmpty() && personSource != source) { complete = false; continue; }
        bool stillKeyed = !liveDouble;
        bool currentKnown = !liveDouble;
        const QString ref = person.value(QStringLiteral("ref")).toString();
        if (liveDouble && !source.isEmpty() && !ref.isEmpty()) {
            for (const QJsonValue& current : view.value(QStringLiteral("members")).toArray()) {
                const QJsonObject member = current.toObject();
                if (member.value(QStringLiteral("sourceRoom")).toString() == personSource
                    && member.value(QStringLiteral("ref")).isString()
                    && member.value(QStringLiteral("ref")).toString() == ref
                    && member.value(QStringLiteral("keyed")).isBool()) {
                    currentKnown = true;
                    stillKeyed = member.value(QStringLiteral("keyed")).toBool();
                    break;
                }
            }
        }
        complete = complete && currentKnown;
        if (stillKeyed) { participants.append(person); }
    }
    if (liveDouble && participants.size() < 2) { complete = false; }
    if (identitiesComplete) { *identitiesComplete = complete; }
    return participants;
}

QStringList roundtableTagReportLines(const RoundtableTag& tag, const QJsonObject& view, qint64 nowMs)
{
    const QString family = tag.roomId.startsWith(QLatin1String("frequency:"))
        ? tag.roomId.mid(10).section(QLatin1Char('-'), 0, 0)
        : (tag.stations.isEmpty() ? QJsonObject() : tag.stations.first().toObject()).value(QStringLiteral("family")).toString();
    if (family.isEmpty() || view.value(QStringLiteral("family")).toString() != family) { return {}; }
    // D3: the exact turn, else the nearest live one. A live turn is never
    // captioned as past (D6).
    const ChosenTurn found = chooseTurn(view, tag.hz, true);
    const QJsonObject& chosen = found.turn;
    const bool historical = found.historical;
    if (chosen.isEmpty()) { return {}; }
    const QString kind = chosen.value(QStringLiteral("kind")).toString();
    const bool doubled = kind == QLatin1String("doubled");
    const TurnPeople people = peopleOf(view, chosen, true);
    const bool identitiesComplete = people.complete;
    const QSet<QString>& talkerIds = people.ids;
    const QStringList& names = people.names;
    QString heading = historical ? QStringLiteral("Last unknown signal") : QStringLiteral("Unknown signal");
    if (const RoundtableDecodedName decoded = roundtableDecodedName(chosen); !decoded.isEmpty()) {
        heading = (historical ? QStringLiteral("Last talker: ") : QStringLiteral("Talking: ")) + decoded.callsign;
    }
    if (doubled) {
        const QString label = historical ? QStringLiteral("Last double") : QStringLiteral("Double");
        if (!historical && !identitiesComplete) {
            heading = names.isEmpty() ? QStringLiteral("Double · keyed identities unavailable")
                : QStringLiteral("Double · identities updating: ") + names.join(QStringLiteral(" + "));
        } else {
            heading = label + (talkerIds.size() > 2 ? QStringLiteral(" (%1)").arg(talkerIds.size()) : QString())
                + (names.isEmpty() ? QStringLiteral(" · identities unknown") : QStringLiteral(": ") + names.join(QStringLiteral(" + ")));
        }
    } else if (kind != QLatin1String("unknown")) {
        if (talkerIds.size() != 1 || names.size() != 1) {
            heading = historical ? QStringLiteral("Last unattributed signal") : QStringLiteral("Unattributed signal");
        } else {
            heading = (historical ? QStringLiteral("Last talker: ") : QStringLiteral("Talking: ")) + names.first();
        }
    }
    const QList<QJsonObject> reporters = turnReporters(view, chosen, family, talkerIds, historical);
    const QString format = AppSettings::instance().value(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("dBm")).toString();
    const QString unit = format == QLatin1String("S-units") ? QStringLiteral("S-units")
        : format == QLatin1String("Both") ? QStringLiteral("S / dBm") : QStringLiteral("dBm");
    QStringList lines{heading};
    if (!reporters.isEmpty()) {
        lines.append((doubled ? QStringLiteral("Combined RF · Heard by · ") : QStringLiteral("Heard by     "))
            + unit + (doubled ? QStringLiteral(" · Age") : QStringLiteral("    Age")));
    } else {
        lines.append(doubled ? QStringLiteral("Combined RF · No matching reports") : QStringLiteral("No matching reports"));
    }
    for (const QJsonObject& member : std::as_const(reporters)) {
        const QJsonObject reading = member.value(QStringLiteral("reading")).toObject();
        const double dbm = reading.value(QStringLiteral("dbm")).toDouble();
        const qint64 ageMs = std::max<qint64>(0, nowMs - reading.value(QStringLiteral("t")).toInteger());
        const qint64 seconds = ageMs / 1000;
        QString age = seconds < 60 ? QStringLiteral("%1s").arg(seconds)
            : seconds < 3600 ? QStringLiteral("%1m").arg(seconds / 60) : QStringLiteral("%1h").arg(seconds / 3600);
        if (ageMs > kOldReadingMs) { age += QStringLiteral(" stale"); }
        const QString dbmText = QString::number(qRound(dbm));
        const QString signal = format == QLatin1String("S-units") ? roundtableSUnitText(dbm)
            : format == QLatin1String("Both") ? roundtableSUnitText(dbm) + QStringLiteral(" / ") + dbmText : dbmText;
        lines.append(QStringLiteral("%1  %2  %3").arg(personName(member), signal, age));
    }
    lines.append(QStringLiteral("Open details"));
    return lines;
}

QList<RoundtableTag> roundtableTagsFor(const RoundtableModel* model, const QList<int>& sliceIds, const QString& activeContext)
{
    QList<RoundtableTag> out;
    if (model == nullptr) {
        return out;
    }
    if (model->frequencyAvailable()) {
        QHash<QString, int> cochannel;
        const QJsonArray summaries = model->rooms();
        const QJsonArray directory = stationsOfRooms(summaries);
        for (const QJsonValue& roomValue : summaries) {
            const QJsonObject summary = roomValue.toObject();
            for (const QJsonValue& value : summary.value(QStringLiteral("stations")).toArray()) {
                QJsonObject station = value.toObject();
                const qint64 hz = station.value(QStringLiteral("hz")).toInteger();
                const QString family = station.value(QStringLiteral("family")).toString();
                if (hz <= 0 || family.isEmpty()) {
                    continue;
                }
                const QString context = RoundtableModel::frequencyContextId(hz, family);
                if (!cochannel.contains(context)) {
                    RoundtableTag tag;
                    tag.roomId = context;
                    tag.hz = hz;
                    cochannel.insert(context, out.size());
                    out.append(tag);
                }
                RoundtableTag& tag = out[cochannel.value(context)];
                const QString identity = station.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
                    + station.value(QStringLiteral("ref")).toString();
                bool duplicate = false;
                for (qsizetype index = 0; index < tag.stations.size(); ++index) {
                    QJsonObject previous = tag.stations.at(index).toObject();
                    if (previous.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/')
                        + previous.value(QStringLiteral("ref")).toString() == identity) {
                        previous.insert(QStringLiteral("keyed"), previous.value(QStringLiteral("keyed")).toBool()
                                        || station.value(QStringLiteral("keyed")).toBool());
                        tag.stations[index] = previous;
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate) { tag.stations.append(station); }
                tag.members = tag.stations.size();
                const QString call = station.value(QStringLiteral("callsign")).toString();
                const int nth = station.value(QStringLiteral("nth")).toInt(1);
                const QString label = nth > 1 ? QStringLiteral("%1 (%2)").arg(call).arg(nth) : call;
                if (tag.label.isEmpty()) {
                    tag.label = label;
                }
                if (station.value(QStringLiteral("keyed")).toBool()) {
                    tag.state = static_cast<int>(RoundtableGlyph::Talking);
                    // The tag names who is talking, not who joined first.
                    if (tag.keyed.isEmpty()) { tag.label = label; }
                    if (!tag.keyed.contains(label)) { tag.keyed.append(label); }
                }
                const bool own = station.value(QStringLiteral("you")).toBool();
                tag.mine = tag.mine || own;
                tag.mentionsMe = model->mentionCount(context) > 0;
            }
        }
        if (!activeContext.isEmpty() && !cochannel.contains(activeContext)) {
            RoundtableTag active;
            active.roomId = activeContext;
            active.hz = activeContext.mid(10).section(QLatin1Char('-'), 1).toLongLong();
            active.active = true;
            active.reportLines = roundtableTagReportLines(active, model->room(activeContext), RoundtableModel::nowMs());
            if (!active.reportLines.isEmpty()) { out.append(active); }
        }
        for (RoundtableTag& tag : out) {
            const QString family = familyOfContext(tag.roomId);
            const QJsonObject ownView = viewOfTag(viewForFamily(model->room(tag.roomId), family), tag);
            // D1, for every frequency, not only the active one.
            const FrequencyTruth truth = frequencyTruth(ownView, summaries, directory, tag.hz, family);
            if (truth.state == QLatin1String("doubled")) {
                tag.state = static_cast<int>(RoundtableGlyph::Doubled);
                tag.label = QStringLiteral("Double");
                tag.keyed = truth.keyed;
            } else if (truth.state == QLatin1String("unknown")) {
                // D15: amber on every frequency, not only the active one.
                tag.state = static_cast<int>(RoundtableGlyph::Unknown);
                setUnknownLabel(tag, truth.decoded);
                tag.keyed.clear();
            }
            QJsonObject view = model->room(tag.roomId);
            if (view.isEmpty()) { view = model->room(model->readingRoomId()); }
            tag.active = tag.roomId == activeContext;
            if (tag.active) {
                tag.reportLines = roundtableTagReportLines(tag, view, RoundtableModel::nowMs());
                // A dropped link never claims to be live (D7), in the text too.
                if (roundtableTagDisplayFor(model) == RoundtableTagDisplay::Frozen && !tag.reportLines.isEmpty()
                    && tag.reportLines.first().startsWith(QLatin1String("Talking: "))) {
                    tag.reportLines[0].replace(0, 9, QStringLiteral("Last known: "));
                }
                // What the tag says comes from the card, never from the text, and
                // only while the card speaks of this tag's own turn: a card can show
                // a neighbor's within 5 kHz (D3), and the tag then stays as it is.
                const RoundtableCardModel card = roundtableCardModelFor(model, sliceIds, tag.roomId,
                                                                        static_cast<quint64>(tag.hz), nullptr);
                const bool ownQuiet = truth.state == QLatin1String("quiet");
                if (card.kind == RoundtableCardModel::Kind::Double && truth.state == QLatin1String("doubled")) {
                    tag.state = static_cast<int>(RoundtableGlyph::Doubled);
                    tag.label = QStringLiteral("Double");
                    tag.keyed = card.keyed;
                } else if (card.kind == RoundtableCardModel::Kind::Unknown && !ownQuiet) {
                    tag.state = static_cast<int>(RoundtableGlyph::Unknown);
                    setUnknownLabel(tag, card.decoded);
                } else if ((card.kind == RoundtableCardModel::Kind::Talking || card.kind == RoundtableCardModel::Kind::You)
                           && !ownQuiet) {
                    tag.state = static_cast<int>(RoundtableGlyph::Talking);
                }
            }
        }
        std::sort(out.begin(), out.end(), [](const RoundtableTag& a, const RoundtableTag& b) {
            return a.hz == b.hz ? a.roomId < b.roomId : a.hz < b.hz;
        });
        return out;
    }
    QSet<QString> mine;
    for (int sliceId : sliceIds) {
        const QString roomId = model->sliceRoomId(sliceId);
        if (!roomId.isEmpty()) {
            mine.insert(roomId);
        }
    }
    for (const QJsonValue& value : model->rooms()) {
        const QJsonObject summary = value.toObject();
        RoundtableTag tag;
        tag.roomId = summary.value(QStringLiteral("id")).toString();
        tag.hz = summary.value(QStringLiteral("hz")).toInteger();
        if (tag.roomId.isEmpty() || tag.hz <= 0) {
            continue;
        }
        tag.mine = mine.contains(tag.roomId);
        RoundtableGlyph glyph = glyphOfState(summary.value(QStringLiteral("state")).toString());
        // U8: your own turn is cyan, in your slice's room (the room you
        // view, which says which turn is yours).
        if (tag.mine && youAreTalking(model->room(tag.roomId))) {
            glyph = RoundtableGlyph::You;
        }
        tag.state = static_cast<int>(glyph);
        tag.label = labelOf(glyph, summary.value(QStringLiteral("talkers")).toArray());
        if (glyph == RoundtableGlyph::Unknown) { setUnknownLabel(tag, roundtableDecodedName(summary)); }
        tag.members = summary.value(QStringLiteral("members")).toInt();
        tag.mentionsMe = model->mentionCount(tag.roomId) > 0;
        out.append(tag);
    }
    return out;
}

RoundtableTagDisplay roundtableTagDisplayFor(const RoundtableModel* model)
{
    using LinkState = RoundtableModel::LinkState;
    if (model == nullptr || !model->available()) {
        return RoundtableTagDisplay::Hidden;
    }
    switch (model->linkState()) {
    case LinkState::Off:
    case LinkState::Connecting:
        return RoundtableTagDisplay::Hidden;
    case LinkState::Reconnecting:
    case LinkState::Offline:
        // A dropped link never claims to be live (overlay design D7).
        return RoundtableTagDisplay::Frozen;
    case LinkState::Hidden:
        // You still see everything (D21), the marking dimmed.
        return RoundtableTagDisplay::Dimmed;
    case LinkState::Live:
        return RoundtableTagDisplay::Live;
    }
    return RoundtableTagDisplay::Hidden;
}

bool roundtableStripShownFor(const RoundtableModel* model)
{
    return model != nullptr && model->available()
        && model->linkState() != RoundtableModel::LinkState::Off;
}

RoundtableFlagLine roundtableFlagLineFor(const RoundtableModel* model, int sliceId, qint64 hz, const QString& family)
{
    using LinkState = RoundtableModel::LinkState;
    RoundtableFlagLine line;
    if (model == nullptr || !model->available()) {
        return line;
    }
    QString prefix = QStringLiteral("Roundtable \u00b7 ");
    line.visible = true;
    switch (model->linkState()) {
    case LinkState::Off:
        line.visible = false;
        return line;
    case LinkState::Connecting:
        line.glyph = static_cast<int>(RoundtableGlyph::Waiting);
        line.text = prefix + QStringLiteral("Connecting");
        return line;
    case LinkState::Reconnecting:
        line.glyph = static_cast<int>(RoundtableGlyph::Waiting);
        line.text = prefix + QStringLiteral("Reconnecting");
        return line;
    case LinkState::Offline:
        line.glyph = static_cast<int>(RoundtableGlyph::Offline);
        line.text = prefix + QStringLiteral("Offline");
        return line;
    case LinkState::Hidden:
        // Hidden still sees everything (D21): the room, as when live, with
        // Hidden in place of Roundtable (the line still fits the flag with
        // @N and a long callsign) and the glyph dimmed.
        prefix = QStringLiteral("Hidden \u00b7 ");
        line.dimmed = true;
        break;
    case LinkState::Live:
        break;
    }

    const bool frequency = model->frequencyAvailable() && hz > 0 && !family.isEmpty();
    const QString roomId = frequency ? RoundtableModel::frequencyContextId(hz, family)
                                     : model->sliceRoomId(sliceId);
    QJsonObject summary;
    if (frequency) {
        int count = 0;
        QJsonArray stations;
        for (const RoundtableTag& tag : roundtableTagsFor(model, {})) {
            if (tag.roomId.mid(10).section(QLatin1Char('-'), 0, 0) != family
                || std::llabs(tag.hz - hz) > kNearbyHz) { continue; }
            count += tag.members;
            for (const QJsonValue& value : tag.stations) { stations.append(value); }
        }
        // D1 and D3: two keyed stations merely near each other are not a
        // double. The open turn says who it is; the directory otherwise names
        // the nearest keyed station.
        const QJsonObject view = viewForFamily(model->room(roomId), family);
        const ChosenTurn chosen = view.isEmpty() ? ChosenTurn() : chooseTurn(view, hz, true);
        QJsonArray talkers;
        QString state = QStringLiteral("quiet");
        QString voice;
        RoundtableDecodedName decoded;
        const QJsonArray summaries = model->rooms();
        const FrequencyTruth truth = frequencyTruth(view, summaries, stationsOfRooms(summaries), hz, family);
        if (truth.state == QLatin1String("doubled")) {
            state = QStringLiteral("doubled");
        } else if (!chosen.turn.isEmpty() && !chosen.historical) {
            const bool unknown = chosen.turn.value(QStringLiteral("kind")).toString() == QLatin1String("unknown");
            for (const QJsonValue& value : chosen.turn.value(QStringLiteral("talkers")).toArray()) {
                if (!unknown) { talkers.append(value.toObject().value(QStringLiteral("callsign"))); }
            }
            state = talkers.isEmpty() ? QStringLiteral("unknown") : QStringLiteral("talking");
            decoded = roundtableDecodedName(chosen.turn);
            const TurnPeople people = peopleOf(view, chosen.turn, true);
            voice = people.voice;
            for (const QJsonValue& value : view.value(QStringLiteral("members")).toArray()) {
                if (voice.isEmpty() && people.ids.contains(stationId(value.toObject()))) {
                    voice = value.toObject().value(QStringLiteral("voice")).toString();
                }
            }
        } else if (truth.state == QLatin1String("unknown")) {
            state = QStringLiteral("unknown");
            decoded = truth.decoded;
        } else if (viewIsPending(view)
                   && nearestKeyedTruth(summaries, stationsOfRooms(summaries), hz, family).state
                       == QLatin1String("doubled")) {
            // Before the stream, by the card's rule: Double from the start.
            state = QStringLiteral("doubled");
        } else {
            for (const QJsonObject& station : keyedNear(stations, hz, family)) {
                if (talkers.isEmpty()) { voice = station.value(QStringLiteral("voice")).toString(); }
                talkers.append(station.value(QStringLiteral("callsign")));
            }
            if (!talkers.isEmpty()) { state = QStringLiteral("talking"); }
        }
        summary = QJsonObject{{QStringLiteral("members"), count}, {QStringLiteral("talkers"), talkers},
            {QStringLiteral("state"), state}, {QStringLiteral("voice"), voice}};
        if (!decoded.isEmpty()) {
            summary.insert(QStringLiteral("decoded"), QJsonObject{{QStringLiteral("callsign"), decoded.callsign},
                                                                  {QStringLiteral("mode"), decoded.mode}});
        }
    } else if (!roomId.isEmpty()) {
        for (const QJsonValue& value : model->rooms()) {
            if (value.toObject().value(QStringLiteral("id")).toString() == roomId) {
                summary = value.toObject();
                break;
            }
        }
    }
    const int members = summary.value(QStringLiteral("members")).toInt();
    if (summary.isEmpty() || members <= 0) {
        line.glyph = static_cast<int>(RoundtableGlyph::Quiet);
        line.text = prefix + QStringLiteral("Nobody here");
        return line;
    }
    line.mentions = model->mentionCount(roomId);

    // U3: while you transmit there, how many stations hear you: the others
    // whose reading of you is present.
    const QJsonObject room = model->room(roomId);
    if (youAreTalking(room)) {
        QSet<qint64> ownTurns;
        if (frequency) {
            for (const QJsonValue& value : room.value(QStringLiteral("now")).toArray()) {
                const QJsonObject turn = value.toObject();
                if (turn.value(QStringLiteral("hz")).toInteger() == hz && roundtableTurnIsYours(room, turn, true)) {
                    ownTurns.insert(turn.value(QStringLiteral("id")).toInteger());
                }
            }
        }
        int hearing = 0;
        for (const QJsonValue& value : room.value(QStringLiteral("members")).toArray()) {
            const QJsonObject member = value.toObject();
            const QJsonValue reading = member.value(QStringLiteral("reading"));
            if (!member.value(QStringLiteral("you")).toBool() && reading.isObject()
                && reading.toObject().value(QStringLiteral("present")).toBool(true)
                && (!frequency || ownTurns.contains(reading.toObject().value(QStringLiteral("turn")).toInteger()))) {
                ++hearing;
            }
        }
        line.glyph = static_cast<int>(RoundtableGlyph::You);
        line.text = prefix + QStringLiteral("%1 hear you").arg(hearing);
        return line;
    }

    const RoundtableGlyph glyph = glyphOfState(summary.value(QStringLiteral("state")).toString());
    line.glyph = static_cast<int>(glyph);
    const RoundtableDecodedName decoded = roundtableDecodedName(summary);
    line.decoded = !decoded.isEmpty();
    const QString who = line.decoded ? decoded.callsign
                                     : labelOf(glyph, summary.value(QStringLiteral("talkers")).toArray());
    line.text = prefix + QStringLiteral("%1 \u00b7 %2").arg(members).arg(who);
    if (line.decoded || (frequency && glyph == RoundtableGlyph::Talking)) {
        const QString mode = line.decoded ? decoded.mode : roundtableVoiceText(summary, family);
        if (!mode.isEmpty()) {
            line.text += QStringLiteral(" \u00b7 ") + mode;
            // Hidden stays said while it fits; otherwise the glyph alone stands for Roundtable.
            line.shortText = (line.dimmed ? prefix : QStringLiteral("%1 \u00b7 ").arg(members)) + who
                + QStringLiteral(" \u00b7 ") + mode;
            if (line.dimmed) { line.shortestText = who + QStringLiteral(" \u00b7 ") + mode; }
        }
    }
    return line;
}

QColor roundtableGlyphColor(int glyph)
{
    switch (static_cast<RoundtableGlyph>(glyph)) {
    case RoundtableGlyph::Talking:
        return QColor(0x4c, 0xaf, 0x6a);
    case RoundtableGlyph::Unknown:
    case RoundtableGlyph::Waiting:
        return QColor(0xd8, 0xa5, 0x5f);
    case RoundtableGlyph::Doubled:
    case RoundtableGlyph::Offline:
        return QColor(0xc2, 0x5a, 0x5c);
    case RoundtableGlyph::You:
        return QColor(0x00, 0xd4, 0xff);
    case RoundtableGlyph::Quiet:
        break;
    }
    return QColor(0x7e, 0x7e, 0x85);
}

QColor roundtableStaleColor()
{
    return QColor(0x7e, 0x7e, 0x85);
}

QColor roundtableDimmedColor(int glyph)
{
    const QColor legacy = roundtableGlyphColor(glyph);
    QColor color;
    switch (static_cast<RoundtableGlyph>(glyph)) {
    case RoundtableGlyph::Talking:
        color = WorkspacePreview::statusColour(legacy, "ok");
        break;
    case RoundtableGlyph::Unknown:
    case RoundtableGlyph::Waiting:
        color = WorkspacePreview::statusColour(legacy, "warn");
        break;
    case RoundtableGlyph::Doubled:
    case RoundtableGlyph::Offline:
        color = WorkspacePreview::statusColour(legacy, "danger");
        break;
    case RoundtableGlyph::You:
        color = WorkspacePreview::roleColour(legacy, "accent");
        break;
    case RoundtableGlyph::Quiet:
        color = WorkspacePreview::roleColour(legacy, "text-secondary");
        break;
    }
    if (!color.isValid()) {
        color = legacy;
    }
    color.setAlphaF(kRoundtableDimmedAlpha);
    return color;
}

void paintRoundtableGlyph(QPainter& p, const QPointF& center, qreal size, int glyph, bool grey, bool dimmed)
{
    const QColor color = grey     ? roundtableStaleColor()
        : dimmed                  ? roundtableDimmedColor(glyph)
                                  : roundtableGlyphColor(glyph);
    // The mockup's glyphs are 9 px across; their strokes scale with them.
    const qreal unit = size / 9.0;
    const qreal radius = size / 2.0;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    switch (static_cast<RoundtableGlyph>(glyph)) {
    case RoundtableGlyph::Talking:
    case RoundtableGlyph::You:
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(center, radius, radius);
        break;
    case RoundtableGlyph::Unknown: {
        // A ring with a dot.
        const qreal stroke = 2.0 * unit;
        p.setPen(QPen(color, stroke));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(center, radius - stroke / 2.0, radius - stroke / 2.0);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(center, 1.5 * unit, 1.5 * unit);
        break;
    }
    case RoundtableGlyph::Doubled: {
        // A striped diamond.
        const qreal half = radius * 0.85 * 1.414;
        const QPolygonF diamond{QPointF(center.x(), center.y() - half), QPointF(center.x() + half, center.y()),
                                QPointF(center.x(), center.y() + half), QPointF(center.x() - half, center.y())};
        QPainterPath clip;
        clip.addPolygon(diamond);
        p.setClipPath(clip, Qt::IntersectClip);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        for (qreal x = center.x() - half; x < center.x() + half; x += 3.5 * unit) {
            p.drawRect(QRectF(x, center.y() - half, 2.0 * unit, 2.0 * half));
        }
        p.setClipping(false);
        p.setPen(QPen(color, unit));
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(diamond);
        break;
    }
    case RoundtableGlyph::Waiting: {
        // A ring with its top quarter open: connecting or reconnecting.
        const qreal stroke = 2.0 * unit;
        const qreal r = radius - stroke / 2.0;
        p.setPen(QPen(color, stroke, Qt::SolidLine, Qt::FlatCap));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(center.x() - r, center.y() - r, 2.0 * r, 2.0 * r), 135 * 16, 270 * 16);
        break;
    }
    case RoundtableGlyph::Offline: {
        const qreal stroke = 2.0 * unit;
        p.setPen(QPen(color, stroke));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(center, radius - stroke / 2.0, radius - stroke / 2.0);
        break;
    }
    case RoundtableGlyph::Quiet: {
        const qreal stroke = 1.5 * unit;
        p.setPen(QPen(color, stroke));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(center, radius - stroke / 2.0, radius - stroke / 2.0);
        break;
    }
    }
    p.restore();
}

QString roundtableFrequencyText(qint64 hz)
{
    int decimals = 6;
    if (hz % 1000 == 0) {
        decimals = 3;
    } else if (hz % 100 == 0) {
        decimals = 4;
    } else if (hz % 10 == 0) {
        decimals = 5;
    }
    return QString::number(static_cast<double>(hz) / 1.0e6, 'f', decimals);
}

// ---------------------------------------------------------------------------
// The card's look, shared by your frequency's line in the strip and the view of
// a frequency (overlay design D10, D11, D13, D15). Sizes and colors are the
// board's .rc and .rr rules in overlay.css.
// ---------------------------------------------------------------------------
namespace {

constexpr int kCardBorder = 1;
constexpr int kCardRail = 3;
constexpr int kCardHeadLine = 16;
constexpr int kCardNameLine = 15;
constexpr int kCardSmallLine = 12;
constexpr int kCardCaption = 16;  // a 1 px rule, 3 px, a 12 px line
constexpr int kCardRowLine = 14;  // 12 px reading, same 2 px leading as the board's 11/13
constexpr int kCardMeter = 3;
constexpr int kCardRowGap = 3;
constexpr int kCardNameDot = 7;
constexpr int kCardTextGap = 5;
constexpr int kCardValueGap = 6;
constexpr int kCardAgeMinWidth = 16;
constexpr qreal kCardRadius = 5.0;
constexpr qreal kCardGlyphSize = 9.0;
constexpr qreal kCardDimmedOpacity = 0.86;
constexpr double kMeterMarks[] = {0.136, 0.273, 0.409, 0.545, 0.773};

// D15.
const QColor kColorTalking(0x4c, 0xaf, 0x6a);
const QColor kColorUnknown(0xd8, 0xa5, 0x5f);
const QColor kColorDouble(0xc2, 0x5a, 0x5c);
const QColor kColorDoubleText(0xe0, 0x6c, 0x6e);
const QColor kColorDoubleRailOff(0x3a, 0x1a, 0x1b);
const QColor kColorDoubleMeterOff(0x5d, 0x2c, 0x2e);
const QColor kColorYou(0x00, 0xd4, 0xff);
const QColor kColorYouMeterOff(0x0d, 0x4a, 0x58);
const QColor kColorQuiet(0x7e, 0x7e, 0x85);
const QColor kColorLastBorder(0x60, 0x60, 0x66);
const QColor kColorFill(10, 10, 12, 235);  // rgba(10,10,12,0.92)
const QColor kColorRule(0x2a, 0x2a, 0x2e);
const QColor kColorDim(0xa6, 0xa6, 0xac);
const QColor kColorText(0xec, 0xec, 0xf0);
const QColor kColorLastText(0xc8, 0xc8, 0xce);
const QColor kColorOldText(0x90, 0x90, 0x96);
const QColor kColorOldBar(0x60, 0x60, 0x66);
const QColor kColorMeterTrack(0x26, 0x26, 0x2a);
const QColor kColorPeak(0xf4, 0xf4, 0xf6, 217);  // opacity 0.85
const QColor kColorFrequency(0x79, 0xa8, 0xd2);
const QColor kColorVoice(0xa7, 0x8b, 0xfa);  // the Digital Voice panel's purple

int cardLine(int base, const QFontMetrics& fm)
{
    // The board's line heights at the normal text size; a larger workspace text
    // size grows every line by the same ratio.
    return static_cast<int>(std::ceil(base * std::max(1.0, fm.height() / static_cast<double>(kCardNameLine))));
}

bool cardIsLast(const RoundtableCardModel& card)
{
    return card.kind == RoundtableCardModel::Kind::LastTalker || card.kind == RoundtableCardModel::Kind::LastDouble;
}

QFont cardFont(const QPaintDevice* device, int pixels, int weight, bool mono = false)
{
    QFont font = mono ? QFontDatabase::systemFont(QFontDatabase::FixedFont)
                      : WorkspacePreview::readableFont(QFont(), device);
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(pixels));
    font.setWeight(static_cast<QFont::Weight>(weight));
    return font;
}

QString ageText(qint64 ms)
{
    const qint64 seconds = std::max<qint64>(0, ms) / 1000;
    return seconds < 60     ? QStringLiteral("%1s").arg(seconds)
        : seconds < 3600    ? QStringLiteral("%1m").arg(seconds / 60)
                            : QStringLiteral("%1h").arg(seconds / 3600);
}

QString clockText(qint64 ms)
{
    const qint64 seconds = std::max<qint64>(0, ms) / 1000;
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

QString cardHeadText(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    switch (card.kind) {
    case Kind::Double:
        return card.keyed.size() > 2 ? QStringLiteral("Double · %1").arg(card.keyed.size())
                                     : QStringLiteral("Double");
    case Kind::You:
        // In digital voice your mode stands there; the cyan dot says you are on the air.
        return card.digital ? QStringLiteral("You") : QStringLiteral("You · on the air");
    case Kind::LastDouble:
        return QStringLiteral("Last double");
    case Kind::Talking:
    case Kind::LastTalker:
        if (!card.keyed.isEmpty()) { return card.keyed.first(); }
        break;
    case Kind::Unknown:
    case Kind::Quiet:
        break;
    }
    return card.decoded.isEmpty() ? QStringLiteral("Unknown") : card.decoded.callsign;
}

// The widest digital voice mode name.
int widestVoice(const QFontMetrics& metrics)
{
    int widest = 0;
    for (const QString& mode : voiceDisplayOrder()) { widest = std::max(widest, metrics.horizontalAdvance(mode)); }
    return widest;
}

// A last talker's ended note, "Last heard 12s ago".
QString lastHeardText(const QString& age)
{
    return QStringLiteral("Last heard %1 ago").arg(age);
}

QString cardCaptionText(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    if (card.frozen) {
        return card.kind == Kind::Double ? QStringLiteral("Last known · combined") : QStringLiteral("Last known");
    }
    switch (card.kind) {
    case Kind::Double:
    case Kind::LastDouble:
        return QStringLiteral("Combined RF");
    case Kind::You:
        return QStringLiteral("Hearing you");
    case Kind::LastTalker:
        return lastHeardText(ageText(card.endedAgoMs));
    default:
        return QStringLiteral("Heard by");
    }
}

int cardGlyph(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    switch (card.kind) {
    case Kind::Talking: return static_cast<int>(RoundtableGlyph::Talking);
    case Kind::You: return static_cast<int>(RoundtableGlyph::You);
    case Kind::Double:
    case Kind::LastDouble: return static_cast<int>(RoundtableGlyph::Doubled);
    case Kind::Unknown: return static_cast<int>(RoundtableGlyph::Unknown);
    case Kind::LastTalker:
    case Kind::Quiet: break;
    }
    return static_cast<int>(RoundtableGlyph::Quiet);
}

QColor cardWhoColor(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    if (card.frozen || cardIsLast(card)) { return kColorLastText; }
    if (card.kind == Kind::Double) { return kColorDoubleText; }
    if (card.kind == Kind::You) { return kColorYou; }
    // A name this radio decoded reads as any talker's; the glyph stays amber.
    if (card.kind == Kind::Unknown && card.decoded.isEmpty()) { return kColorUnknown; }
    return kColorText;
}

// The fill, the rail (striped for a double, D10) and the border of a card, and
// of a view of another frequency.
void paintCardFrame(QPainter& p, const QRect& rect, const RoundtableCardModel& card, bool dimmed)
{
    using Kind = RoundtableCardModel::Kind;
    const bool isDouble = card.kind == Kind::Double && !card.frozen;
    QColor border = roundtableCardColor(card);
    if (dimmed) { border = QColor(160, 160, 168, 140); }
    const QRectF body = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    p.setBrush(kColorFill);
    p.drawRoundedRect(body, kCardRadius, kCardRadius);

    // The rail, inside the rounded corners: striped for a double (D10).
    {
        p.save();
        QPainterPath inner;
        inner.addRoundedRect(body, kCardRadius, kCardRadius);
        p.setClipPath(inner, Qt::IntersectClip);
        const QRectF rail(rect.left() + kCardBorder, rect.top() + kCardBorder, rect.width() - 2 * kCardBorder, kCardRail);
        if (isDouble) {
            paintRoundtableStripes(p, rail, kColorDoubleText, kColorDoubleRailOff, 5.0, 4.0);
        } else {
            p.fillRect(rail, border);
        }
        p.restore();
    }
    p.setPen(QPen(border, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(body, kCardRadius, kCardRadius);
}

// The fonts of a reading row, made once a paint and not per row.
struct CardRowFonts {
    QFont call;
    QFont value;
    QFont age;
    QFontMetrics valueMetrics;
    QFontMetrics ageMetrics;
    explicit CardRowFonts(const QPaintDevice* device)
        : call(cardFont(device, 11, QFont::DemiBold))
        , value(cardFont(device, 12, QFont::DemiBold, true))
        , age(cardFont(device, 10, QFont::Medium, true))
        , valueMetrics(value, device)
        , ageMetrics(age, device)
    {
    }
};

// One reading row at `y`: who, the path when there is one, signal, age, and a
// meter beneath (D11). Returns its height. `h` is the text line's height.
// `ageColumn`, when given, is the age's fixed width, so the value's right edge
// stays put as the age changes.
int paintCardRow(QPainter& p, const CardRowFonts& fonts, const RoundtableCardModel& card, const RoundtableCardRow& row,
                 int bodyLeft, int bodyRight, int y, int h, const QString& format, const QString& path,
                 int ageColumn = 0)
{
    using Kind = RoundtableCardModel::Kind;
    const bool frozen = card.frozen;
    const int bodyWidth = bodyRight - bodyLeft;
    const bool old = row.old;
    QColor callColor = kColorText;
    if (frozen) {
        callColor = kColorLastText;
    } else if (old) {
        callColor = kColorOldText;
    } else if (row.you) {
        callColor = kColorYou;
    }
    const QColor valueColor = frozen ? kColorLastText : old ? kColorOldText : kColorText;
    const QColor ageColor = old && !frozen ? kColorUnknown : kColorDim;

    if (!row.reported) {
        // A station on the frequency with no reading: its callsign, dim, and a
        // dash where the value goes; no age and no meter. Its place stays put.
        const int ageWidth = std::max(kCardAgeMinWidth, ageColumn);
        const int dashRight = bodyRight - ageWidth - kCardValueGap;
        const QString dash = roundtableNoReadingText();
        const int dashWidth = fonts.valueMetrics.horizontalAdvance(dash);
        p.setFont(fonts.value);
        p.setPen(kColorOldText);
        p.drawText(QRect(dashRight - dashWidth, y, dashWidth + 1, h),
                   Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, dash);
        int callRight = dashRight - dashWidth - kCardValueGap;
        if (!path.isEmpty()) { callRight -= fonts.ageMetrics.horizontalAdvance(path) + kCardValueGap; }
        p.setFont(fonts.call);
        p.setPen(kColorOldText);
        const QString who = !row.label.isEmpty() ? row.label : row.you ? QStringLiteral("You") : row.call;
        p.drawText(QRect(bodyLeft, y, std::max(0, callRight - bodyLeft), h),
                   Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, who);
        return h + 1 + kCardMeter;
    }
    const QString age = ageText(row.ageMs);
    const int ageWidth = std::max({kCardAgeMinWidth, ageColumn, fonts.ageMetrics.horizontalAdvance(age)});
    const QString value = roundtableSignalText(row.dbm, format);
    const int valueWidth = fonts.valueMetrics.horizontalAdvance(value);
    const int ageLeft = bodyRight - ageWidth;
    const int valueLeft = ageLeft - kCardValueGap - valueWidth;
    p.setFont(fonts.age);
    p.setPen(ageColor);
    p.drawText(QRect(ageLeft, y, ageWidth, h), Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, age);
    p.setFont(fonts.value);
    p.setPen(valueColor);
    p.drawText(QRect(valueLeft, y, valueWidth + 1, h), Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, value);
    int callRight = valueLeft - kCardValueGap;
    if (!path.isEmpty()) {
        // The view's path column (D22), dim like the age.
        p.setFont(fonts.age);
        p.setPen(kColorDim);
        const int pathWidth = fonts.ageMetrics.horizontalAdvance(path);
        callRight -= pathWidth;
        p.drawText(QRect(callRight, y, pathWidth + 1, h), Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, path);
        callRight -= kCardValueGap;
    }
    p.setFont(fonts.call);
    p.setPen(callColor);
    const QString who = !row.label.isEmpty() ? row.label : row.you ? QStringLiteral("You") : row.call;
    p.drawText(QRect(bodyLeft, y, std::max(0, callRight - bodyLeft), h),
               Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, who);
    const int meterY = y + h + 1;

    const QRectF meter(bodyLeft, meterY, bodyWidth, kCardMeter);
    p.fillRect(meter, kColorMeterTrack);
    for (double mark : kMeterMarks) {
        p.fillRect(QRectF(std::floor(bodyLeft + mark * bodyWidth), meterY, 1, kCardMeter), Qt::black);
    }
    const qreal fraction = roundtableMeterFraction(row.dbm);
    const QRectF bar(bodyLeft, meterY, fraction * bodyWidth, kCardMeter);
    if (frozen) {
        p.fillRect(bar, kColorQuiet);
    } else if (old) {
        p.fillRect(bar, kColorOldBar);
    } else if (card.kind == Kind::Double) {
        if (row.you) {
            paintRoundtableStripes(p, bar, kColorYou, kColorYouMeterOff, 3.0, 3.0);
        } else {
            paintRoundtableStripes(p, bar, kColorDoubleText, kColorDoubleMeterOff, 3.0, 3.0);
        }
    } else if (cardIsLast(card)) {
        p.fillRect(bar, kColorQuiet);
    } else if (row.you || card.kind == Kind::You) {
        p.fillRect(bar, kColorYou);
    } else {
        p.fillRect(bar, card.kind == Kind::Unknown ? kColorUnknown : kColorTalking);
    }
    if (row.hasPeak && !old && !frozen) {
        const qreal tick = std::floor(bodyLeft + roundtableMeterFraction(row.peakDbm) * (bodyWidth - 1));
        p.fillRect(QRectF(tick, meterY, 1, kCardMeter), kColorPeak);
    }
    return h + 1 + kCardMeter;
}

} // namespace

QString roundtableNoReadingText()
{
    return QString(QChar(0x2013));
}

QString roundtableSignalText(double dbm, const QString& format)
{
    // The board writes a true minus sign.
    QString number = QString::number(qRound(dbm));
    number.replace(QLatin1Char('-'), QChar(0x2212));
    if (format == QLatin1String("S-units")) { return roundtableSUnitText(dbm); }
    if (format == QLatin1String("Both")) { return roundtableSUnitText(dbm) + QLatin1Char(' ') + number; }
    return number;
}

QColor roundtableCardColor(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    if (card.frozen || cardIsLast(card)) { return kColorLastBorder; }
    switch (card.kind) {
    case Kind::Talking: return kColorTalking;
    case Kind::You: return kColorYou;
    case Kind::Double: return kColorDouble;
    case Kind::Unknown: return kColorUnknown;
    default: return kColorLastBorder;
    }
}

bool roundtableCardSameStructure(const RoundtableCardModel& a, const RoundtableCardModel& b)
{
    // The note's words size the line ("Reconnecting", then "Offline since ..."):
    // new words are structure, so the line is placed again.
    if (a.kind != b.kind || a.hz != b.hz || a.keyed != b.keyed || a.keyedYou != b.keyedYou || a.people != b.people
        || a.digital != b.digital || a.voice != b.voice || a.decoded.callsign != b.decoded.callsign
        || a.decoded.mode != b.decoded.mode || a.frozen != b.frozen || a.note != b.note
        || a.rows.size() != b.rows.size()
        || a.onFrequency.size() != b.onFrequency.size()) {
        return false;
    }
    for (qsizetype i = 0; i < a.rows.size(); ++i) {
        if (a.rows.at(i).call != b.rows.at(i).call || a.rows.at(i).you != b.rows.at(i).you) { return false; }
    }
    for (qsizetype i = 0; i < a.onFrequency.size(); ++i) {
        const RoundtableCardPerson& x = a.onFrequency.at(i);
        const RoundtableCardPerson& y = b.onFrequency.at(i);
        if (x.name != y.name || x.keyed != y.keyed || x.you != y.you || x.offsetHz != y.offsetHz
            || x.voice != y.voice) {
            return false;
        }
    }
    return true;
}

RoundtableDetailsPlacement placeRoundtableDetails(const QRect& below, const QRect& above, int anchorLeft, int height,
                                                  std::optional<int> upwardAnchorLeft, int detailsWidth)
{
    // Strip design 5 (V4, V5): hang from the strip over the waterfall, or stand on
    // the divider over the spectrum when the waterfall is too short.
    RoundtableDetailsPlacement placed;
    const int belowRoom = below.isEmpty() ? 0 : below.height() - 2 * kRoundtableDetailsGap;
    const int aboveRoom = above.isEmpty() ? 0 : above.height();
    placed.upward = belowRoom < kRoundtableDetailsMinBelow && aboveRoom > belowRoom;
    const QRect& area = placed.upward ? above : below;
    if (area.isEmpty()) {
        placed.upward = false;
        return placed;
    }
    const int width = std::min(detailsWidth, area.width());
    const int anchor = placed.upward && upwardAnchorLeft.has_value() ? *upwardAnchorLeft : anchorLeft;
    const int left = std::clamp(anchor, area.left(), area.left() + area.width() - width);
    const int tall = std::clamp(height, 0, std::max(0, placed.upward ? aboveRoom : belowRoom));
    const int top = placed.upward ? area.top() + area.height() - tall : area.top() + kRoundtableDetailsGap;
    placed.rect = QRect(left, top, width, tall);
    return placed;
}

void paintRoundtableDetailsBacking(QPainter& p, const QRect& rect)
{
    // The frame's own fill, with no see-through: nothing under it shows.
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    QColor solid = kColorFill;
    solid.setAlpha(255);
    p.setBrush(solid);
    p.drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), kCardRadius, kCardRadius);
    p.restore();
}

void paintRoundtableStripes(QPainter& p, const QRectF& rect, const QColor& on, const QColor& off, qreal onWidth,
                            qreal offWidth)
{
    p.save();
    p.setClipRect(rect, Qt::IntersectClip);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect, off);
    p.setPen(Qt::NoPen);
    p.setBrush(on);
    // A 135 degree gradient's stripes lean like "/": each is a parallelogram.
    const qreal sqrt2 = std::sqrt(2.0);
    const qreal period = (onWidth + offWidth) * sqrt2;
    const qreal stripe = onWidth * sqrt2;
    const qreal height = rect.height();
    for (qreal x = rect.left() - height; x < rect.right(); x += period) {
        const QPointF corners[4] = {QPointF(x + height, rect.top()), QPointF(x + height + stripe, rect.top()),
                                    QPointF(x + stripe, rect.bottom()), QPointF(x, rect.bottom())};
        p.drawConvexPolygon(corners, 4);
    }
    p.restore();
}

// ---------------------------------------------------------------------------
// Your frequency's line in the Roundtable strip (strip design 3, 4): the board's
// placeStrip and its .rcs rules, one row of the card beside the dial.
// ---------------------------------------------------------------------------
namespace {

constexpr int kStripLineHeight = 24;      // the strip less 3 px above and below
constexpr int kStripLineInset = 3;
constexpr int kStripLineEnd = 4;          // lo and hi, in from the strip's ends
constexpr int kStripLineDialGap = 8;      // between the dial and the line
constexpr int kStripLineGap = 12;         // .rcs .rc__body and .rc__rows gap
constexpr int kStripLineReadingMin = 78;  // .rcs .rr min-width
constexpr int kStripLinePadLeft = 7;      // .rcs .rc__body padding
constexpr int kStripLinePadRight = 9;
constexpr int kStripLineNameGap = 8;      // .rcs .rc__names gap
constexpr int kStripLineNoteIndent = 12;  // past the waiting glyph
constexpr double kStripLineValueLow = -121.0;   // the meter's ends (D11), for the value column
constexpr double kStripLineValueHigh = -33.0;
const QColor kColorStripOpenBorder(0x5e, 0x8d, 0xb8);  // .rcs.is-open
const QColor kColorStripOpenFill(0x11, 0x1b, 0x26);
const QColor kColorDimmedBorder(160, 160, 168, 140);    // the card's border while you are hidden

// The line's fonts, made once a place or a paint.
struct StripLineFonts {
    QFont who;
    QFont clock;
    QFont small;
    QFontMetrics whoMetrics;
    QFontMetrics clockMetrics;
    QFontMetrics smallMetrics;
    CardRowFonts rows;
    QFontMetrics callMetrics;
    QFont voice;
    QFontMetrics voiceMetrics;
    int voiceColumn = 0;  // the widest mode name, with the gap before it
    // Widths that do not follow live values, so a new reading, age or clock
    // moves nothing: the widest two-digit age, the widest two-digit clock, and
    // the widest age in the note's words.
    int ageColumn = 0;
    int clockColumn = 0;
    QString noteAge;
    QChar wideDigit = QLatin1Char('0');  // the small font's widest digit
    explicit StripLineFonts(const QPaintDevice* device)
        : who(cardFont(device, 12, QFont::Bold))
        , clock(cardFont(device, 10, QFont::DemiBold, true))
        , small(cardFont(device, 10, QFont::Medium))
        , whoMetrics(who, device)
        , clockMetrics(clock, device)
        , smallMetrics(small, device)
        , rows(device)
        , callMetrics(rows.call, device)
        , voice(cardFont(device, 11, QFont::DemiBold))
        , voiceMetrics(voice, device)
        , voiceColumn(kCardTextGap + widestVoice(voiceMetrics))
    {
        int noteAgeWidth = -1;
        for (QChar digit = QLatin1Char('0'); digit <= QLatin1Char('9'); digit = QChar(digit.unicode() + 1)) {
            const QString two = QString(2, digit);
            for (QChar unit : {QLatin1Char('s'), QLatin1Char('m'), QLatin1Char('h')}) {
                const QString age = two + unit;
                ageColumn = std::max(ageColumn, rows.ageMetrics.horizontalAdvance(age));
                const int smallWidth = smallMetrics.horizontalAdvance(age);
                if (smallWidth > noteAgeWidth) {
                    noteAgeWidth = smallWidth;
                    noteAge = age;
                }
            }
            clockColumn = std::max(clockColumn, clockMetrics.horizontalAdvance(two + QLatin1Char(':') + two));
            if (smallMetrics.horizontalAdvance(digit) > smallMetrics.horizontalAdvance(wideDigit)) { wideDigit = digit; }
        }
        ageColumn = std::max(kCardAgeMinWidth, ageColumn);
    }
};

bool stripLineHasContent(const RoundtableCardModel& card)
{
    return card.kind != RoundtableCardModel::Kind::Quiet || !card.note.isEmpty();
}

QString stripLineHeadText(const RoundtableCardModel& card)
{
    // A quiet frequency with a link note says so in the view's words.
    if (card.kind == RoundtableCardModel::Kind::Quiet) { return roundtableViewHeadText(card); }
    return cardHeadText(card);
}

bool stripLineHasNames(const RoundtableCardModel& card)
{
    return card.kind == RoundtableCardModel::Kind::Double && !card.keyed.isEmpty();
}

QString stripLineNameText(const RoundtableCardModel& card, const QString& name)
{
    return !card.keyedYou.isEmpty() && name == card.keyedYou ? QStringLiteral("You") : name;
}

// What the card said under its head: the names of a last double, the link's
// note, or how long ago a last talker ended.
QString stripLineNoteText(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    QStringList parts;
    if (card.kind == Kind::LastDouble && !card.keyed.isEmpty()) { parts.append(card.keyed.join(QStringLiteral(" + "))); }
    if (!card.note.isEmpty()) {
        parts.append(card.note);
    } else if (card.kind == Kind::LastTalker) {
        parts.append(cardCaptionText(card));
    }
    return parts.join(QStringLiteral(" · "));
}

// Whether the status place shows the live clock: a live turn with no note, as
// the view's head shows it.
bool stripLineShowsClock(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    return stripLineNoteText(card).isEmpty() && !card.frozen && !cardIsLast(card) && card.kind != Kind::Quiet
        && card.clockMs > 0;
}

// The status place's fixed width: the widest of what it may hold, each at its
// widest digits (the clock, "Last heard 00m ago", "Double ended 0s ago", the link
// notes), so a tick, an unkey or a new note never resizes the line. A last
// double's names elide into it.
int stripLineStatusWidth(const StripLineFonts& fonts)
{
    const QString d2 = QString(2, fonts.wideDigit);
    const int texts[] = {
        fonts.smallMetrics.horizontalAdvance(lastHeardText(fonts.noteAge)),
        fonts.smallMetrics.horizontalAdvance(QStringLiteral("Double ended %1s ago").arg(fonts.wideDigit)),
        fonts.smallMetrics.horizontalAdvance(QStringLiteral("Offline since %1:%2 UTC").arg(d2, d2)),
        fonts.smallMetrics.horizontalAdvance(QStringLiteral("You are hidden")),
        fonts.smallMetrics.horizontalAdvance(QStringLiteral("Reconnecting")) + kStripLineNoteIndent,
        fonts.clockColumn,
    };
    return *std::max_element(std::begin(texts), std::end(texts)) + 1;
}

// The head's fixed width: the widest of the words it may say for this
// frequency's stations, so a new talker, an unknown signal or your own key
// moves nothing after it.
int stripLineHeadWidth(const RoundtableCardModel& card, const StripLineFonts& fonts)
{
    // A digital voice talker also needs room for the longest mode name, so a
    // change of talker or of mode moves nothing either.
    const int mode = card.digital ? fonts.voiceColumn : 0;
    int widest = fonts.whoMetrics.horizontalAdvance(stripLineHeadText(card))
        + (roundtableCardVoiceText(card).isEmpty() ? 0 : mode);
    for (const QString& text : {QStringLiteral("Unknown"), QStringLiteral("You · on the air"), QStringLiteral("Double"),
                                QStringLiteral("Last double"), QStringLiteral("Nobody talking")}) {
        widest = std::max(widest, fonts.whoMetrics.horizontalAdvance(text));
    }
    for (const RoundtableCardPerson& person : card.onFrequency) {
        if (!person.you) { widest = std::max(widest, fonts.whoMetrics.horizontalAdvance(person.name) + mode); }
    }
    for (const RoundtableCardRow& row : card.rows) {
        if (!row.you) { widest = std::max(widest, fonts.whoMetrics.horizontalAdvance(row.call) + mode); }
    }
    return static_cast<int>(kCardGlyphSize) + kCardTextGap + widest + 1;
}

bool stripLineNoteWaits(const RoundtableCardModel& card)
{
    // Reconnecting is amber, with the waiting glyph (D7).
    return card.frozen && card.note == QLatin1String("Reconnecting");
}

QString stripLineMoreText(int more)
{
    return QStringLiteral("+%1 more ›").arg(more);
}

// The format's widest value: the meter's two ends, -121 dBm and -33 dBm, in
// its words, whichever is wider.
int stripLineValueColumn(const QString& format, const StripLineFonts& fonts)
{
    return std::max(fonts.rows.valueMetrics.horizontalAdvance(roundtableSignalText(kStripLineValueLow, format)),
                    fonts.rows.valueMetrics.horizontalAdvance(roundtableSignalText(kStripLineValueHigh, format)));
}

int stripLineReadingWidth(const RoundtableCardRow& row, int valueColumn, const StripLineFonts& fonts)
{
    // paintCardRow's columns: who, then the value and the age in columns as wide
    // as their widest words, so the width follows the call alone.
    const QString who = !row.label.isEmpty() ? row.label : row.you ? QStringLiteral("You") : row.call;
    return std::max(kStripLineReadingMin, fonts.callMetrics.horizontalAdvance(who) + kCardValueGap + valueColumn
                                              + kCardValueGap + fonts.ageColumn);
}

int stripLineRowHeight(const StripLineFonts& fonts)
{
    return cardLine(kCardRowLine, fonts.whoMetrics) + 1 + kCardMeter;
}

// Lays the pieces out left to right from `line`'s left edge. Returns the width
// the line wants. With a `line` narrower than that (a value grew wider since
// the line was placed), the readings give up the difference, from the last.
int layoutStripLine(const RoundtableCardModel& card, int readings, const QString& format, const StripLineFonts& fonts,
                    const QRect& line, RoundtableStripLineParts* parts, bool withStatus = true)
{
    readings = std::clamp(readings, 0, static_cast<int>(card.rows.size()));
    const int more = static_cast<int>(card.rows.size()) - readings;

    // The widths first.
    const int headWidth = stripLineHeadWidth(card, fonts);
    QVector<int> nameWidths;
    if (stripLineHasNames(card)) {
        for (const QString& name : card.keyed) {
            nameWidths.append(kCardNameDot + kCardTextGap
                              + fonts.whoMetrics.horizontalAdvance(stripLineNameText(card, name)) + 1);
        }
    }
    const int statusWidth = withStatus ? stripLineStatusWidth(fonts) : 0;
    const int valueColumn = stripLineValueColumn(format, fonts);
    QVector<int> readingWidths;
    for (int i = 0; i < readings; ++i) {
        readingWidths.append(stripLineReadingWidth(card.rows.at(i), valueColumn, fonts));
    }
    const int moreWidth = more > 0 ? fonts.smallMetrics.horizontalAdvance(stripLineMoreText(more)) + 1 : 0;

    int natural = kCardBorder + kCardRail + kStripLinePadLeft + headWidth;
    for (int width : std::as_const(nameWidths)) { natural += kStripLineNameGap + width; }
    if (withStatus) { natural += kStripLineGap + statusWidth; }
    for (int width : std::as_const(readingWidths)) { natural += kStripLineGap + width; }
    if (moreWidth > 0) { natural += kStripLineGap + moreWidth; }
    natural += kStripLinePadRight + kCardBorder;
    if (parts == nullptr) { return natural; }

    // A value wider than when placed: the readings make room, from the last.
    int excess = line.width() > 0 ? natural - line.width() : 0;
    for (int i = static_cast<int>(readingWidths.size()) - 1; i >= 0 && excess > 0; --i) {
        const int give = std::min(excess, std::max(0, readingWidths[i] - kStripLineReadingMin / 2));
        readingWidths[i] -= give;
        excess -= give;
    }

    *parts = RoundtableStripLineParts{};
    const int innerTop = line.top() + kCardBorder;
    const int innerHeight = std::max(0, line.height() - 2 * kCardBorder);
    const auto piece = [&](int x, int width) { return QRect(x, innerTop, width, innerHeight); };
    int x = line.left() + kCardBorder + kCardRail + kStripLinePadLeft;
    parts->head = piece(x, headWidth);
    if (const QString mode = roundtableCardVoiceText(card); !mode.isEmpty()) {
        const int left = x + static_cast<int>(kCardGlyphSize) + kCardTextGap
            + fonts.whoMetrics.horizontalAdvance(stripLineHeadText(card)) + kCardTextGap;
        parts->voice = piece(left, fonts.voiceMetrics.horizontalAdvance(mode) + 1);
    }
    x += headWidth;
    for (int width : std::as_const(nameWidths)) {
        x += kStripLineNameGap;
        parts->names.append(piece(x, width));
        x += width;
    }
    if (withStatus) {
        x += kStripLineGap;
        parts->status = piece(x, statusWidth);
        if (stripLineShowsClock(card)) {
            parts->clock = parts->status;
        } else if (!stripLineNoteText(card).isEmpty()) {
            parts->note = parts->status;
        }
        x += statusWidth;
    }
    const int rowHeight = stripLineRowHeight(fonts);
    const int rowTop = line.top() + (line.height() - rowHeight) / 2;
    for (int width : std::as_const(readingWidths)) {
        x += kStripLineGap;
        parts->readings.append(QRect(x, rowTop, width, rowHeight));
        x += width;
    }
    if (moreWidth > 0) {
        x += kStripLineGap;
        parts->more = piece(x, moreWidth);
    }
    return natural;
}

} // namespace

RoundtableStripLinePlacement placeRoundtableStripLine(const RoundtableCardModel& card, const QRect& strip, int dialX,
                                                      bool flagFlipped, const QString& format,
                                                      const QPaintDevice* device, RoundtableStripLineSide side,
                                                      RoundtableStripLineSide prefer)
{
    RoundtableStripLinePlacement placed;
    if (strip.isEmpty() || !stripLineHasContent(card)) { return placed; }
    const StripLineFonts fonts(device);
    // A pan too narrow for the head and the status place beside the dial drops
    // the status place: the line is then as steady, only shorter.
    bool withStatus = true;
    const auto widthWith = [&](int readings) {
        return layoutStripLine(card, readings, format, fonts, QRect(), nullptr, withStatus);
    };

    // The board's placeStrip: lo and hi, the room each side of the dial, and the
    // far side of the flag first.
    const int lo = strip.left() + kStripLineEnd;
    const int hi = strip.right() - kStripLineEnd;
    const int span = hi - lo;
    const int rightRoom = std::min(span, hi - dialX - kStripLineDialGap);
    const int leftRoom = std::min(span, dialX - kStripLineDialGap - lo);
    const int farRoom = flagFlipped ? leftRoom : rightRoom;
    const int nearRoom = flagFlipped ? rightRoom : leftRoom;
    const int all = static_cast<int>(card.rows.size());
    // Readings drop from the end until the line fits; -1 when not even the head does.
    const auto readingsIn = [&](int room) {
        for (int readings = all; readings >= 0; --readings) {
            if (widthWith(readings) <= room) { return readings; }
        }
        return -1;
    };
    bool goRight = false;
    int readings = -1;
    const auto decide = [&]() {
        if (side != RoundtableStripLineSide::Either) {
            // One side only: a flag hangs into the strip on the other.
            goRight = side == RoundtableStripLineSide::Right;
            readings = readingsIn(goRight ? rightRoom : leftRoom);
        } else if (prefer != RoundtableStripLineSide::Either
                   && widthWith(all) <= (prefer == RoundtableStripLineSide::Right ? rightRoom : leftRoom)) {
            // The side it already sits on, while the whole line still fits there.
            goRight = prefer == RoundtableStripLineSide::Right;
            readings = all;
        } else {
            bool far = widthWith(all) <= farRoom || farRoom >= nearRoom;
            readings = readingsIn(far ? farRoom : nearRoom);
            if (readings < 0) {
                // No room for the head on that side: the other, else none.
                far = !far;
                readings = readingsIn(far ? farRoom : nearRoom);
            }
            goRight = far != flagFlipped;
        }
    };
    decide();
    if (readings < 0) {
        withStatus = false;
        decide();
    }
    if (readings < 0) { return placed; }

    const int width = widthWith(readings);
    const int left = std::clamp(goRight ? dialX + kStripLineDialGap : dialX - kStripLineDialGap - width, lo, hi - width);
    placed.line = QRect(left, strip.top() + kStripLineInset, width, kStripLineHeight);
    placed.readings = readings;
    placed.moreReadings = all - readings;
    placed.status = withStatus;
    return placed;
}

RoundtableStripLineSide roundtableStripLineSideOf(const RoundtableStripLinePlacement& placed, int dialX)
{
    if (placed.line.isNull()) { return RoundtableStripLineSide::Either; }
    return placed.line.left() > dialX ? RoundtableStripLineSide::Right : RoundtableStripLineSide::Left;
}

RoundtableStripLineParts roundtableStripLineParts(const RoundtableCardModel& card,
                                                  const RoundtableStripLinePlacement& placed, const QString& format,
                                                  const QPaintDevice* device)
{
    RoundtableStripLineParts parts;
    if (placed.line.isNull()) { return parts; }
    const StripLineFonts fonts(device);
    layoutStripLine(card, placed.readings, format, fonts, placed.line, &parts, placed.status);
    return parts;
}

void paintRoundtableStripLine(QPainter& p, const RoundtableCardModel& card, const RoundtableStripLinePlacement& placed,
                              const QString& format, bool dimmed, bool open)
{
    if (placed.line.isNull()) { return; }
    const QRect rect = placed.line;
    const StripLineFonts fonts(p.device());
    RoundtableStripLineParts parts;
    layoutStripLine(card, placed.readings, format, fonts, rect, &parts, placed.status);
    const bool frozen = card.frozen;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (dimmed) { p.setOpacity(p.opacity() * kCardDimmedOpacity); }

    // The frame: the card's fill and border, open in the inspector's blue (.rcs.is-open).
    const QColor state = dimmed ? kColorDimmedBorder : roundtableCardColor(card);
    const QRectF body = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    p.setBrush(open ? kColorStripOpenFill : kColorFill);
    p.drawRoundedRect(body, kCardRadius, kCardRadius);
    {
        // The rail down the left, inside the rounded corners.
        p.save();
        QPainterPath inner;
        inner.addRoundedRect(body, kCardRadius, kCardRadius);
        p.setClipPath(inner, Qt::IntersectClip);
        p.fillRect(QRectF(rect.left() + kCardBorder, rect.top() + kCardBorder, kCardRail, rect.height() - 2 * kCardBorder),
                   state);
        p.restore();
    }
    p.setPen(QPen(open ? kColorStripOpenBorder : state, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(body, kCardRadius, kCardRadius);
    p.setClipRect(rect.adjusted(kCardBorder, kCardBorder, -kCardBorder, -kCardBorder), Qt::IntersectClip);

    const auto drawIn = [&p](const QRect& area, const QFont& font, const QColor& color, const QString& text) {
        p.setFont(font);
        p.setPen(color);
        p.drawText(area, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, text);
    };

    // Head: the glyph and who.
    {
        const QRect& head = parts.head;
        const bool grey = frozen || cardIsLast(card);
        paintRoundtableGlyph(p, QPointF(head.left() + kCardGlyphSize / 2.0, head.top() + head.height() / 2.0),
                             kCardGlyphSize, cardGlyph(card), grey, false);
        const int textLeft = head.left() + static_cast<int>(kCardGlyphSize) + kCardTextGap;
        drawIn(QRect(textLeft, head.top(), head.right() + 1 - textLeft, head.height()), fonts.who, cardWhoColor(card),
               stripLineHeadText(card));
        if (!parts.voice.isNull()) {
            drawIn(parts.voice, fonts.voice, grey ? kColorDim : kColorVoice, roundtableCardVoiceText(card));
        }
    }

    // A double's names side by side, you in cyan (D10).
    for (qsizetype i = 0; i < parts.names.size() && i < card.keyed.size(); ++i) {
        const QRect& area = parts.names.at(i);
        const QString& name = card.keyed.at(i);
        const bool you = !card.keyedYou.isEmpty() && name == card.keyedYou;
        const QColor dot = frozen ? kColorQuiet : you ? kColorYou : kColorDoubleText;
        p.setPen(Qt::NoPen);
        p.setBrush(dot);
        p.drawEllipse(QRectF(area.left(), area.top() + (area.height() - kCardNameDot) / 2.0, kCardNameDot, kCardNameDot));
        p.setBrush(Qt::NoBrush);
        const int textLeft = area.left() + kCardNameDot + kCardTextGap;
        drawIn(QRect(textLeft, area.top(), area.right() + 1 - textLeft, area.height()), fonts.who,
               frozen ? kColorLastText : you ? kColorYou : kColorText, stripLineNameText(card, name));
    }

    if (!parts.clock.isNull()) { drawIn(parts.clock, fonts.clock, kColorDim, clockText(card.clockMs)); }

    if (!parts.note.isNull()) {
        const bool waiting = stripLineNoteWaits(card);
        QRect area = parts.note;
        if (waiting) {
            paintRoundtableGlyph(p, QPointF(area.left() + 4.0, area.top() + area.height() / 2.0), 8.0,
                                 static_cast<int>(RoundtableGlyph::Waiting));
            area.setLeft(area.left() + kStripLineNoteIndent);
        }
        drawIn(area, fonts.small, waiting ? kColorUnknown : kColorDim,
               fonts.smallMetrics.elidedText(stripLineNoteText(card), Qt::ElideRight, std::max(0, area.width())));
    }

    // Each reading: who, value, age, and the meter under them (D11).
    const int rowLine = cardLine(kCardRowLine, fonts.whoMetrics);
    for (qsizetype i = 0; i < parts.readings.size() && i < card.rows.size(); ++i) {
        const QRect& area = parts.readings.at(i);
        paintCardRow(p, fonts.rows, card, card.rows.at(i), area.left(), area.right() + 1, area.top(), rowLine, format,
                     QString(), fonts.ageColumn);
    }

    const int more = static_cast<int>(card.rows.size()) - static_cast<int>(parts.readings.size());
    if (!parts.more.isNull() && more > 0) { drawIn(parts.more, fonts.small, kColorFrequency, stripLineMoreText(more)); }

    p.restore();
}

namespace {

constexpr int kViewSectionGap = 4;   // .rc-insp .rc__body
constexpr int kViewPadTop = 4;       // .rc-insp .rc__body
constexpr int kViewPadSide = 8;
constexpr int kViewHeadLine = 26;    // .ins-head
constexpr int kViewBackLine = 22;    // .ins-view button
constexpr int kViewBackSide = 8;     // its side padding and border
constexpr int kViewFade = 22;        // .ins-scroll.has-more
constexpr int kViewFadeSlack = 2;
constexpr int kViewPersonLine = 14;  // .pk-p
constexpr int kViewPersonGap = 2;    // .pk-people
constexpr int kViewFoldMinNames = 40;  // a list by mode with less room than this for its callsigns is left out
constexpr int kViewVoiceGap = 8;     // after the longest mode name, in the lists by mode
constexpr int kViewPersonGlyph = 11;
constexpr int kViewOffsetMinWidth = 46;  // .pk-o
constexpr int kViewHeadButtons = 60;  // .rc-insp .rc__f's margin, then ⋯ and close with their gaps
const QColor kColorViewSub(0x79, 0xa8, 0xd2);  // .pk-sub, .ins-view
const QColor kColorViewFade(10, 10, 12);       // the card's fill, solid at the cut
const QColor kColorKeyedText = kColorTalking;

// A group's names under each other in as many lines as they need, broken only
// between names.
QStringList wrapNames(const QStringList& names, const QFontMetrics& metrics, int width)
{
    QStringList lines;
    for (qsizetype i = 0; i < names.size(); ++i) {
        const QString name = i + 1 < names.size() ? names.at(i) + QLatin1Char(',') : names.at(i);
        const QString longer = lines.isEmpty() ? name : lines.last() + QLatin1Char(' ') + name;
        if (lines.isEmpty() || metrics.horizontalAdvance(longer) > width) {
            lines.append(name);
        } else {
            lines.last() = longer;
        }
    }
    return lines;
}

QString viewCaptionText(const RoundtableCardModel& card)
{
    return cardCaptionText(card);
}

// Walks the view's words top to bottom. With a painter it draws them; without
// one it only measures, so the height and the drawing can never disagree. The
// head stays put; everything under it moves by `scrollY` and is cut at
// `bodyHeight`, with a fade while more lies below. A negative `bodyHeight` shows
// the whole body with no cut.
RoundtableViewLayout runRoundtableView(QPainter* p, const RoundtableViewModel& view, const QRect& rect, bool foldPeople,
                                       int scrollY, int bodyHeight, const QPaintDevice* device)
{
    using Kind = RoundtableCardModel::Kind;
    const RoundtableCardModel& card = view.card;
    const bool frozen = card.frozen;
    const QFont whoFont = cardFont(device, 13, QFont::Bold);
    const QFont smallFont = cardFont(device, 10, QFont::Medium);
    const QFont personFont = cardFont(device, 11, QFont::DemiBold);
    const QFont viewingFont = cardFont(device, 11, QFont::Medium);
    const QFont clockFont = cardFont(device, 10, QFont::DemiBold, true);
    const QFontMetrics fm(cardFont(device, 12, QFont::Bold), device);
    const QFontMetrics whoMetrics(whoFont, device);
    const QFontMetrics smallMetrics(smallFont, device);
    const QFontMetrics personMetrics(personFont, device);
    const QFontMetrics viewingMetrics(viewingFont, device);
    const QFontMetrics clockMetrics(clockFont, device);
    const auto line = [&fm](int base) { return cardLine(base, fm); };

    const int bodyLeft = rect.left() + kCardBorder + kViewPadSide;
    const int bodyRight = rect.left() + rect.width() - kCardBorder - kViewPadSide;
    const int bodyWidth = bodyRight - bodyLeft;
    int y = rect.top() + kCardBorder + kCardRail + kViewPadTop;

    RoundtableViewLayout layout;
    layout.backWidth = personMetrics.horizontalAdvance(roundtableViewBackText()) + 2 * kViewBackSide;

    // Head: glyph, who, clock on any live turn, frequency, room for ⋯ and close.
    {
        const int h = std::max(kViewHeadLine, line(kCardHeadLine));
        if (p != nullptr) {
            paintRoundtableGlyph(*p, QPointF(bodyLeft + kCardGlyphSize / 2.0, y + h / 2.0), kCardGlyphSize,
                                 cardGlyph(card), frozen || cardIsLast(card), false);
            const int textLeft = bodyLeft + static_cast<int>(kCardGlyphSize) + kCardTextGap;
            const QString frequency = roundtableFrequencyText(static_cast<qint64>(card.hz));
            const int frequencyWidth = clockMetrics.horizontalAdvance(frequency);
            const int frequencyRight = bodyRight - kViewHeadButtons;
            // A dropped link has no live clock (D7).
            const bool live = !frozen && !cardIsLast(card) && card.kind != Kind::Quiet && card.clockMs > 0;
            const QString clock = live ? clockText(card.clockMs) : QString();
            int clockWidth = live ? clockMetrics.horizontalAdvance(clock) + kCardTextGap : 0;
            const int space = std::max(0, frequencyRight - textLeft - frequencyWidth - kCardTextGap);
            // The talker's mode. A long callsign beside a long mode takes the
            // clock's room, then the mode's: it stands under On frequency too.
            const QString headText = roundtableViewHeadText(view);
            const int headWidth = whoMetrics.horizontalAdvance(headText);
            QString mode = card.kind == Kind::LastTalker && !view.mine ? QString() : roundtableCardVoiceText(card);
            int modeWidth = mode.isEmpty() ? 0 : personMetrics.horizontalAdvance(mode) + 1 + kCardTextGap;
            if (modeWidth > 0 && headWidth + modeWidth + clockWidth > space) { clockWidth = 0; }
            if (headWidth + modeWidth > space) {
                mode.clear();
                modeWidth = 0;
            }
            const int room = std::max(0, space - clockWidth - modeWidth);
            const QString who = whoMetrics.elidedText(headText, Qt::ElideRight, room);
            const int whoWidth = whoMetrics.horizontalAdvance(who);
            p->setFont(whoFont);
            p->setPen(card.kind == Kind::LastTalker ? kColorLastText : cardWhoColor(card));
            p->drawText(QRect(textLeft, y, room, h), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, who);
            if (!mode.isEmpty()) {
                p->setFont(personFont);
                p->setPen(frozen || cardIsLast(card) ? kColorDim : kColorVoice);
                p->drawText(QRect(textLeft + whoWidth + kCardTextGap, y, modeWidth, h),
                            Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, mode);
            }
            p->setFont(clockFont);
            if (clockWidth > 0) {
                p->setPen(kColorDim);
                p->drawText(QRect(textLeft + whoWidth + modeWidth + kCardTextGap, y, clockWidth, h),
                            Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, clock);
            }
            p->setPen(frozen ? kColorDim : kColorFrequency);
            p->drawText(QRect(frequencyRight - frequencyWidth, y, frequencyWidth, h),
                        Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, frequency);
        }
        y += h;
    }

    // Under the name this radio decoded: where it comes from.
    if (!card.decoded.isEmpty() && (card.kind == Kind::Unknown || (card.kind == Kind::LastTalker && view.mine))) {
        const int h = line(kCardSmallLine);
        if (p != nullptr) {
            p->setFont(smallFont);
            p->setPen(kColorDim);
            p->drawText(QRect(bodyLeft, y, bodyWidth, h), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        smallMetrics.elidedText(roundtableDecodedNoteText(), Qt::ElideRight, bodyWidth));
        }
        y += h;
    }

    // Another frequency says so, with Back beside it (the widget's). Your own says
    // only what its card would, as a turn ending. A dropped link's line is the body's.
    const QString subText = roundtableViewSubText(view);
    const bool ownNote = view.mine && !frozen && !card.note.isEmpty();
    if (!view.mine) {
        y += kViewSectionGap;
        layout.viewingTop = y - rect.top();
        if (p != nullptr) {
            const int room = std::max(0, bodyWidth - layout.backWidth - kCardTextGap);
            p->setFont(viewingFont);
            p->setPen(kColorViewSub);
            p->drawText(QRect(bodyLeft, y, room, kViewBackLine), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        viewingMetrics.elidedText(subText, Qt::ElideRight, room));
        }
        y += kViewBackLine;
    } else if (ownNote) {
        y += kViewSectionGap;
        const int h = line(kCardSmallLine);
        if (p != nullptr) {
            p->setFont(smallFont);
            p->setPen(kColorViewSub);
            p->drawText(QRect(bodyLeft, y, bodyWidth, h), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        smallMetrics.elidedText(card.note, Qt::ElideRight, bodyWidth));
        }
        y += h;
    }
    y += kViewSectionGap;
    const int bodyTop = y;
    layout.head = bodyTop - rect.top();

    // Everything below moves with the wheel and stops at the cut.
    const bool cut = p != nullptr && bodyHeight >= 0;
    if (cut) {
        p->save();
        p->setClipRect(QRect(rect.left() + kCardBorder, bodyTop, rect.width() - 2 * kCardBorder, bodyHeight),
                       Qt::IntersectClip);
    }
    if (p != nullptr) { y -= scrollY; }
    const int contentTop = y;

    int gap = 0;
    const auto smallLine = [&](const QString& text, const QColor& color, int indent = 0) {
        y += gap;
        gap = kViewSectionGap;
        const int h = line(kCardSmallLine);
        if (p != nullptr) {
            p->setFont(smallFont);
            p->setPen(color);
            p->drawText(QRect(bodyLeft + indent, y, bodyWidth - indent, h),
                        Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        smallMetrics.elidedText(text, Qt::ElideRight, bodyWidth - indent));
        }
        y += h;
    };
    const auto caption = [&](const QString& left, const QString& right, const QColor& leftColor) {
        y += gap;
        gap = kViewSectionGap;
        const int h = line(kCardCaption);
        if (p != nullptr) {
            p->setPen(QPen(kColorRule, 1));
            p->drawLine(QPointF(bodyLeft, y + 0.5), QPointF(bodyRight, y + 0.5));
            const QRect captionRect(bodyLeft, y + 4, bodyWidth, h - 4);
            p->setFont(smallFont);
            p->setPen(kColorDim);
            p->drawText(captionRect, Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, right);
            p->setPen(leftColor);
            p->drawText(captionRect, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, left);
        }
        y += h;
    };

    const QString link = ownNote ? QString() : roundtableViewLinkText(card);
    if (!link.isEmpty()) {
        const bool waiting = card.note == QLatin1String("Reconnecting");
        if (waiting && p != nullptr) {
            paintRoundtableGlyph(*p, QPointF(bodyLeft + 4.0, y + gap + line(kCardSmallLine) / 2.0), 8.0,
                                 static_cast<int>(RoundtableGlyph::Waiting));
        }
        smallLine(link, waiting ? kColorUnknown : kColorDim, waiting ? 12 : 0);
    }

    // On frequency: each station, "keyed", and its offset from the viewed frequency.
    caption(QStringLiteral("On frequency · %1").arg(card.onFrequency.size()), QStringLiteral("Tuned"), kColorDim);
    if (card.onFrequency.isEmpty()) {
        smallLine(QStringLiteral("Nobody here"), kColorDim);
    }
    const int personLine = line(kViewPersonLine);
    // A short pan keeps the readings in view: everyone not keyed folds to one line (D19).
    QStringList alsoHere;
    int peopleDrawn = 0;
    // On a digital voice frequency whoever is not talking is listed by mode.
    const bool byMode = card.digital && !foldPeople;
    QVector<RoundtableCardPerson> listening;
    const int peopleTop = y;
    for (qsizetype i = 0; i < card.onFrequency.size(); ++i) {
        const RoundtableCardPerson& person = card.onFrequency.at(i);
        if (card.digital && !person.keyed) {
            listening.append(person);
            continue;
        }
        if (foldPeople && !person.keyed) {
            alsoHere.append(person.you ? QStringLiteral("You") : person.name);
            continue;
        }
        y += peopleDrawn == 0 ? kViewSectionGap : kViewPersonGap;
        ++peopleDrawn;
        if (p != nullptr) {
            const int glyph = !person.keyed ? static_cast<int>(RoundtableGlyph::Quiet)
                : card.kind == Kind::Double ? static_cast<int>(RoundtableGlyph::Doubled)
                : person.you ? static_cast<int>(RoundtableGlyph::You) : static_cast<int>(RoundtableGlyph::Talking);
            paintRoundtableGlyph(*p, QPointF(bodyLeft + kViewPersonGlyph / 2.0, y + personLine / 2.0), kCardGlyphSize,
                                 glyph, frozen, false);
            const QString offset = roundtableViewOffsetText(person.offsetHz);
            const int offsetWidth = std::max(kViewOffsetMinWidth, smallMetrics.horizontalAdvance(offset));
            const int offsetLeft = bodyRight - offsetWidth;
            p->setFont(smallFont);
            p->setPen(kColorDim);
            p->drawText(QRect(offsetLeft, y, offsetWidth, personLine),
                        Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, offset);
            int nameRight = offsetLeft - kCardTextGap;
            if (person.keyed) {
                const QString keyed = QStringLiteral("keyed");
                const int keyedWidth = smallMetrics.horizontalAdvance(keyed);
                nameRight -= keyedWidth;
                p->setPen(frozen ? kColorDim : card.kind == Kind::Double ? kColorDoubleText : kColorKeyedText);
                p->drawText(QRect(nameRight, y, keyedWidth + 1, personLine),
                            Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, keyed);
                nameRight -= kCardTextGap;
            }
            const int nameLeft = bodyLeft + kViewPersonGlyph + kCardTextGap;
            p->setFont(personFont);
            if (card.digital) {
                // The mode right after the callsign, which gives way when both cannot fit.
                const QString mode = voiceDisplayName(person.voice);
                const int modeWidth = personMetrics.horizontalAdvance(mode) + 1;
                const int nameWidth = personMetrics.horizontalAdvance(person.you ? QStringLiteral("You") : person.name);
                const int modeLeft = std::min(nameLeft + nameWidth + kCardTextGap, nameRight - modeWidth);
                p->setPen(frozen ? kColorDim : kColorVoice);
                p->drawText(QRect(modeLeft, y, modeWidth, personLine),
                            Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, mode);
                nameRight = modeLeft - kCardTextGap;
            }
            p->setPen(person.keyed && !frozen ? kColorText : kColorLastText);
            // A callsign that does not fit is cut, never overlapped.
            p->drawText(QRect(nameLeft, y, std::max(0, nameRight - nameLeft), personLine),
                        Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        person.you ? QStringLiteral("You") : person.name);
        }
        y += personLine;
    }
    if (byMode && !card.onFrequency.isEmpty()) {
        const int modeColumn = widestVoice(personMetrics) + kViewVoiceGap;
        const int namesWidth = bodyWidth - modeColumn;
        const auto linesOf = [&](const RoundtableVoiceGroup& group) {
            return wrapNames(group.names, viewingMetrics, namesWidth);
        };
        for (const RoundtableVoiceGroup& group : roundtableVoiceGroups(listening)) {
            y += peopleDrawn == 0 ? kViewSectionGap : kViewPersonGap;
            ++peopleDrawn;
            const QStringList lines = linesOf(group);
            if (p != nullptr) {
                p->setFont(personFont);
                p->setPen(frozen ? kColorDim : kColorVoice);
                p->drawText(QRect(bodyLeft, y, modeColumn, personLine),
                            Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, group.mode);
                p->setFont(viewingFont);
                p->setPen(kColorLastText);
                for (qsizetype i = 0; i < lines.size(); ++i) {
                    p->drawText(QRect(bodyLeft + modeColumn, y + static_cast<int>(i) * personLine, namesWidth, personLine),
                                Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                                viewingMetrics.elidedText(lines.at(i), Qt::ElideRight, namesWidth));
                }
            }
            y += static_cast<int>(lines.size()) * personLine;
        }
        // A station leaves its mode's list to talk and comes back after: room for
        // one talker and for everyone in a list keeps the card the same height.
        int reserve = kViewSectionGap + personLine;
        for (const RoundtableVoiceGroup& group : roundtableVoiceGroups(card.onFrequency)) {
            reserve += kViewPersonGap + static_cast<int>(linesOf(group).size()) * personLine;
        }
        y = std::max(y, peopleTop + reserve);
    }
    if (card.digital && foldPeople && !card.onFrequency.isEmpty()) {
        // The same lists run together on at most three lines, "NORA V2 W1TLK  PACE V1
        // K4ABC", with their room kept whoever talks.
        const int linesTop = std::max(y, peopleTop + kViewSectionGap + personLine) + kViewPersonGap;
        const auto flow = [&](const QVector<RoundtableVoiceGroup>& groups, bool draw) {
            int x = 0;
            int lineAt = 0;
            constexpr int kLastLine = 2;
            for (const RoundtableVoiceGroup& group : groups) {
                const QString names = group.names.join(QStringLiteral(", "));
                const int modeWidth = personMetrics.horizontalAdvance(group.mode) + kCardTextGap;
                const int width = modeWidth + viewingMetrics.horizontalAdvance(names) + 1;
                if (x > 0 && x + width > bodyWidth && lineAt < kLastLine) {
                    x = 0;
                    ++lineAt;
                }
                const int room = bodyWidth - x;
                if (room < std::min(width, modeWidth + kViewFoldMinNames)) {
                    break;
                }
                if (draw) {
                    const int top = linesTop + lineAt * personLine;
                    p->setFont(personFont);
                    p->setPen(frozen ? kColorDim : kColorVoice);
                    p->drawText(QRect(bodyLeft + x, top, modeWidth, personLine),
                                Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, group.mode);
                    p->setFont(viewingFont);
                    p->setPen(kColorDim);
                    p->drawText(QRect(bodyLeft + x + modeWidth, top, room - modeWidth, personLine),
                                Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                                viewingMetrics.elidedText(names, Qt::ElideRight, room - modeWidth));
                }
                x += width + kViewVoiceGap;
            }
            return lineAt + 1;
        };
        if (p != nullptr) {
            flow(roundtableVoiceGroups(listening), true);
        }
        y = linesTop + flow(roundtableVoiceGroups(card.onFrequency), false) * personLine;
    }
    if (!alsoHere.isEmpty()) {
        y += peopleDrawn == 0 ? kViewSectionGap : kViewPersonGap;
        if (p != nullptr) {
            const QString text = QStringLiteral("Also here · ") + alsoHere.join(QStringLiteral(", "));
            p->setFont(viewingFont);
            p->setPen(kColorDim);
            p->drawText(QRect(bodyLeft, y, bodyWidth, personLine), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                        viewingMetrics.elidedText(text, Qt::ElideRight, bodyWidth));
        }
        y += personLine;
    }

    // The readings, as the card's rows, with the path unless D2 blanks it.
    const QVector<RoundtableCardRow> rows = roundtableViewRows(view);
    const QString unit = view.format == QLatin1String("S-units") ? QStringLiteral("S")
        : view.format == QLatin1String("Both") ? QStringLiteral("S / dBm") : QStringLiteral("dBm");
    const bool combined = !frozen && card.kind == Kind::Double;
    caption(viewCaptionText(card), unit, combined ? kColorDoubleText : kColorDim);
    const int rowCount = static_cast<int>(rows.size());
    if (rows.isEmpty()) {
        smallLine(QStringLiteral("No readings"), kColorDim);
    } else {
        const bool showPath = card.kind != Kind::Double && card.kind != Kind::LastDouble && card.kind != Kind::Unknown;
        const int rowLine = line(kCardRowLine);
        if (p == nullptr) {
            y += kViewSectionGap + rowCount * (rowLine + 1 + kCardMeter) + (rowCount - 1) * kCardRowGap;
        } else {
            const CardRowFonts rowFonts(device);
            for (int i = 0; i < rowCount; ++i) {
                y += i == 0 ? kViewSectionGap : kCardRowGap;
                const RoundtableCardRow& row = rows.at(i);
                y += paintCardRow(*p, rowFonts, card, row, bodyLeft, bodyRight, y, rowLine, view.format,
                                  showPath ? roundtableViewPathText(row, view.miles, view.bearing) : QString());
            }
        }
    }
    layout.total = layout.head + (y - contentTop);
    if (cut) {
        p->restore();
        // Rows below the cut say so with a fade (overlay.js renderIns).
        if (layout.total - layout.head - scrollY - bodyHeight > kViewFadeSlack && bodyHeight > 0) {
            const int fade = roundtableViewFadeHeight(bodyHeight);
            const QRect band(rect.left() + kCardBorder, bodyTop + bodyHeight - fade, rect.width() - 2 * kCardBorder, fade);
            QColor clear = kColorViewFade;
            clear.setAlpha(0);
            QLinearGradient gradient(0.0, band.top(), 0.0, band.top() + band.height());
            gradient.setColorAt(0.0, clear);
            gradient.setColorAt(1.0, kColorViewFade);
            p->fillRect(band, gradient);
        }
    }
    return layout;
}

} // namespace

int roundtableViewFadeHeight(int bodyHeight)
{
    return std::min(kViewFade, bodyHeight / 2);
}

QString roundtableCardVoiceText(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    if ((card.kind == Kind::Unknown || card.kind == Kind::LastTalker) && !card.decoded.isEmpty()) {
        return card.decoded.mode;
    }
    const bool named = card.kind == Kind::You
        || ((card.kind == Kind::Talking || card.kind == Kind::LastTalker) && !card.keyed.isEmpty());
    return card.digital && named ? voiceDisplayName(card.voice) : QString();
}

QString roundtableVoiceText(const QJsonObject& station, const QString& family)
{
    return isDigitalVoiceFamily(family)
        ? voiceDisplayName(knownVoiceName(station.value(QStringLiteral("voice")).toString(), family)) : QString();
}

QColor roundtableVoiceColor()
{
    return kColorVoice;
}

QVector<RoundtableVoiceGroup> roundtableVoiceGroups(const QVector<RoundtableCardPerson>& people)
{
    QVector<RoundtableVoiceGroup> groups;
    for (const QString& mode : voiceDisplayOrder()) {
        RoundtableVoiceGroup group{mode, {}};
        for (const RoundtableCardPerson& person : people) {
            if (voiceDisplayName(person.voice) != mode) { continue; }
            QString name = person.you ? QStringLiteral("You") : person.name;
            // On this exact frequency goes without saying; anywhere else is said.
            if (person.offsetHz != 0) { name += QLatin1Char(' ') + roundtableViewOffsetText(person.offsetHz); }
            group.names.append(name);
        }
        if (!group.names.isEmpty()) { groups.append(group); }
    }
    return groups;
}

QString roundtableViewHeadText(const RoundtableCardModel& card)
{
    using Kind = RoundtableCardModel::Kind;
    switch (card.kind) {
    case Kind::Quiet:
    case Kind::LastTalker:
        return QStringLiteral("Nobody talking");
    case Kind::Unknown:
        return card.decoded.isEmpty() ? QStringLiteral("Unknown signal") : card.decoded.callsign;
    default:
        return cardHeadText(card);
    }
}

QString roundtableViewHeadText(const RoundtableViewModel& view)
{
    // Your own frequency keeps its last talker's name, as your card does (overlay.js mineData).
    if (view.mine && view.card.kind == RoundtableCardModel::Kind::LastTalker) { return cardHeadText(view.card); }
    return roundtableViewHeadText(view.card);
}

QString roundtableViewBackText()
{
    return QStringLiteral("‹ Back to my slice");
}

QString roundtableViewSubText(const RoundtableViewModel& view)
{
    if (view.mine) { return QString(); }
    const double awayKhz = (static_cast<double>(view.card.hz) - static_cast<double>(view.sliceHz)) / 1000.0;
    QString text = QStringLiteral("Viewing");
    // A window that controls no slice has nothing to be away from.
    if (!view.sliceName.isEmpty() && std::abs(awayKhz) >= 0.05) {
        // The board writes a true minus sign.
        text += QStringLiteral(" · %1%2 kHz")
                    .arg(awayKhz > 0 ? QStringLiteral("+") : QString(QChar(0x2212)))
                    .arg(std::abs(awayKhz), 0, 'f', 1);
    }
    return text;
}

QString roundtableViewLinkText(const RoundtableCardModel& card)
{
    if (card.note == QLatin1String("Reconnecting")) { return QStringLiteral("Reconnecting · last known"); }
    if (card.note.startsWith(QLatin1String("Offline"))) { return card.note + QStringLiteral(" · last known"); }
    return card.note;
}

QString roundtableViewOffsetText(qint64 offsetHz)
{
    if (offsetHz == 0) { return QStringLiteral("on freq"); }
    return QStringLiteral("%1%2 Hz")
        .arg(offsetHz > 0 ? QStringLiteral("+") : QString(QChar(0x2212)))
        .arg(std::abs(offsetHz));
}

QString roundtableViewPathText(const RoundtableCardRow& row, bool miles, bool bearing)
{
    QStringList parts;
    if (row.km) {
        // Same conversion as the Roundtable panel's path column.
        constexpr double kKmPerMile = 1.609344;
        const qint64 distance = std::llround(*row.km / (miles ? kKmPerMile : 1.0));
        parts.append(QStringLiteral("%1 %2").arg(QLocale().toString(distance), miles ? QStringLiteral("mi") : QStringLiteral("km")));
    }
    if (bearing && row.bearingDeg && *row.bearingDeg >= 0 && *row.bearingDeg < 360) {
        parts.append(QStringLiteral("%1°").arg(*row.bearingDeg, 3, 10, QLatin1Char('0')));
    }
    return parts.join(QLatin1Char(' '));
}

QVector<RoundtableCardRow> roundtableViewRows(const RoundtableViewModel& view)
{
    using Kind = RoundtableCardModel::Kind;
    const RoundtableCardModel& card = view.card;
    QVector<RoundtableCardRow> rows;
    rows.reserve(card.rows.size() + 1);
    const bool onAir = card.kind == Kind::Talking || card.kind == Kind::You || card.kind == Kind::Double
        || card.kind == Kind::Unknown;
    // Your pan speaks only for now, so it stays out of a frozen card (D7), and your
    // own frequency has no use for it (D22). Its row stays while nobody is on the
    // air or the pan has no level there, with a dash, so the view keeps its height.
    if (!card.frozen && !view.mine) {
        RoundtableCardRow pan;
        pan.label = QStringLiteral("Your pan");
        pan.you = true;
        pan.reported = onAir && view.panDbm.has_value();
        pan.dbm = pan.reported ? *view.panDbm : kMeterFloorDbm;
        pan.peakDbm = pan.reported ? view.panPeakDbm : pan.dbm;
        pan.hasPeak = pan.reported;
        rows.append(pan);
    }
    rows += card.rows;
    return rows;
}

RoundtableViewLayout roundtableViewLayout(const RoundtableViewModel& view, int width, bool foldPeople,
                                          const QPaintDevice* device)
{
    return runRoundtableView(nullptr, view, QRect(0, 0, width, 0), foldPeople, 0, -1, device);
}

RoundtableViewLayout paintRoundtableView(QPainter& p, const RoundtableViewModel& view, const QRect& rect, bool foldPeople,
                                         int scrollY, int bodyHeight)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const bool dimmed = view.card.note == QLatin1String("You are hidden");
    if (dimmed) { p.setOpacity(p.opacity() * kCardDimmedOpacity); }
    paintCardFrame(p, rect, view.card, dimmed);
    const RoundtableViewLayout layout = runRoundtableView(&p, view, rect, foldPeople, scrollY, bodyHeight, p.device());
    p.restore();
    return layout;
}

namespace {

constexpr int kFoldRowHeight = 28;  // .ins-fr
constexpr int kFoldRowGap = 2;      // .ins-list
constexpr int kFoldRowPad = 5;      // .ins-fr
constexpr int kFoldColumnGap = 7;   // .ins-fr
constexpr int kFoldGlyphColumn = 11;
const QColor kColorFoldFrequency(0x79, 0xa8, 0xd2);  // .ins-fr__f
const QColor kColorFoldHover(0x1e, 0x3d, 0x5f);      // .ins-fr:hover
const QColor kColorFoldName(0xdc, 0xdc, 0xe1);       // .ins-fr

} // namespace

int roundtableFoldListBodyTop()
{
    return kCardBorder + kCardRail + kViewPadTop + kViewHeadLine;
}

int roundtableFoldListHeight(int rows)
{
    const int body = rows > 0 ? rows * kFoldRowHeight + (rows - 1) * kFoldRowGap : 0;
    return roundtableFoldListBodyTop() + body + kViewPadTop + kCardBorder;
}

int roundtableFoldListRowAt(const QPoint& pos, const QRect& rect, int rows, int scrollY)
{
    const int top = rect.top() + roundtableFoldListBodyTop();
    if (pos.y() < top || pos.x() < rect.left() || pos.x() > rect.right()) {
        return -1;
    }
    const int y = pos.y() - top + scrollY;
    const int row = y / (kFoldRowHeight + kFoldRowGap);
    return row < rows && y % (kFoldRowHeight + kFoldRowGap) < kFoldRowHeight ? row : -1;
}

void paintRoundtableFoldList(QPainter& p, const QVector<RoundtableFoldRow>& rows, const QRect& rect, int hoverRow, int scrollY)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    paintCardFrame(p, rect, RoundtableCardModel{}, false);
    const QFont headFont = cardFont(p.device(), 13, QFont::Bold);
    const QFont nameFont = cardFont(p.device(), 12, QFont::DemiBold);
    const QFont frequencyFont = cardFont(p.device(), 11, QFont::DemiBold, true);
    const QFontMetrics nameMetrics(nameFont, p.device());
    const QFontMetrics frequencyMetrics(frequencyFont, p.device());
    const int left = rect.left() + kCardBorder + kViewPadSide;
    const int right = rect.left() + rect.width() - kCardBorder - kViewPadSide;
    p.setFont(headFont);
    p.setPen(kColorFoldName);
    p.drawText(QRect(left, rect.top() + kCardBorder + kCardRail + kViewPadTop, right - left - kViewHeadButtons, kViewHeadLine),
               Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
               QStringLiteral("%1 frequencies").arg(rows.size()));

    const int bodyTop = rect.top() + roundtableFoldListBodyTop();
    const int bodyHeight = std::max(0, rect.top() + rect.height() - kCardBorder - bodyTop);
    p.save();
    p.setClipRect(QRect(rect.left() + kCardBorder, bodyTop, rect.width() - 2 * kCardBorder, bodyHeight), Qt::IntersectClip);
    int y = bodyTop - scrollY;
    const QString chevron(QChar(0x203a));
    for (qsizetype i = 0; i < rows.size(); ++i, y += kFoldRowHeight + kFoldRowGap) {
        const RoundtableFoldRow& row = rows.at(i);
        const QRect line(left, y, right - left, kFoldRowHeight);
        if (i == hoverRow) {
            p.setPen(Qt::NoPen);
            p.setBrush(kColorFoldHover);
            p.drawRoundedRect(line, 4, 4);
        }
        int x = line.left() + kFoldRowPad;
        paintRoundtableGlyph(p, QPointF(x + kFoldGlyphColumn / 2.0, line.center().y() + 0.5), kCardGlyphSize, row.state,
                             row.frozen, row.dimmed);
        x += kFoldGlyphColumn + kFoldColumnGap;
        const QString frequency = roundtableFrequencyText(row.hz);
        p.setFont(frequencyFont);
        p.setPen(kColorFoldFrequency);
        const int frequencyWidth = frequencyMetrics.horizontalAdvance(frequency);
        p.drawText(QRect(x, line.top(), frequencyWidth, line.height()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, frequency);
        x += frequencyWidth + kFoldColumnGap;
        const int chevronWidth = nameMetrics.horizontalAdvance(chevron);
        const int chevronLeft = line.right() - kFoldRowPad - chevronWidth;
        p.setFont(nameFont);
        p.setPen(kColorDim);
        p.drawText(QRect(chevronLeft, line.top(), chevronWidth + 1, line.height()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, chevron);
        p.setPen(kColorFoldName);
        const int room = std::max(0, chevronLeft - kFoldColumnGap - x);
        p.drawText(QRect(x, line.top(), room, line.height()), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                   nameMetrics.elidedText(row.who, Qt::ElideRight, room));
    }
    p.restore();
    p.restore();
}

QList<RoundtableTag> roundtableMergeDoubleTags(const QList<RoundtableTag>& tags)
{
    const auto sourcesOf = [](const RoundtableTag& tag) {
        QSet<QString> found;
        for (const QJsonValue& value : tag.stations) {
            const QString source = value.toObject().value(QStringLiteral("sourceRoom")).toString();
            if (!source.isEmpty()) { found.insert(source); }
        }
        return found;
    };
    QList<RoundtableTag> out;
    out.reserve(tags.size());
    QList<QSet<QString>> sources;
    sources.reserve(tags.size());
    for (const RoundtableTag& tag : tags) {
        const QSet<QString> source = tag.state == static_cast<int>(RoundtableGlyph::Doubled) ? sourcesOf(tag) : QSet<QString>();
        bool merged = false;
        if (!source.isEmpty()) {
            for (qsizetype i = 0; i < out.size() && !merged; ++i) {
                RoundtableTag& kept = out[i];
                // One double in one source room, even with no names known yet
                // or a frequency that holds stations of another room as well.
                if (!sources.at(i).intersects(source)
                    || (!tag.keyed.isEmpty() && !kept.keyed.isEmpty()
                        && std::none_of(tag.keyed.cbegin(), tag.keyed.cend(),
                                        [&kept](const QString& name) { return kept.keyed.contains(name); }))) {
                    continue;
                }
                for (const QString& name : tag.keyed) {
                    if (!kept.keyed.contains(name)) { kept.keyed.append(name); }
                }
                for (const QJsonValue& station : tag.stations) { kept.stations.append(station); }
                kept.members = static_cast<int>(kept.stations.size());
                kept.mine = kept.mine || tag.mine;
                kept.active = kept.active || tag.active;
                kept.mentionsMe = kept.mentionsMe || tag.mentionsMe;
                kept.mergedHz.append(tag.hz);
                merged = true;
            }
        }
        if (!merged) {
            out.append(tag);
            sources.append(source);
        }
    }
    return out;
}

} // namespace NereusSDR
