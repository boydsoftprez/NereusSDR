// =================================================================
// src/gui/SliceFlagPresentationBinding.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-native lifetime boundary for a secondary slice's model-to-flag
// presentation wiring. There is no upstream AetherSDR equivalent for the
// multi-pan flag rehoming lifecycle exercised here (no port check applies).
//
// Modification history (NereusSDR):
//   2026-12-23 - APF type, bandwidth and gain; a new flag shows the slice's
//                 APF. Simo (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-22 -- wireSliceFlagTransverter, by J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-09-21 -- Extracted by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via OpenAI Codex.
//   2026-09-23 -- Frequency, mode, filter, AGC, gain, step and
//                 antenna handlers moved here with the flag as context
//                 (R-R3-30), by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-12-25 -- The flag starts at the slice's present values. Found
//                 and first fixed by Joe Torrey (WD5Y). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-22 -- receiveConflictText names the devices the antenna is kept
//                 for, by J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 -- receiveConflictText and the flag's "Not receiving" line,
//                 by J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "SliceFlagPresentationBinding.h"

#include "core/RxJack.h"
#include "core/SkuUiProfile.h"
#include "core/session/ReceiverPlanner.h"
#include "models/FirstReceiverArbiter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"
#include "widgets/VfoWidget.h"

#include <QObject>
#include <QPointer>

