#pragma once

// no-port-check: NereusSDR-original guidance for the desktop mode pickers.
// Modification history (NereusSDR):
//   2027-01-01 - HeardVoiceView: the digital voice mode heard, for the flag and
//                the panel (R-DV-19). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-31 - One table of the digital voice modes for every mode picker, with
//                NORA V2, PACE V1 and MONDRIAN. J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-12-17 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "core/session/IStationLink.h"
#include "models/DigitalVoiceHeard.h"
#include "models/SliceModel.h"
#include "models/RadioModel.h"
#include <QPointer>
#include "gui/QtCocoaAccessibleTableCache.h"

#include <QComboBox>
#include <QStandardItemModel>

namespace NereusSDR {

// The digital voice modes as every picker lists them, in this order. The
// compact VFO, saved modes and CAT keep SliceModel::modeName().
struct DigitalVoiceChoice {
    DSPMode mode;
    const char* label;      // in a list of modes
    const char* panelLabel; // under Transmit in the Digital Voice panel
    const char* tip;
};

// RADE's sideband advice: freedv/freedv-gui USER_MANUAL.md:314 [@810f8ae]. USB
// is the starting point on every band. Match LSB explicitly for existing contacts.
inline constexpr DigitalVoiceChoice kDigitalVoiceChoices[] = {
    {DSPMode::RADE_U, "RADE V1 (USB)", "RADE V1 USB", "USB is recommended on all bands."},
    {DSPMode::RADE2_U, "RADE V2 (USB)", "RADE V2 USB",
     "Experimental RADE v2 speech mode. USB is recommended on all bands."},
    {DSPMode::NORA2, "NORA V2 (USB)", "NORA V2 USB",
     "Experimental narrow digital voice by N4IP. Made for weak signals. USB on all bands."},
    {DSPMode::PACE, "PACE V1 (USB)", "PACE V1 USB",
     "Experimental digital voice by N4IP for the weakest signals. Your voice arrives a little later. "
     "USB on all bands."},
    {DSPMode::MONDRIAN, "MONDRIAN (USB)", "MONDRIAN USB",
     "Experimental wide digital voice by N4IP. Sounds best on good signals. USB on all bands."},
    {DSPMode::RADE_L, "RADE V1 (LSB)", "RADE V1 LSB", "Use LSB when the other operator uses LSB."},
    {DSPMode::RADE2_L, "RADE V2 (LSB)", "RADE V2 LSB",
     "Experimental RADE v2 speech mode. Use LSB when the other operator uses LSB."},
};

// Why this Core does not have a digital voice mode; empty when it does.
inline QString digitalVoiceUnavailableReason(const RadioModel* model, DSPMode mode)
{
    if (!model || model->coreOffersMode(mode)) { return {}; }
    return isRadeDspMode(mode) ? QObject::tr("This Core does not offer RADE V2.")
                               : digitalVoiceNeedsCoreUpdate(mode);
}

// The name in "Bypassed during RADE" and the like: RADE's versions share one.
inline QString digitalVoiceModemName(DSPMode mode)
{
    return isNeuralVoiceDspMode(mode) ? digitalVoiceDisplayName(mode) : QStringLiteral("RADE");
}

inline QString digitalVoiceBypassTip(DSPMode mode)
{
    return QObject::tr("Bypassed during %1 to protect the modem signal. Your settings are saved.")
        .arg(digitalVoiceModemName(mode));
}

// A long tip on two lines: a tip is one line however long, and a line break
// also holds in the Mac's own menus.
inline QString twoLineTip(QString tip)
{
    constexpr qsizetype kOneLineChars = 100;
    if (tip.size() > kOneLineChars) {
        if (const qsizetype space = tip.indexOf(QLatin1Char(' '), tip.size() / 2); space > 0) {
            tip[space] = QLatin1Char('\n');
        }
    }
    return tip;
}

// Grays a row of a list, with the reason as its tip, or gives it back its own.
inline void setChoiceAvailable(QComboBox* combo, int row, const QString& tip, const QString& reason)
{
    combo->setItemData(row, reason.isEmpty() ? twoLineTip(tip) : reason, Qt::ToolTipRole);
    if (auto* items = qobject_cast<QStandardItemModel*>(combo->model())) {
        if (QStandardItem* item = items->item(row)) { item->setEnabled(reason.isEmpty()); }
    }
}

inline QString selectedModeKey(const QComboBox* combo)
{
    return combo->currentData().isValid() ? combo->currentData().toString() : combo->currentText();
}

inline int modePickerIndex(const QComboBox* combo, const QString& key)
{
    const int row = combo->findData(key);
    return row >= 0 ? row : combo->findText(key);
}

// This key is strictly a picker action. It never goes to DSPMode, CAT or the radio.
inline const QString kRadeAutoKey = QStringLiteral("RADE-AUTO");

// Receive policy zero follows TX. Each subsequent group of three encodes
// Auto, USB and LSB for the selected receive version (Auto, V1 or V2).
struct RadeReceiveChoice {
    int version{};
    int sideband{};

