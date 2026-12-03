#!/usr/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
dnf -y --repo=fedora --repo=updates --refresh install tar gzip cmake gcc-c++ make rpm-build kwin kwin-devel extra-cmake-modules kf6-kcoreaddons-devel kf6-kconfig-devel kf6-kwindowsystem-devel libdrm-devel libepoxy-devel vulkan-loader-devel wayland-devel libX11-devel libxkbcommon-devel qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtwayland qt6-qttools mesa-libEGL mesa-dri-drivers dbus-daemon python3-pyside6 shadow-utils util-linux
ver=$(rpm -q --qf '%{VERSION}-%{RELEASE}' kwin)
test "$(rpm -q --qf '%{VERSION}-%{RELEASE}' kwin-devel)" = "$ver"
test "$(rpm -q --qf '%{VERSION}-%{RELEASE}' kwin-libs)" = "$ver"
ci/build-native.sh .ci-build
useradd --system --create-home mirror-smoke
mkdir .ci-build/smoke-bin
install -m755 /usr/bin/kwin_wayland .ci-build/smoke-bin/kwin_wayland
runuser -u mirror-smoke -- env LANG=C.UTF-8 PATH="$PWD/.ci-build/smoke-bin:$PATH" ./ci/smoke-load.sh .ci-build/build/lib/kwin/effects/plugins/libmystic_mirror_reflections.so
mkdir dist
cp .ci-build/rpm/RPMS/x86_64/*.rpm dist/
rpm -q kwin kwin-libs kwin-devel qt6-qtbase > dist/build-inputs.txt
tar -czf dist/corresponding-source.tar.gz source packaging ci FROZEN-RENDERERS.sha256 .github/workflows/feed.yml README.md
(cd dist && sha256sum *.rpm corresponding-source.tar.gz build-inputs.txt > SHA256SUMS)
