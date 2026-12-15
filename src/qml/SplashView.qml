// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls

/*
 * Covers the screen until the map is drawn. The dots move in steps, because
 * drawing a smooth animation slows down loading: it doubled the time CoMaps
 * takes to start.
 */
Rectangle {
    id: splash

    property bool done: false

    gradient: Gradient {
        GradientStop { position: 0; color: "#2e6b3f" }
        GradientStop { position: 1; color: "#0d2416" }
    }
    opacity: done ? 0 : 1
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 250 } }

    // Nothing below is ready for touches yet.
    MouseArea { anchors.fill: parent }

    Icon {
        anchors { centerIn: parent; verticalCenterOffset: -Dims.l(3) }
        width: Dims.l(26)
        height: width
        name: "ios-map-outline"
    }

    Label {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.verticalCenter; topMargin: Dims.l(13) }
        text: "Navigator"
        font.pixelSize: Dims.l(7)
    }

    Image {
        id: spinner
        anchors.centerIn: parent
        width: Dims.l(60)
        height: width
        sourceSize: Qt.size(width, height)
        source: "icons/spinner.svg"

        Timer {
            running: splash.visible
            interval: 125
            repeat: true
            onTriggered: spinner.rotation = (spinner.rotation + 45) % 360
        }
    }
}
