#!/bin/bash
# Put together the org.asteroid.* QML modules for the host build: the real
# controls from qml-asteroid, with stand-ins for the parts written in C++.
set -e
cd "$(dirname "$0")/../../build"
[ -d qml-asteroid ] || git clone -q --depth 1 https://github.com/AsteroidOS/qml-asteroid.git
[ -d asteroid-icons-ion ] || git clone -q --depth 1 https://github.com/AsteroidOS/asteroid-icons-ion.git

C=imports/org/asteroid/controls; U=imports/org/asteroid/utils
rm -rf imports; mkdir -p "$C" "$U"
cp qml-asteroid/src/controls/qml/*.qml "$C"
icons=$(dirname "$(find "$PWD/asteroid-icons-ion" -name ios-search.svg | head -1)")

cat > "$C/Application_p.qml" <<'Q'
import QtQuick
Item { property bool overridesSystemGestures; function setOverridesSystemGestures(on) { overridesSystemGestures = on } }
Q
cat > "$C/FlatMesh.qml" <<'Q'
import QtQuick
Rectangle { property color centerColor; property color outerColor; property bool animated; color: centerColor }
Q
cat > "$C/Icon.qml" <<Q
import QtQuick
import QtQuick.Effects
Item {
    id: icon
    property string name
    property color color: "white"
    Image { id: img; anchors.fill: parent; visible: false; sourceSize: Qt.size(width, height)
            source: icon.name ? "file://$icons/" + icon.name + ".svg" : "" }
    MultiEffect { anchors.fill: parent; source: img; brightness: 1; colorization: 1; colorizationColor: icon.color }
}
Q
{ echo "module org.asteroid.controls"; for f in "$C"/*.qml; do n=$(basename "$f" .qml)
  [ "$n" = Dims ] && echo "singleton Dims 1.0 Dims.qml" || echo "$n 1.0 $n.qml"; done; } > "$C/qmldir"

cat > "$U/DeviceSpecs.qml" <<'Q'
pragma Singleton
import QtQuick
QtObject { property bool hasRoundScreen: true; property int flatTireHeight: 0; property real borderGestureWidth: 0.1 }
Q
printf 'module org.asteroid.utils\nsingleton DeviceSpecs 1.0 DeviceSpecs.qml\n' > "$U/qmldir"

N=imports/Nemo/Configuration; mkdir -p "$N"
printf 'import QtQuick\nQtObject { property string key; property var defaultValue; property var value: true }\n' > "$N/ConfigurationValue.qml"
printf 'module Nemo.Configuration\nConfigurationValue 1.0 ConfigurationValue.qml\n' > "$N/qmldir"
