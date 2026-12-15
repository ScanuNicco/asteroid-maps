# Developing Asteroid Navigator

## How it fits together

| Part | What it does |
| --- | --- |
| `src/mapitem.*` | Shows the CoMaps renderer's frames in the Qt Quick scene and passes touches to it |
| `src/glcontextfactory.*` | OpenGL contexts for the renderer, shared with Qt Quick |
| `src/mapengine.*` | Position, travel mode, selected place, route and guidance for QML |
| `src/searchmodel.*`, `src/countrymodel.*` | Search results, and the maps to download |
| `src/simulatedposition.*` | Walks along the route without GPS, for development |
| `src/qml/ArcBar.qml` | The curved button bubbles, after the mode menu of Samsung's One UI watch keyboard |
| `patches/comaps.patch` | Changes to CoMaps, see below |

### When the screen dims

AsteroidOS asks the open app to quit 5 seconds after the screen dims. The app
declines while there's a route or a download (`MapEngine::eventFilter`), stops
drawing the map, and shows `src/qml/AmbientView.qml`. The launcher redraws an
always-on display only about once a minute, so the distance there can be that
old. Both alerts before a turn light up the screen, which brings it up to date.

### The CoMaps patch

CoMaps needs OpenGL ES 3.0. Many watches don't have it: the Mali-400 in the
TicWatch E stops at 2.0. Organic Maps, which CoMaps is a fork of, could render
with ES 2.0 until January 2025. The patch brings that back behind the CMake
option `USE_GLES2`, based on reverting Organic Maps commit `56c5b2e5a3`:

- buffers are bound for every draw call when there are no vertex array objects
- shaders are converted to GLSL ES 1.00 when they are generated
- one-channel textures are `GL_LUMINANCE`, because ES 2.0 has no `GL_RED`
- antialiasing is off, and frames aren't rendered through an extra framebuffer

To save battery it also allows turning off position extrapolation, which redraws
the map five times a second (only used for driving here), and drops positions
meant for the renderer while that is paused.

It also lets the CoMaps libraries build as part of another CMake project.

## Building

Needs a CoMaps tree next to this one, with the patch:

    git clone https://codeberg.org/comaps/comaps.git
    cd comaps
    git checkout $(cat ../asteroid-maps/patches/COMAPS_REVISION)
    git submodule update --init --depth 1 3party tools/kothic
    git apply ../asteroid-maps/patches/comaps.patch

### On a PC

Everything runs in a container, see `tools/host/Containerfile`.

    podman build -t asteroid-nav-host tools/host
    tools/host/make-imports.sh
    tools/host/run.sh tools/prepare-data.sh       # styles, strings, world map
    tools/host/run.sh cmake -S . -B build/host -G Ninja -DHOST_BUILD=ON
    tools/host/run.sh ninja -C build/host asteroid-nav skin_generator_tool
    tools/host/run.sh tools/prepare-symbols.sh    # map icons
    GPS=47.141,9.5209 tools/host/shot.sh build/shots/test "wait 10; shot a"

`shot.sh` renders with OpenGL ES 2.0 in software, and can tap and drag.

### For the watch

`.github/workflows/build.yml` builds the `.ipk` with the [AsteroidOS
SDK](https://wiki.asteroidos.org/index.php/Installing_the_SDK). To do the same
on a PC, prepare the data as above, install the SDK, and add what it lacks to
its sysroot: `libasteroidapp6-2`, `libasteroidapp6-dev` and
`extra-cmake-modules-dev` from the AsteroidOS package feed, plus the Boost headers.
The workflow's steps show how. Then:

    . /usr/local/oecore-x86_64/environment-setup-armv7vehf-neon-oe-linux-gnueabi
    cmake -S . -B build/watch -G Ninja -DCMAKE_TOOLCHAIN_FILE=$CMAKE_TOOLCHAIN_FILE \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DMAKE_IPK=ON \
        -DOM_VERSION=$(cat patches/COMAPS_VERSION) -DOM_INT_VERSION=261107
    cmake --build build/watch
    (cd build/watch && cpack)

`tools/watch.sh` installs, starts and drives the app over adb. Starting it that
way adds a title bar and moves everything down 30 pixels. Opened from the
launcher it has the whole screen.

## Testing without GPS

Put `latitude,longitude,speed` (in m/s) in `~/.config/asteroid-nav/simulate`
on the watch, or in `$MAPS_SIMULATE` on a PC. The position stays there until
you start a route, and then follows it.

## Measuring

Set `MAPS_DEBUG` for CoMaps' debug log, which shows how long each part of the
start takes. `MAPS_SEARCH="drinking water"` runs a search and `MAPS_ROUTE_TO=lat,lon`
plans a route after the start, and both are logged with their times.
`tools/profile.sh` shows where CPU time goes.

AsteroidOS turns off the second CPU core of some watches. The app turns it on
while it's on the screen, which `asteroid-nav.tmpfiles.conf` allows.
