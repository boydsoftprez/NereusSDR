// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original photos made small for every device.
#pragma once
#include <QByteArray>

namespace NereusSDR {

inline constexpr int kSmallPhotoSide = 480;
inline constexpr qsizetype kSmallPhotoBytes = 96 * 1024;

// The first picture in a JPEG, PNG or GIF file as a JPEG within these two
// limits, or nothing. The file may be anything. It takes a while, so not on a
// thread that has other work.
//
// Neither in src/core, which has no code for pictures, nor in src/gui, because
// nereusd uses it too. Each program compiles it in.
QByteArray smallPhoto(const QByteArray& file);

} // namespace NereusSDR
