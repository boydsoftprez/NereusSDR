// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
#pragma once
class QWidget;
class QMenu;
namespace NereusSDR {
class RadioModel;
class ContainerContentRegistry;
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent);
void registerWaveNode(ContainerContentRegistry& registry, RadioModel* radio);
}
