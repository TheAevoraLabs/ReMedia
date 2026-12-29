#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to Android NDK r27d}"
T="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
G="$PWD/thirdparty/GlossHook/GlossHook"
for abi in arm64-v8a armeabi-v7a;do
  if [[ "$abi" = arm64-v8a ]]; then triple=aarch64-linux-android24; garch=ARM64; extra=();else triple=armv7a-linux-androideabi24; garch=ARM;extra=(-mthumb -DREMEDIA_STOCK_ARMV7=1);fi
  mkdir -p "dist/libraries/$abi" "build/$abi"
  "$T/clang++" --target="$triple" "${extra[@]}" -std=c++17 -O2 -fPIC -fvisibility=hidden -ffunction-sections -fdata-sections -DANDROID -I sdk/include -I thirdparty/boost -I thirdparty -I "$G/include" -shared -static-libstdc++ -Wl,--gc-sections,--exclude-libs,ALL,--no-undefined,-soname,libre-media.so,-z,max-page-size=16384 src/Plugin.cpp src/Video.cpp src/Png.cpp "$G/lib/$garch/libGlossHook.a" -llog -ldl -lGLESv1_CM -lEGL -lmediandk -lm -o "build/$abi/libre-media.so"
  "$T/llvm-strip" --strip-unneeded -o "dist/libraries/$abi/libre-media.so" "build/$abi/libre-media.so"
  "$T/llvm-readelf" -d -lW --dyn-syms "dist/libraries/$abi/libre-media.so" > "build/$abi/ELF.txt"
  sha256sum "dist/libraries/$abi/libre-media.so"
done
