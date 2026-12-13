// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls

/*
 * A row of buttons in a band that follows the edge of the round screen, with a
 * filled circle on the active one. Modeled on the input mode menu of Samsung's
 * One UI watch keyboard.
 *
 * Lies over the whole screen, but only the buttons take touches.
 */
Item {
    id: bar

    /// List of { icon, active, highlight (color), enabled, trigger() }.
    property var items: []
    /// Where the middle of the band is: 0 is 3 o'clock, 90 is 6 o'clock.
    property real centerAngle: 90
    /// Degrees between two buttons.
    property real step: 26.7
    property bool shown: true

    readonly property real bandWidth: side * 0.192
    readonly property color bandColor: "#f0262626"
    readonly property color activeColor: "#0381fe"

    readonly property real side: Math.min(width, height)
    readonly property real arcRadius: (side - bandWidth) / 2
    readonly property int count: items.length
    readonly property real startAngle: centerAngle - (count - 1) * step / 2
    // At the bottom the first button is the leftmost one, so angles run backwards there.
    readonly property bool reversed: centerAngle > 0 && centerAngle < 180

    function angleOf(i) {
        return reversed ? startAngle + (count - 1 - i) * step : startAngle + i * step
    }

    opacity: shown && count > 0 ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 180 } }

    Canvas {
        id: band
        anchors.fill: parent

        property real from: bar.startAngle
        property real to: bar.startAngle + (bar.count - 1) * bar.step
        Behavior on from { NumberAnimation { duration: 160; easing.type: Easing.OutQuad } }
        Behavior on to { NumberAnimation { duration: 160; easing.type: Easing.OutQuad } }
        onFromChanged: requestPaint()
        onToChanged: requestPaint()
        onWidthChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            if (bar.count === 0)
                return
            ctx.strokeStyle = bar.bandColor
            ctx.lineWidth = bar.bandWidth
            ctx.lineCap = "round"
            ctx.beginPath()
            // A lone button is a circle. Arcs of length 0 aren't drawn.
            var end = Math.max(to, from + 0.1)
            ctx.arc(width / 2, height / 2, bar.arcRadius, from * Math.PI / 180, end * Math.PI / 180)
            ctx.stroke()
        }
    }

    Repeater {
        model: bar.items

        MouseArea {
            id: button

            required property int index
            required property var modelData
            readonly property real angle: bar.angleOf(index) * Math.PI / 180
            readonly property bool active: modelData.active === true

            width: bar.bandWidth
            height: width
            x: bar.width / 2 + bar.arcRadius * Math.cos(angle) - width / 2
            y: bar.height / 2 + bar.arcRadius * Math.sin(angle) - height / 2
            enabled: bar.shown && modelData.enabled !== false
            onClicked: modelData.trigger()

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: button.modelData.highlight || bar.activeColor
                opacity: button.active ? 1 : button.containsPress ? 0.45 : 0
                Behavior on opacity { NumberAnimation { duration: 120 } }
            }

            Icon {
                anchors.centerIn: parent
                width: parent.width * 0.52
                height: width
                name: button.modelData.icon
                opacity: button.enabled ? 1 : 0.4
            }
        }
    }
}
