// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls

/*
 * Shows the position in a long list at the right edge of the round screen.
 * Dragging it goes through the whole list, with the first letter to aim by.
 */
Item {
    id: handle

    required property ListView list
    /// Function that returns the text to show for a row
    required property var letterAt

    readonly property real scrollRange: Math.max(1, list.contentHeight - list.height)
    readonly property real listPosition: Math.min(1, Math.max(0, (list.contentY - list.originY) / scrollRange))
    property real dragPosition: 0

    anchors.fill: parent
    visible: list.contentHeight > 5 * list.height

    function goTo(position) {
        dragPosition = Math.min(1, Math.max(0, position))
        var row = Math.round(dragPosition * (list.count - 1))
        letter.text = letterAt(row)
        list.positionViewAtIndex(row, ListView.Center)
    }

    Rectangle {
        readonly property real angle: ((area.pressed ? handle.dragPosition : handle.listPosition) - 0.5) * 70
        readonly property real distance: handle.width / 2 - Dims.l(3)
        x: handle.width / 2 + distance * Math.cos(angle * Math.PI / 180) - width / 2
        y: handle.height / 2 + distance * Math.sin(angle * Math.PI / 180) - height / 2
        width: area.pressed ? Dims.l(4) : Dims.l(2.5)
        height: Dims.l(16)
        radius: width / 2
        rotation: angle
        antialiasing: true
        color: area.pressed ? "#0381fe" : "#80ffffff"
    }

    Rectangle {
        anchors.centerIn: parent
        visible: area.pressed
        width: Dims.l(34)
        height: width
        radius: width / 2
        color: "#f0262626"

        Label {
            id: letter
            anchors.centerIn: parent
            font.pixelSize: Dims.l(18)
        }
    }

    MouseArea {
        id: area
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        // The same range as the handle, and left of it only as far as the icons in the rows.
        width: Dims.l(13)
        height: Dims.l(70)
        preventStealing: true
        onPressed: function(mouse) {
            handle.list.cancelFlick()
            handle.goTo(position(mouse.y))
        }
        onPositionChanged: function(mouse) { handle.goTo(position(mouse.y)) }

        function position(y) { return (y / height - 0.5) / 0.77 + 0.5 }
    }
}
