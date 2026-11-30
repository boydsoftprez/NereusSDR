#pragma once

namespace NereusSDR {

// Shown while the main window is built. The radio window stays hidden
// until finish(). A test run never shows it.
class StartupSplash {
public:
    static void begin();
    static void pulse();
    static void finish();
};

} // namespace NereusSDR
