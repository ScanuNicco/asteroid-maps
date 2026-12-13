#!/bin/bash
# Run the host build on a virtual display and take screenshots.
# Usage: tools/host/shot.sh OUT_PREFIX "ACTIONS"
# ACTIONS is a list like "wait 5; shot a; tap 200 360; wait 1; shot b".
# Set GPS=lat,lon[,speed] for a simulated position. State is kept in build/home.
cd "$(dirname "$0")/../.."
mkdir -p build/home
cat > build/shot-inner.sh <<'I'
#!/bin/bash
export HOME=$PWD/build/home XDG_RUNTIME_DIR=/tmp DISPLAY=:7 LIBGL_ALWAYS_SOFTWARE=1 QT_QPA_PLATFORM=xcb
export QT_XCB_GL_INTEGRATION=xcb_egl QT_IM_MODULE=qtvirtualkeyboard
Xvfb :7 -screen 0 400x400x24 +extension GLX >/dev/null 2>&1 & sleep 1
./build/host/asteroid-maps > "$1.log" 2>&1 & APP=$!
shot() { import -window root "$OUT-$1.png"; }
tap() { xdotool mousemove $1 $2 sleep 0.05 mousedown 1 sleep 0.08 mouseup 1; }
drag() { xdotool mousemove $1 $2 mousedown 1; for i in 1 2 3 4 5 6 7 8 9 10; do xdotool mousemove $(($1+($3-$1)*i/10)) $(($2+($4-$2)*i/10)); sleep 0.03; done; [ "$5" = hold ] || xdotool mouseup 1; }
key() { xdotool type --delay 80 "$*"; }
wait() { sleep $1; }
OUT=$1; eval "$2"
kill -0 $APP 2>/dev/null && echo "still running, RSS $(awk '/VmRSS/{print $2/1024 " MB"}' /proc/$APP/status)" || echo "app died"
kill $APP; sleep 1
I
PODMAN_ARGS="-e MAPS_SIMULATE=${GPS:-} -e QT_LOGGING_RULES" exec tools/host/run.sh bash build/shot-inner.sh "$@"
