#!/usr/bin/bash
# Headless CI gate. A virtual framebuffer avoids Xwayland/DRI3 dependencies.
set -euo pipefail
p=$(cd "$(dirname "$0")/.." && pwd -P)
module=${1:?Path to the just-built native plugin}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET XAUTHORITY DBUS_SESSION_BUS_ADDRESS
export XDG_RUNTIME_DIR=$tmp/run XDG_CONFIG_HOME=$tmp/config XDG_DATA_HOME=$tmp/data XDG_CACHE_HOME=$tmp/cache
# Run the compositor only with isolated config, Qt plugin path and bus.
export LIBGL_ALWAYS_SOFTWARE=1 QT_PLUGIN_PATH="$tmp/plugins${MIRROR_TEST_QT_PATH:+:$MIRROR_TEST_QT_PATH}"
mkdir -m700 "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
mkdir -p "$tmp/plugins/kwin/effects/plugins" "$XDG_DATA_HOME/kwin/effects"
install -m755 "$module" "$tmp/plugins/kwin/effects/plugins/libmystic_mirror_reflections.so"
cp -a "$p/ci/probe/mystic-arts-mirror-surface" "$XDG_DATA_HOME/kwin/effects/"
printf '[Plugins]\nmystic-arts-mirror-surfaceEnabled=true\n' > "$XDG_CONFIG_HOME/kwinrc"
dbus-run-session --config-file="$p/ci/private-bus.conf" -- bash -s -- "$tmp" "$p" <<'GUEST'
set -euo pipefail
tmp=$1 p=$2
finish() {
    status=$?
    if ((status)); then cat "$tmp/kwin.log" "$tmp/effects" "$tmp/support" 2>/dev/null || :; fi
    for pid in ${client:-} ${kwin:-}; do kill "$pid" 2>/dev/null || :; done
    wait 2>/dev/null || :
}
trap finish EXIT
QT_QPA_PLATFORM=offscreen QT_LOGGING_RULES='js.debug=true' QT_FORCE_STDERR_LOGGING=1 \
    kwin_wayland --virtual --socket=mirror-ci-guest --width=800 --height=600 \
    --no-global-shortcuts --no-kactivities --no-lockscreen > "$tmp/kwin.log" 2>&1 & kwin=$!
for i in {1..240}; do
    kill -0 "$kwin"
    if [[ -S "$XDG_RUNTIME_DIR/mirror-ci-guest" ]] &&
       qdbus-qt6 org.kde.KWin /Effects org.kde.kwin.Effects.loadedEffects > "$tmp/effects" 2>/dev/null &&
       grep -Fxq libmystic_mirror_reflections "$tmp/effects" &&
       grep -Fxq mystic-arts-mirror-surface "$tmp/effects"; then break; fi
    sleep .15
done
grep -Fx libmystic_mirror_reflections "$tmp/effects"
grep -Fx mystic-arts-mirror-surface "$tmp/effects"
QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=mirror-ci-guest python3 "$p/ci/smoke-client.py" & client=$!
for i in {1..480}; do [[ ! -f "$XDG_RUNTIME_DIR/mirror-ready" ]] || break; kill -0 "$client"; sleep .1; done
test -f "$XDG_RUNTIME_DIR/mirror-ready"
qdbus-qt6 org.kde.KWin /KWin org.kde.KWin.supportInformation > "$tmp/support"
grep -E '^Compositing Type: OpenGL' "$tmp/support"
grep -F 'MYSTIC_ENGINE loaded' "$tmp/kwin.log"
kill -0 "$kwin"
GUEST