    int policy() const { return 1 + 3 * version + sideband; }

    static RadeReceiveChoice from(const SliceModel* slice)
    {
        const int policy = slice->radeReceivePolicy();
        if (policy >= 1 && policy <= 9) {
            return {(policy - 1) / 3, (policy - 1) % 3};
        }
        return {isRade2DspMode(slice->dspMode()) ? 2 : 1,
                isRadeUpperDspMode(slice->dspMode()) ? 1 : 2};
    }
};

inline bool radeAutoActive(const SliceModel* slice)
{
    return slice && isRadeDspMode(slice->dspMode()) && slice->radeReceivePolicy() > 0;
}

inline QString radeCompactName(DSPMode mode)
{
    return (isRade2DspMode(mode) ? QStringLiteral("V2 ") : QStringLiteral("V1 "))
        + (isRadeUpperDspMode(mode) ? QStringLiteral("USB") : QStringLiteral("LSB"));
}

inline QString radeReceiveStatus(const SliceModel* slice)
{
    const QString key = slice->radeDetectedMode();
    const DSPMode mode = SliceModel::modeFromName(key);
    if (!isRadeDspMode(mode) || SliceModel::modeName(mode) != key) {
        return QObject::tr("Searching");
    }
    return QObject::tr("RX %1").arg(radeCompactName(mode));
}

inline bool canChangeRade(const RadioModel* model, const SliceModel* slice)
{
    return model && slice && !slice->locked() && !slice->isReadOnlyListener()
        && !model->isTransmitting() && (model->ownsLocalDsp() || model->isConnected());
}

inline void selectRadeAuto(RadioModel* model, SliceModel* target)
{
    if (!canChangeRade(model, target) || !model->radeAutoAvailable()) {
        return;
    }
    QPointer<SliceModel> slice(target);
    if (!isRadeDspMode(slice->dspMode())) {
        slice->setDspMode(DSPMode::RADE2_U);
    }
    if (slice && isRadeDspMode(slice->dspMode()) && canChangeRade(model, slice)) {
        slice->setRadeReceivePolicy(RadeReceiveChoice{}.policy());
    }
}

// Selecting even the same manual TX mode exits a separate receive policy.
inline void selectManualMode(SliceModel* slice, DSPMode mode)
{
    if (radeAutoActive(slice) && slice->dspMode() == mode) {
        slice->setRadeReceivePolicy(0);
    } else {
        slice->setDspMode(mode);
    }
}

// Why this window cannot show the digital voice mode heard; empty when it can.
inline QString voiceHeardUnavailableReason(const RadioModel* model)
{
    if (!model || model->digitalVoiceHeardAvailable()) { return {}; }
    const IStationLink* const link = model->stationLink();
    return model->isConnected() || (link && link->stationLinkReady())
        ? QObject::tr("Update the Core to use this.") : QObject::tr("Connect to the Core to use this.");
}

// The digital voice mode heard on a slice, as the flag and the panel show it.
struct HeardVoiceView {
    QString name;               // empty: nothing to show
    bool ended{false};
    bool ownMode{false};        // the slice is in it already
    std::optional<DSPMode> mode;
    QString reason;             // why it cannot be chosen

