#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME}"
# FFmpeg 9.0.2 is the dependency version used by fix657. Supply its unmodified release source.
SRC=${XTH_FFMPEG_SOURCE:-$HERE/src/ffmpeg-9.0.2}
[ -f "$SRC/configure" ] || { echo 'Extract https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.xz into deps/src, or set XTH_FFMPEG_SOURCE.'; exit 1; }
HOST=linux-x86_64
[ "$(uname -s)" = Darwin ] && HOST=darwin-x86_64
TC="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/$HOST"
export PATH="$TC/bin:$PATH"
OUT="$HERE/out/arm64-v8a/ffmpeg"
BUILD="$HERE/out/arm64-v8a/ffmpeg-build"
mkdir -p "$OUT" "$BUILD";cd "$BUILD"
"$SRC/configure" --prefix="$OUT" --enable-cross-compile --target-os=android --arch=aarch64  --cc=aarch64-linux-android28-clang --cxx=aarch64-linux-android28-clang++  --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib --strip=llvm-strip --enable-pic  --disable-everything --disable-programs --disable-doc --disable-network --disable-autodetect  --disable-debug --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample  --enable-static --disable-shared --enable-protocol=file --enable-demuxer=mov  --enable-parser=h264,aac --enable-decoder=h264,aac
make -j"${JOBS:-6}"
make install
# Separate replaceable LGPL shared library. No game code is linked here.
aarch64-linux-android28-clang -shared -Wl,-soname,libmhguffmpeg.so -Wl,-z,max-page-size=16384  -Wl,--whole-archive "$OUT/lib/libavformat.a" "$OUT/lib/libavcodec.a" "$OUT/lib/libavutil.a"  -Wl,--no-whole-archive -lm -lz -ldl -o "$OUT/lib/libmhguffmpeg.so"
