#pragma once
// NereusSDR WD5Y overlay: WaveNode SWR Protect test.
//
// The test is deliberately not a face item. The container's settings window
// and the right-click menus offer it. It forces the WaveNode SWR readings
// locally, just above the reported SWR limit, and shows SWR TRIPPED only
// while SWR Protect is enabled. Reset restores the live readings and pulses
// SWRRESET, exactly as the face's SWR Reset does. Nothing else is sent to
// the WN-2, and the test is never persisted across application restarts.

#include <QString>

namespace NereusSDR::WaveNodeSwrTest {

bool active();
bool protectEnabled();
QString statusText();

// Starts (or refreshes) the test. Returns false when the Zjjg endpoint is
// unavailable; error then holds the reason for the caller to show.
bool start(QString* error = nullptr);

// Clears every test override and pulses SWRRESET on the WaveNode endpoint.
void reset();

} // namespace NereusSDR::WaveNodeSwrTest