    bool canChoose() const { return mode.has_value() && reason.isEmpty(); }
    bool dimmed() const { return ended || !canChoose(); }
    QString toolTip() const
    {
        if (!canChoose()) { return reason.isEmpty() ? name : reason; }
        return QObject::tr("Heard here. Click to switch this receiver to %1.").arg(name);
    }

    static HeardVoiceView of(const RadioModel* model, const SliceModel* slice)
    {
        HeardVoiceView view;
        if (!slice || (model && (!model->digitalVoiceHeardAvailable() || !model->showDigitalVoiceHeard()))) {
            return view;
        }
        const HeardVoice heard = parseHeardVoice(slice->digitalVoiceHeard());
        if (heard.name.isEmpty()) { return view; }
        const HeardVoiceTarget target = heardVoiceTarget(heard.name, model, slice);
        view.name = heard.name;
        view.ended = heard.ended;
        view.ownMode = digitalVoiceDisplayName(slice->dspMode()) == heard.name;
        view.mode = target.mode;
        view.reason = target.reason;
        return view;
    }
};

// A click on the name: as choosing the mode from the list. `shown` is what the
// operator clicked; a name that changed meanwhile is not chosen.
inline void chooseHeardVoice(const RadioModel* model, SliceModel* slice, const QString& shown)
{
    const HeardVoiceView view = HeardVoiceView::of(model, slice);
    if (view.canChoose() && view.name == shown && !view.ownMode
        && (!radeAutoActive(slice) || canChangeRade(model, slice))) {
        selectManualMode(slice, *view.mode);
    }
}

// RADE Auto, then the table, at the end of a mode list. RADE V2 and RADE Auto
// are listed while the Core offers them; NORA V2, PACE V1 and MONDRIAN always,
// grayed with the reason on a Core without them.
// Call under a signal blocker on capability changes.
inline void refreshDigitalVoiceChoices(QComboBox* combo, const RadioModel* model, bool enableV2)
{
    int position = combo->findData(kRadeAutoKey);
    if (position < 0) { position = combo->findData(SliceModel::modeName(kDigitalVoiceChoices[0].mode)); }
    if (position < 0) { position = combo->count(); }
    // Puts the row at `position`, or takes it out. True when it is there.
    const auto place = [combo, &position](const QString& key, const QString& label, bool listed) {
        const int row = combo->findData(key);
        if (listed == (row >= 0)) { return listed; }
        resetItemsBeforeRowChange(combo);
        if (listed) {
            combo->insertItem(position, label, key);
        } else {
            combo->removeItem(row);
        }
        return listed;
    };
    if (place(kRadeAutoKey, QObject::tr("RADE Auto"), model && model->radeAutoAvailable())) {
        combo->setItemData(position++, QObject::tr("Search both versions and sidebands on receive. "
                                                   "Choose transmit separately in the Digital Voice panel."),
                           Qt::ToolTipRole);
    }
    for (const DigitalVoiceChoice& choice : kDigitalVoiceChoices) {
        const bool listed = !isRade2DspMode(choice.mode) || enableV2;
        if (place(SliceModel::modeName(choice.mode), QString::fromLatin1(choice.label), listed)) {
            setChoiceAvailable(combo, position++, QString::fromLatin1(choice.tip),
                               isNeuralVoiceDspMode(choice.mode)
                                   ? digitalVoiceUnavailableReason(model, choice.mode) : QString());
        }
    }
}

} // namespace NereusSDR
