Name: mystic-arts-mirror-native
Version: 1.0.0
Release: 0.1.private.%{buildserial}%{?dist}
Summary: Optional live reflections for Mystic Arts Mirror on Fedora KDE 44
License: GPL-3.0-or-later
ExclusiveArch: x86_64
# Deliberate: Qt can't see these binaries unless the login selector matches
# both tested binaries exactly. Nothing here may pin/replace KWin or Qt.
AutoReqProv: no
%global debug_package %{nil}
%global __os_install_post %{nil}

%description
Native Mirror plugin in a compatibility-keyed directory outside Qt's default
search paths. A missing or outdated companion must not block Fedora updates.

%install
install -Dm755 "%{module}" "%{buildroot}%{_libdir}/mystic-mirror/%{kwin_sha}/%{qt_sha}/kwin/effects/plugins/libmystic_mirror_reflections.so"
install -Dm644 "%{staged}/source/LICENSE" "%{buildroot}%{_licensedir}/%{name}/LICENSE"

%files
%license %{_licensedir}/%{name}/LICENSE
%{_libdir}/mystic-mirror/
