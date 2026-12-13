// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

/*
 * What an always-on display shows when the app stays open for a route or a
 * download: black, with only the next step. The map isn't drawn then.
 */
Rectangle {
    id: view

    readonly property bool navigating: Engine.routeState === Engine.Navigating
    // Moves the picture a little every minute, against burn-in.
    property int shift: 0

    color: "black"
    visible: !Engine.displayOn

    // The compositor only looks for a new picture now and then while the screen is dimmed. Without this it can miss
    // the one change to this view, and keep showing the map for as long as the user stands still.
    Timer {
        interval: 2000
        running: view.visible
        repeat: true
        onTriggered: if (view.Window.window) view.Window.window.update()
    }

    Timer {
        interval: 60000
        running: view.visible
        repeat: true
        onTriggered: ++view.shift
    }

    Column {
        anchors {
            centerIn: parent
            horizontalCenterOffset: ((view.shift * 2) % 5 - 2) * Dims.l(1)
            verticalCenterOffset: ((view.shift * 3) % 5 - 2) * Dims.l(1)
        }
        width: Dims.l(76)
        spacing: Dims.l(2)
        opacity: 0.7

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: view.navigating
            width: Dims.l(30)
            height: width
            sourceSize: Qt.size(width, height)
            source: visible ? "icons/" + Engine.turnIcon + ".svg" : ""
        }

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: view.navigating
            text: Engine.turnDistance
            font.pixelSize: Dims.l(15)
        }

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            font.pixelSize: Dims.l(7)
            text: {
                switch (Engine.routeState) {
                case Engine.Navigating: return Engine.offRoute ? "Off route" : Engine.nextStreet
                case Engine.Arrived: return "You've arrived"
                case Engine.NoRoute: return Engine.busy ? "Downloading maps" : ""
                }
                return Engine.destination
            }
        }
    }
}
