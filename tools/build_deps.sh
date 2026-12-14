#!/bin/bash
set -e
export MACOSX_DEPLOYMENT_TARGET=11.0   # every library must run on the oldest macOS the app claims
S=$HOME/prophet-deps-src; P=$HOME/prophet-deps; mkdir -p $S $P; cd $S
curl -sL -o wx.tar.bz2 https://github.com/wxWidgets/wxWidgets/releases/download/v3.2.6/wxWidgets-3.2.6.tar.bz2
curl -sL -o pa.tgz https://github.com/PortAudio/portaudio/archive/refs/tags/v19.7.0.tar.gz
curl -sL -o rt.tgz https://github.com/thestk/rtmidi/archive/refs/tags/6.0.0.tar.gz
curl -sL -o sr.tar.xz https://github.com/libsndfile/libsamplerate/releases/download/0.2.2/libsamplerate-0.2.2.tar.xz
tar xf wx.tar.bz2; tar xf pa.tgz; tar xf rt.tgz; tar xf sr.tar.xz
cp -r rtmidi-6.0.0 $P/rtmidi
# libpng header treats TARGET_OS_MAC as classic Mac OS (fp.h) -> breaks on modern SDKs
sed -i '' 's/ || defined(TARGET_OS_MAC)$//; s/defined(THINK_C) || defined(__SC__) || defined(TARGET_OS_MAC)/defined(THINK_C) || defined(__SC__)/' wxWidgets-3.2.6/src/png/pngpriv.h
(cd portaudio-19.7.0 && ./configure --prefix=$P --disable-shared --enable-static >c.log 2>&1 && sed -i '' 's/-Werror//g' Makefile && make -j8 >m.log 2>&1 && make install >i.log 2>&1)
(cd libsamplerate-0.2.2 && ./configure --prefix=$P --disable-shared --enable-static --disable-fftw --disable-sndfile >c.log 2>&1 && make -j8 >m.log 2>&1 && make install >i.log 2>&1)
mkdir -p wxbuild && cd wxbuild
../wxWidgets-3.2.6/configure --prefix=$P --disable-shared --enable-macosx_arch=arm64 --with-macosx-version-min=11.0 --with-libpng=builtin --with-libjpeg=builtin --with-libtiff=builtin --with-zlib=sys --with-expat=builtin --without-liblzma --disable-webview --disable-mediactrl >c.log 2>&1
make -j8 >m.log 2>&1 && make install >i.log 2>&1
echo DONE > $S/status.txt
