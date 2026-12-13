// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

/*
 * Information about the current place, route or turn. Fills the top of the
 * round screen, so the map stays visible in the middle.
 */
Rectangle {
    id: panel

    property string title
    property string detail
    property string footer
    /// One of the pictures in icons/, without path and extension.
    property string picture
    property string pictureText
    /// 0 to 1 draws a progress bar at the lower edge, negative hides it.
    property real progress: -1
    property bool shown: title !== ""
    property bool warning: false

    signal clicked()

    anchors {
        left: parent.left
        right: parent.right
        top: parent.top
        topMargin: shown ? 0 : -height
    }
    Behavior on anchors.topMargin { NumberAnimation { duration: 200; easing.type: Easing.OutQuad } }

    height: content.y + content.height + Dims.l(4)
    visible: anchors.topMargin > -height
    color: warning ? "#f0802020" : "#f0262626"

    MouseArea {
        // Also keeps touches from reaching the map.
        anchors.fill: parent
        onClicked: panel.clicked()
    }

    Column {
        id: content
        anchors.horizontalCenter: parent.horizontalCenter
        y: Dims.l(6)
        width: parent.width
        spacing: Dims.l(0.5)

        Row {
            id: mainRow
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Dims.l(2.5)

            Image {
                id: pictureItem
                visible: panel.picture !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: Dims.l(15)
                height: width
                sourceSize: Qt.size(width, height)
                source: visible ? "icons/" + panel.picture + ".svg" : ""

                Label {
                    anchors.centerIn: parent
                    text: panel.pictureText
                    font { pixelSize: Dims.l(5); bold: true }
                }
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                // The screen is narrow up here.
                width: Math.min(implicitWidth, Dims.l(60) - (pictureItem.visible ? pictureItem.width : 0))
                text: panel.title
                // Long routes: "6 h 08 min · 16.8 mi"
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: Dims.l(5)
                font.pixelSize: pictureItem.visible ? Dims.l(10) : Dims.l(7.5)
            }
        }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: text !== ""
            width: Math.min(implicitWidth, Dims.l(76))
            text: panel.detail
            font.pixelSize: Dims.l(5.5)
        }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: text !== ""
            width: Math.min(implicitWidth, Dims.l(84))
            text: panel.footer
            color: "#bbbbbb"
            font.pixelSize: Dims.l(5.5)
        }
    }

    Rectangle {
        visible: panel.progress >= 0
        anchors { left: parent.left; bottom: parent.bottom }
        width: parent.width * Math.min(1, Math.max(0, panel.progress))
        height: Dims.l(1.2)
        color: "#0381fe"
    }
}
