// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
#pragma once
#include <functional>
class QObject;
class QWidget;
class QMenu;
namespace NereusSDR {
class RadioModel;
class ContainerContentRegistry;
class SliceModel;

// Resolve the window's RX once at open. Recheck the bound slice on each
// operation, including replies that were in flight during a handoff.
struct AudioToolReceivers {
    std::function<SliceModel*()> selected;
    std::function<bool(const SliceModel*)> controls;
    std::function<void(QObject*, std::function<void()>)> watchAccess;

    bool permits(const SliceModel* slice) const;
};
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent,
                        AudioToolReceivers receivers = {});
void registerWaveNode(ContainerContentRegistry& registry, RadioModel* radio);
}
