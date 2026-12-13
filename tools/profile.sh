#!/bin/bash
# Sample where the app spends CPU time, see src/profiler.h. Start it with MAPS_PROFILE=/tmp/prof.txt first.
# Usage: tools/profile.sh OUT "adb shell command to run while sampling"; then tools/profile-report.py OUT 30 80
A="adb${WATCH:+ -s $WATCH} shell"; G='ps -o pid,args | grep "[a]steroid-maps.so" | grep -v invoker | awk "{print \$1}" | head -n 1'
$A "rm -f /tmp/prof.txt; kill -USR2 \$($G); sleep 0.3; $2; kill -USR2 \$($G); sleep 3"; adb${WATCH:+ -s $WATCH} pull /tmp/prof.txt $1 | tail -1
