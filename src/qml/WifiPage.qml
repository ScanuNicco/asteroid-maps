// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

/*
 * Asks before turning on Wi-Fi for a download. Leaving the page means no.
 */
Item {
    id: page

    property var pop
    property int depth
    property bool accepted: false

    Component.onDestruction: if (!accepted) Engine.cancelWaitingDownloads()

    Rectangle { anchors.fill: parent; color: "black" }

    Column {
        anchors.centerIn: parent
        spacing: Dims.l(3)

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Wi-Fi is off"
            font.pixelSize: Dims.l(8)
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Dims.l(72)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: "#bbbbbb"
            text: "Turn it on to download? It turns off again when the download is done."
            font.pixelSize: Dims.l(5.5)
        }
        IconButton {
            anchors.horizontalCenter: parent.horizontalCenter
            iconName: "ios-checkmark-circle-outline"
            onClicked: {
                if (page.accepted)
                    return
                page.accepted = true
                Engine.connectWifi()
                page.pop()
            }
        }
    }
}
