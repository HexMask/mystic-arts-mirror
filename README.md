# Mystic Arts - Mirror native companion

An optional KWin plugin that adds live desktop reflections to the Mystic Arts Mirror window move effect. Targets Fedora KDE 44 x86-64, Plasma Wayland, and a compatible Fedora KWin and Qt build.

**By itself, this package adds no visible effect.** It contains the live reflection layer, not the window-fold shader, scripted fallback, Summon, Infinity, or Portal. It has no storefront check, activation, account requirement, or DRM. The plugin is inert unless the corresponding window surface effect is enabled. You may use, modify, and redistribute this GPL source and companion under their license.

The optional launcher exposes only a native build that matches the local KWin and Qt Core binary hashes, then runs Fedora's stock KWin Wayland launcher. If there is no match, KDE starts normally and chooses no native companion. A matching update is picked up at the next graphical login, not mid-session. This repo does not pin, replace, or distribute Fedora system packages.

Native source, build tools, packaging and license are here. The synthetic CI fixture is for compatibility checks and is not installed. The [Mystic Arts Collection](https://hexmask.itch.io/mystic-arts-collection) and [Mystic Arts: Portal](https://store.kde.org/p/2383396) are not distributed by this repository.

## Support HexLabs

[Support independent development on Ko-fi](https://ko-fi.com/hexmask).
