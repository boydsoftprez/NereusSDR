#pragma once
// NereusSDR-original helper containers: WaveNode and HF-Auto appear in the
// container catalog as Panels. Placing one starts the helper (and keeps the
// choice in the workspace), so the container and its process persist together.
namespace NereusSDR {

class ContainerContentRegistry;
class RadioModel;

void registerHelperContent(ContainerContentRegistry& registry);
// AmpView as container content. `radio` supplies the PureSignal facade; a
// null radio leaves the entry unavailable.
void registerAmpViewContent(ContainerContentRegistry& registry, RadioModel* radio);

} // namespace NereusSDR
