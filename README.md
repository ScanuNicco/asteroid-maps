# asteroid-maps

Offline maps and navigation for [AsteroidOS](https://asteroidos.org/), built on
[CoMaps](https://www.comaps.app). The map, search, routing and downloads are
CoMaps' own code. The interface is new, made in Qt Quick for round screens.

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

The watch needs OpenGL ES 2.0 and Wi-Fi for downloading maps. Your position
comes from the `qtpositioning-geoclue` package. Not every AsteroidOS build has
it yet. Without it, the map works but can't show where you are.

## Install

Download the `.ipk` from [Releases](../../releases), connect the watch over USB
in SSH mode, and run:

    scp asteroid-maps_*.ipk root@192.168.2.15:
    ssh root@192.168.2.15 "opkg install asteroid-maps_*.ipk"

In ADB mode, use `adb push asteroid-maps_*.ipk /tmp/` and then
`adb shell opkg install /tmp/asteroid-maps_*.ipk`.

If opkg reports missing packages, connect the watch to Wi-Fi, run `opkg update`,
and install again. Then open Maps from the app launcher. To download maps, tap the menu button,
then Maps → Add maps.

## Build

[GitHub Actions](.github/workflows/build.yml) builds the `.ipk` for each push.
Pushing a tag that starts with `v` publishes it as a release. To build it
yourself, see [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## License

GPL-3.0-or-later. `patches/comaps.patch` changes CoMaps and is under CoMaps' Apache
License 2.0. Map data © OpenStreetMap contributors, under the ODbL.

AI tools were used to assist in the development of this code.
[Observation level 2](https://scanuproductions.com/ai_and_software.php)
