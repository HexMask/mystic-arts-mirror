#!/usr/bin/bash
# Build with matched KWin headers and runtime in the build environment.
# Optionally point at a local, complete scratch sysroot for private validation.
set -euo pipefail
p=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
out=${1:?Usage: build-native.sh OUTPUT_DIRECTORY}
mkdir -p "$out"
out=$(cd "$out" && pwd -P)
kwin=${KWIN_LIB:-/usr/lib64/libkwin.so.6}
qt=${QT_CORE_LIB:-/usr/lib64/libQt6Core.so.6}
kwin_sha=$(sha256sum "$kwin"); kwin_sha=${kwin_sha%% *}
qt_sha=$(sha256sum "$qt"); qt_sha=${qt_sha%% *}
revision=${BUILD_SERIAL:-$(date -u +%Y%m%d%H%M%S)}
[[ $revision =~ ^[0-9]+$ ]]
(cd "$p/source" && sha256sum -c ../FROZEN-RENDERERS.sha256)
cmake -S "$p/source/native" -B "$out/build" -DCMAKE_BUILD_TYPE=Release \
  ${KWIN_CMAKE_DIR:+-DKWin_DIR="$KWIN_CMAKE_DIR"} \
  ${LIBDRM_INCLUDE_DIR:+-DLibdrm_INCLUDE_DIR="$LIBDRM_INCLUDE_DIR"} \
  ${LIBDRM_LIBRARY:+-DLibdrm_LIBRARY="$LIBDRM_LIBRARY"}
cmake --build "$out/build" -j "${JOBS:-2}"
module=$out/build/lib/kwin/effects/plugins/libmystic_mirror_reflections.so
test -s "$module"
expected=$(basename "$(readlink -f "$kwin")")
strings "$module" > "$out/plugin-strings"
grep -Fq "org.kde.kwin.EffectPluginFactory${expected#libkwin.so.}" "$out/plugin-strings"
rm "$out/plugin-strings"
"${RPMBUILD:-rpmbuild}" -bb --define "_topdir $out/rpm" --define 'dist .fc44' \
  --define "staged $p" --define "module $module" \
  --define "kwin_sha $kwin_sha" --define "qt_sha $qt_sha" --define "buildserial $revision" \
  "$p/packaging/native.spec"
