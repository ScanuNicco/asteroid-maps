# Asteroid Navigator

Offline maps and navigation for [AsteroidOS](https://asteroidos.org/), built on
[CoMaps](https://www.comaps.app). The map, search, routing and downloads are
CoMaps' own code. The interface is new, made in Qt Quick for round screens.

Up to version 0.1.0 the app was called asteroid-maps. It was renamed so that
it isn't confused with asteroid-map, AsteroidOS' online map app. The package is
now `asteroid-nav`. Installing it replaces `asteroid-maps` and keeps the maps
you downloaded and your settings.

<img src="docs/screenshots/1-map.jpg" width="200" alt="The map"> <img src="docs/screenshots/2-route.jpg" width="200" alt="A walking route"> <img src="docs/screenshots/3-guidance.jpg" width="200" alt="Guidance on a trail">

- Download maps on the watch over Wi-Fi. A world overview is included.
- Search places and categories without internet.
- Routes on foot, by bike and by car, with turn-by-turn guidance and vibration.
  Walking and hiking come first.
- Trail style, contour lines and a dark map.
- With the always-on display, it shows only the next turn and its distance.

Not included: bookmarks, track recording, public transport, spoken directions
and map editing.

## Watches

Only tested on the TicWatch E (mooneye). If you try it on another watch, please
open an issue and say how it went, even if everything worked.

Any Qt6 build of AsteroidOS should work. AsteroidOS 2.0 uses Qt 5 and can't
run it. The watch also needs OpenGL ES 2.0, and Wi-Fi for downloading maps.

To show your position, the watch needs a GPS provider for geoclue and Qt's
geoclue plugin, `qtpositioning-geoclue`. Many watches have the provider, but
the AsteroidOS nightlies don't include the plugin yet (as of 12/2026), so each
release comes with a build of it. Without the plugin, Navigator and other Qt
apps can't get a position, but everything else works. On mooneye, the provider
also needs
[meta-smartwatch PR #382](https://github.com/AsteroidOS/meta-smartwatch/pull/382).

## Install

Download both `.ipk` files from [Releases](../../releases), connect the watch
over USB in SSH mode, and run:

    scp *.ipk root@192.168.2.15:
    ssh root@192.168.2.15 "opkg install *.ipk"

In ADB mode, use `adb push *.ipk /tmp/` and then
`adb shell "opkg install /tmp/*.ipk"`. If your watch already has
`qtpositioning-geoclue`, you only need `asteroid-nav_*.ipk`.

If opkg reports missing packages, connect the watch to Wi-Fi, run `opkg update`,
and install again. Then open Navigator from the app launcher. To download maps,
tap the menu button, then Maps → Add maps.

## Build

[GitHub Actions](.github/workflows/build.yml) builds the `.ipk` for each push.
Pushing a tag that starts with `v` publishes it as a release. To build it
yourself, see [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## License

GPL-3.0-or-later. `patches/comaps.patch` changes CoMaps and is under CoMaps'
Apache License 2.0. The app includes the parts of [ICU](https://icu.unicode.org/)
that CoMaps uses, under the Unicode License v3. The `qtpositioning-geoclue`
package is built from
[beroset/qtpositioning-geoclue](https://github.com/beroset/qtpositioning-geoclue)
and is under the LGPL-3.0. Map data © OpenStreetMap contributors, under the
ODbL.

AI tools were used to assist in the development of this code.
[Observation level 2](https://scanuproductions.com/ai_and_software.php)
