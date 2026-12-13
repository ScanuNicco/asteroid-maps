#!/bin/bash
# Development helper for a watch connected with adb.
#   tools/watch.sh install            install build/ipk/*.ipk
#   tools/watch.sh push-so FILE       replace only the app library
#   tools/watch.sh awake on|off       keep the display on
#   tools/watch.sh start | stop | log | mem
#   tools/watch.sh shot NAME          screenshot into build/shots/NAME.jpg
#   tools/watch.sh touch ARGS...      see touch.py: tap X Y, swipe X1 Y1 X2 Y2 MS, hold X Y MS
set -e
export ANDROID_ADB_SERVER_PORT=${ANDROID_ADB_SERVER_PORT:-5037}
ADB="adb${WATCH:+ -s $WATCH}"  # WATCH=serial picks one of several devices
cd "$(dirname "$0")/.."
sh() { $ADB shell "$@"; }
pid() { sh "ps -o pid,args | grep '[a]steroid-maps.so' | awk '{print \$1}'" | tr -d '\r' | head -1; }

case $1 in
install)
	sh 'rm -rf /home/ceres/ipk; mkdir -p /home/ceres/ipk'
	for f in build/ipk/*.ipk; do
		case $f in *-dbg_*|*-dev_*|*-src_*|*-doc_*) continue ;; esac
		$ADB push "$f" /home/ceres/ipk/ >/dev/null
	done
	sh 'cd /home/ceres/ipk && opkg install --force-reinstall *.ipk; rm -rf /home/ceres/ipk' ;;
push-so) $ADB push "$2" /usr/lib/asteroid-maps.so ;;
awake)
	sh 'systemctl stop maps-awake 2>/dev/null; true'
	[ "$2" = off ] || sh 'cat > /tmp/awake.sh <<X
while true; do
for m in req_display_state_on req_display_blanking_pause; do
dbus-send --system --type=method_call --dest=com.nokia.mce /com/nokia/mce/request com.nokia.mce.request.\$m
done
sleep 4
done
X
systemd-run --unit=maps-awake sh /tmp/awake.sh 2>/dev/null' ;;
start)
	# A unit of its own: logind kills what a su session leaves behind.
	sh 'systemctl reset-failed maps-app 2>/dev/null; systemd-run --unit=maps-app --uid=1000 --gid=1000 --setenv=HOME=/home/ceres \
		--setenv=XDG_RUNTIME_DIR=/run/user/1000 --setenv=DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus \
		invoker --type=asteroid-qt6 /usr/lib/asteroid-maps.so' ;;
stop) sh 'systemctl stop maps-app' ;;
log) sh "journalctl --no-pager -o cat -u maps-app -n ${2:-100}" ;;
mem) p=$(pid); sh "grep -E 'VmRSS|VmHWM|Threads' /proc/$p/status; free -m; top -b -n 1 -p $p 2>/dev/null | tail -1" ;;
shot)
	sh 'rm -f /tmp/shot.jpg; dbus-send --system --print-reply --type=method_call --dest=org.nemomobile.lipstick /org/nemomobile/lipstick/screenshot org.nemomobile.lipstick.saveScreenshot string:/tmp/shot.jpg >/dev/null 2>&1; for i in 1 2 3 4 5 6 7 8 9 10; do [ -s /tmp/shot.jpg ] && break; sleep 0.3; done; sleep 0.2'
	mkdir -p build/shots; $ADB pull /tmp/shot.jpg "build/shots/$2.jpg" >/dev/null ;;
touch) shift; sh '[ -f /tmp/touch.py ]' 2>/dev/null || $ADB push tools/touch.py /tmp/ >/dev/null; sh "python3 /tmp/touch.py $*" ;;
*) sed -n '2,10s/^# \?//p' "$0"; exit 1 ;;
esac
