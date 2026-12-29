// tests/plugins/fixtures/crash_on_load.cpp  (NereusSDR)
//
// no-port-check: NereusSDR-original test fixture. A plugin module that
// aborts as soon as a host enters it, for tst_plugin_scan (receive
// plugins plan Task 6, A7): the scan helper reading it dies, and the scan
// reports this module and carries on. Entry point names from the VST 3
// SDK's loaders: bundleEntry (hosting/module_mac.mm:118), ModuleEntry
// (hosting/module_linux.cpp:173), InitDll (hosting/module_win32.cpp), and
// GetPluginFactory on all three.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.

#include <cstdlib>

#if defined(_WIN32)
#define NEREUS_FIXTURE_EXPORT extern "C" __declspec(dllexport)
#else
#define NEREUS_FIXTURE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

NEREUS_FIXTURE_EXPORT bool bundleEntry(void*)
{
    std::abort();
}
NEREUS_FIXTURE_EXPORT bool bundleExit()
{
    return true;
}
NEREUS_FIXTURE_EXPORT bool ModuleEntry(void*)
{
    std::abort();
}
NEREUS_FIXTURE_EXPORT bool ModuleExit()
{
    return true;
}
NEREUS_FIXTURE_EXPORT bool InitDll()
{
    std::abort();
}
NEREUS_FIXTURE_EXPORT bool ExitDll()
{
    return true;
}
NEREUS_FIXTURE_EXPORT void* GetPluginFactory()
{
    std::abort();
}
