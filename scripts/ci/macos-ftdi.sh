#!/usr/bin/env bash
# Build only the two shared C libraries for the target architecture. Both
# release rows run on Apple Silicon, so Homebrew's binaries cannot serve Intel.
# Source pins match the libusb 1.0.30 and libftdi 1.5 Homebrew formulas.
set -euo pipefail

arch=${1:?target architecture}
minimum=${2:?minimum macOS version}
prefix=${3:?absolute installation prefix}
case "$arch" in arm64|x86_64) ;; *) exit 2 ;; esac
case "$prefix" in /*) ;; *) exit 2 ;; esac
mkdir -p "$prefix/src"
cd "$prefix/src"

curl -fsSL --retry 3 https://github.com/libusb/libusb/releases/download/v1.0.30/libusb-1.0.30.tar.bz2 -o libusb.tar.bz2
echo 'fea36f34f9156400209595e300840767ab1a385ede1dc7ee893015aea9c6dbaf  libusb.tar.bz2' | shasum -a 256 -c -
tar xjf libusb.tar.bz2
(
    cd libusb-1.0.30
    flags="-arch $arch -mmacosx-version-min=$minimum"
    # New SDKs advertise pipe2, which is absent at both deployment floors.
    # libusb's events_posix.c selects its compatible pipe() path without it.
    ac_cv_func_pipe2=no CFLAGS="$flags -O2" LDFLAGS="$flags" ./configure --prefix="$prefix" \
        --build="$(uname -m)-apple-darwin" --host="$arch-apple-darwin" --disable-static
    make -j3
    make install
)
lipo "$prefix/lib/libusb-1.0.0.dylib" -verify_arch "$arch"

curl -fsSL --retry 3 https://www.intra2net.com/en/developer/libftdi/download/libftdi1-1.5.tar.bz2 -o libftdi.tar.bz2
echo '7c7091e9c86196148bd41177b4590dccb1510bfe6cea5bf7407ff194482eb049  libftdi.tar.bz2' | shasum -a 256 -c -
tar xjf libftdi.tar.bz2
cmake -S libftdi1-1.5 -B build -G Ninja \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_NAME_DIR="$prefix/lib" \
    -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET="$minimum" \
    -DLIBUSB_INCLUDE_DIR="$prefix/include/libusb-1.0" -DLIBUSB_LIBRARIES="$prefix/lib/libusb-1.0.dylib" \
    -DSTATICLIBS=OFF -DFTDI_EEPROM=OFF -DEXAMPLES=OFF
cmake --build build -j3
cmake --install build
lipo "$prefix/lib/libftdi1.2.dylib" -verify_arch "$arch"
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" pkg-config --exists 'libftdi1 >= 1.5' libusb-1.0
