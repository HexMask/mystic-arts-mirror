Name: mystic-arts-mirror-session
Version: 1.0.0
Release: 0.1.private%{?dist}
Summary: Optional native renderer selection for Mystic Arts Mirror on Fedora KDE 44
License: GPL-3.0-or-later
ExclusiveArch: x86_64
Requires: bash
Requires: coreutils

%description
Starts Fedora Plasma Wayland with an optional, exactly matched Mirror plugin.
Without that match it runs the normal compositor and loads no Mirror binary.

%install
install -Dm755 "%{staged}/packaging/mystic-mirror-session" "%{buildroot}%{_libexecdir}/mystic-mirror-session"
install -Dm644 "%{staged}/packaging/50-mystic-mirror.conf" "%{buildroot}%{_userunitdir}/plasma-kwin_wayland.service.d/50-mystic-mirror.conf"
install -Dm644 "%{staged}/source/LICENSE" "%{buildroot}%{_licensedir}/%{name}/LICENSE"

%files
%license %{_licensedir}/%{name}/LICENSE
%{_libexecdir}/mystic-mirror-session
%{_userunitdir}/plasma-kwin_wayland.service.d/50-mystic-mirror.conf
