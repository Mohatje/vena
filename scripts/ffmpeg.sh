#!/usr/bin/env bash
set -eu
base="$PWD"
export PATH="$base/tools/usr/bin:$base/asm/ucrt64/bin:$base/pkgconf/ucrt64/bin:$base/compiler/llvm-mingw-20261215-ucrt-x86_64/bin:/usr/bin:$PATH"
export HOME="$base"
export TMPDIR="$base/tmp"
export LC_ALL=C
export SOURCE_DATE_EPOCH=1795132800
name=ffmpeg-nv
mkdir -p "$base/tmp" "$base/$name" "$base/ffmpeg-install"
# Cross-build using the pinned, header-only package in this tree.
inc=../headers/nv-codec-headers-c69278340ab1d5559c7d7bf0edf615dc33ddbba7
sed "s|@@PREFIX@@|$inc|" "${inc#../}/ffnvcodec.pc.in" > "$base/ffnvcodec.pc"
unset PKG_CONFIG_PATH
export PKG_CONFIG_LIBDIR="$(cygpath -m "$base")"
x86_64-w64-mingw32-clang --version | head -1
nasm -v
make --version | head -1
cd "$base/$name"
if [ ! -e ffbuild/config.mak ]; then
    bash ../source/ffmpeg-9.1/configure --prefix="../ffmpeg-install" \
      --enable-cross-compile --target-os=mingw32 --arch=x86_64 \
      --cross-prefix=x86_64-w64-mingw32- --cc=x86_64-w64-mingw32-clang \
      --disable-static --enable-shared --disable-doc --disable-programs \
      --disable-autodetect --disable-network --disable-debug --disable-avdevice \
      --disable-avfilter --disable-everything --disable-swresample --disable-swscale \
      --enable-hwaccel=h264_nvdec --enable-nvdec --enable-ffnvcodec --enable-cuda \
      --enable-decoder=h264 --enable-demuxer=mov --enable-parser=h264 \
      --extra-cflags='-O3 -ffunction-sections -fdata-sections' --extra-ldflags='-Wl,--gc-sections'
fi
make -r -j"${JOBS:-6}"
make -r -j6 install
du -h "$base/ffmpeg-install/bin/"*.dll
