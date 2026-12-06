#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
commit="f8d157532fbfaeda587e826d4cd5b21a49186f7c"
mkdir -p "$root/.deps/fonts" "$root/build/host" "$root/assets/fonts"

regular="$root/.deps/fonts/NotoSansCJKsc-Regular.otf"
medium="$root/.deps/fonts/NotoSansCJKsc-Medium.otf"
license="$root/assets/fonts/NotoSansCJK-LICENSE.txt"

fetch() {
  local url=$1 out=$2
  [[ -s "$out" ]] || wget -q --show-progress -O "$out" "$url"
}

fetch "https://raw.githubusercontent.com/notofonts/noto-cjk/$commit/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf" "$regular"
fetch "https://raw.githubusercontent.com/notofonts/noto-cjk/$commit/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Medium.otf" "$medium"
fetch "https://raw.githubusercontent.com/notofonts/noto-cjk/$commit/Sans/LICENSE" "$license"

cxx=$(command -v "${HOST_CXX:-clang++}")
"$cxx" -std=c++20 -O2 -w "$root/tools/font-baker/bake_font.cpp" -o "$root/build/host/bake_font"
"$root/build/host/bake_font" "$regular" "$root/assets/fonts/notosanssc-regular.huifont" 56 8 4096 cjk
"$root/build/host/bake_font" "$medium" "$root/assets/fonts/notosanssc-semibold.huifont" 56 8 4096 cjk
echo "zh-CN fonts baked."
