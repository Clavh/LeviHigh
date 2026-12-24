#!/usr/bin/env bash
set -euo pipefail

git clone --depth 1 --branch v1.5.18 https://github.com/QYCottage/BedrockTools.git base
cp mod/utilidades.hpp mod/utilidades.cpp base/src/modules/hud/

R=base/src/modules/ModuleRegistry.cpp
sed -i '/#include "ModuleRegistry.hpp"/a #include "hud/utilidades.hpp"' "$R"
sed -i '/registry.emplace<TablistModule>();/a registry.emplace<UtilidadesModule>();' "$R"
grep -q 'emplace<UtilidadesModule>' "$R"

cd base
xmake f -y -p android -a arm64-v8a -m release --ndk="$NDK"
xmake -y -v
cp build/android/arm64-v8a/release/BedrockTools.mcmod ../LeviHigh.levipack