namespace NereusSDR {

QList<QMetaObject::Connection> wireSliceFlagPresentation(
    SliceModel* slice, VfoWidget* flag)
{
    if (!slice || !flag) {
        return {};
    }

    QList<QMetaObject::Connection> connections;
    connections.reserve(17);
    connections.append(QObject::connect(slice, &SliceModel::ritEnabledChanged,
                                         flag, &VfoWidget::setRitEnabled));
    connections.append(QObject::connect(slice, &SliceModel::ritHzChanged,
                                         flag, &VfoWidget::setRitHz));
    connections.append(QObject::connect(slice, &SliceModel::xitEnabledChanged,
                                         flag, &VfoWidget::setXitEnabled));
    connections.append(QObject::connect(slice, &SliceModel::xitHzChanged,
                                         flag, &VfoWidget::setXitHz));
    connections.append(QObject::connect(slice, &SliceModel::snbEnabledChanged,
                                         flag, &VfoWidget::setSnbEnabled));
    connections.append(QObject::connect(slice, &SliceModel::apfEnabledChanged,
                                         flag, &VfoWidget::setApfEnabled));
    connections.append(QObject::connect(slice, &SliceModel::apfTuneHzChanged,
                                         flag, &VfoWidget::setApfTuneHz));
    connections.append(QObject::connect(slice, &SliceModel::apfTypeChanged,
                                         flag, &VfoWidget::setApfType));
    connections.append(QObject::connect(slice, &SliceModel::apfBandwidthHzChanged,
                                         flag, &VfoWidget::setApfBandwidthHz));
    connections.append(QObject::connect(slice, &SliceModel::apfGainChanged,
                                         flag, &VfoWidget::setApfGain));
    // A new flag shows the slice's peak filter before anything changes it.
    flag->setApfTuneHz(slice->apfTuneHz());
    flag->setApfType(slice->apfType());
    flag->setApfBandwidthHz(slice->apfBandwidthHz());
    flag->setApfGain(slice->apfGain());
    flag->setApfEnabled(slice->apfEnabled());
    connections.append(QObject::connect(slice, &SliceModel::mutedChanged,
                                         flag, &VfoWidget::setMuted));
    connections.append(QObject::connect(slice, &SliceModel::audioPanChanged,
                                         flag, &VfoWidget::setAudioPan));
    connections.append(QObject::connect(slice, &SliceModel::ssqlEnabledChanged,
                                         flag, &VfoWidget::setSsqlEnabled));
    connections.append(QObject::connect(slice, &SliceModel::ssqlThreshChanged,
                                         flag, &VfoWidget::setSsqlThresh));
    connections.append(QObject::connect(slice, &SliceModel::agcThresholdChanged,
                                         flag, &VfoWidget::setAgcThreshold));
    connections.append(QObject::connect(slice, &SliceModel::binauralEnabledChanged,
                                         flag, &VfoWidget::setBinauralEnabled));
    connections.append(QObject::connect(slice, &SliceModel::lockedChanged,
                                         flag, &VfoWidget::setLocked));

    // A signal only reports a change, so a flag made after the slice was set
    // starts at the slice's present values. The setters hold back the flag's
    // own signals, so nothing is written to the slice or a remote Core.
    flag->setRitEnabled(slice->ritEnabled());
    flag->setRitHz(slice->ritHz());
    flag->setXitEnabled(slice->xitEnabled());
    flag->setXitHz(slice->xitHz());
    flag->setSnbEnabled(slice->snbEnabled());
    flag->setApfEnabled(slice->apfEnabled());
    flag->setApfTuneHz(slice->apfTuneHz());
    flag->setMuted(slice->muted());
    flag->setAudioPan(slice->audioPan());
    flag->setSsqlEnabled(slice->ssqlEnabled());
    flag->setSsqlThresh(slice->ssqlThresh());
    flag->setAgcThreshold(slice->agcThreshold());
    flag->setBinauralEnabled(slice->binauralEnabled());
    flag->setLocked(slice->locked());
    return connections;
}

QString receiveConflictText(const ReceiveConflict& conflict, const SkuUiProfile& sku)
{
    if (!conflict.blocked) {
        return {};
    }
    const QString held = jackLabel(sku, conflict.held);
    const QString wanted = jackLabel(sku, conflict.wanted);
    if (!conflict.listenerNames.isEmpty()) {
        return QStringLiteral("Not receiving: the first receiver is staying on %1 while %2 "
                              "%3 on it. This slice needs %4.")
            .arg(held, ReceiverPlanner::joinWords(conflict.listenerNames),
                 conflict.listenerNames.size() == 1 ? QStringLiteral("listens")
                                                    : QStringLiteral("listen"),
                 wanted);
    }
    if (conflict.keptForListeners
        || (!conflict.holderIsTx && conflict.holderSliceIndex < 0)) {
        // Kept for a device with no name here, or for one that has gone.
        return QStringLiteral("Not receiving: the first receiver is staying on %1. "
                              "This slice needs %2.").arg(held, wanted);
    }
    const QString holder = conflict.holderIsTx
        ? QStringLiteral("the transmit slice")
        : QStringLiteral("slice %1").arg(
              QChar(QLatin1Char(static_cast<char>('A' + conflict.holderSliceIndex))));
    return QStringLiteral("Not receiving: the first receiver is listening on %1 for %2. "
                          "This slice needs %3.").arg(held, holder, wanted);
}

QList<QMetaObject::Connection> wireSliceFlagStatePresentation(
    SliceModel* slice, VfoWidget* flag, SliceFlagHostHooks hooks)
{
    if (!slice || !flag) {
        return {};
    }

    // The flag is the context of every connection, so Qt disconnects them
    // before the flag is freed; the lambdas may therefore use it directly.
    QList<QMetaObject::Connection> connections;
    connections.reserve(10);
    connections.append(QObject::connect(slice, &SliceModel::frequencyChanged, flag,
        [flag, hook = std::move(hooks.frequencyChanged)](double hz) {
            flag->setFrequency(hz);
            if (hook) { hook(hz); }
        }));
    connections.append(QObject::connect(slice, &SliceModel::dspModeChanged, flag,
        [flag, hook = std::move(hooks.modeChanged)](DSPMode mode) {
            flag->setMode(mode);
            if (hook) { hook(mode); }
        }));
    connections.append(QObject::connect(slice, &SliceModel::filterChanged, flag,
        [flag, hook = std::move(hooks.filterChanged)](int low, int high) {
            flag->setFilter(low, high);
            if (hook) { hook(low, high); }
        }));
    connections.append(QObject::connect(slice, &SliceModel::agcModeChanged,
                                         flag, &VfoWidget::setAgcMode));
    connections.append(QObject::connect(slice, &SliceModel::afGainChanged,
                                         flag, &VfoWidget::setAfGain));
    connections.append(QObject::connect(slice, &SliceModel::rfGainChanged,
                                         flag, &VfoWidget::setRfGain));
    connections.append(QObject::connect(slice, &SliceModel::stepHzChanged,
                                         flag, &VfoWidget::setStepHz));
    connections.append(QObject::connect(slice, &SliceModel::rxAntennaChanged,
                                         flag, &VfoWidget::setRxAntenna));
    connections.append(QObject::connect(slice, &SliceModel::txAntennaChanged,
                                         flag, &VfoWidget::setTxAntenna));
    const auto showConflict = [slice, flag] {
        flag->setReceiveConflict(
            receiveConflictText(slice->receiveConflict(), slice->rxJackSku()));
    };
    connections.append(QObject::connect(slice, &SliceModel::receiveConflictChanged,
                                         flag, showConflict));
    // A flag built or moved to another pan while the slice is blocked.
    showConflict();
    return connections;
}

void wireSliceFlagTransverter(const RadioModel* model, SliceModel* slice, VfoWidget* flag)
{
    if (!model || !slice || !flag) {
        return;
    }
    // The table and the radio outlive a slice, so the slice is guarded.
    const auto refresh = [model, slice = QPointer<const SliceModel>(slice), flag] {
        const Transverter transverter =
            slice ? model->transverterTable().slot(slice->transverterSlot()) : Transverter{};
        if (!transverter.used || transverter.name.isEmpty()) {
            flag->setTransverter({}, false, 0.0, {});
            return;
        }
        flag->setTransverter(transverter.name,
                             transverter.txThrough == TransmitThrough::ReceiveOnly,
                             model->ifHzForSlice(*slice, slice->frequency()),
                             jackLabel(slice->rxJackSku(), model->effectiveJack(*slice)));
    };
    QObject::connect(slice, &SliceModel::frequencyChanged, flag, refresh);
    QObject::connect(slice, &SliceModel::transverterSlotChanged, flag, refresh);
    QObject::connect(slice, &SliceModel::rxJackChanged, flag, refresh);
    QObject::connect(slice, &SliceModel::rxAntennaChanged, flag, refresh);
    QObject::connect(&model->transverterTable(), &TransverterTable::slotChanged, flag, refresh);
    QObject::connect(&model->transverterTable(), &TransverterTable::slotRemoved, flag, refresh);
    QObject::connect(model, &RadioModel::currentRadioChanged, flag, refresh);
    refresh();
}

}  // namespace NereusSDR
