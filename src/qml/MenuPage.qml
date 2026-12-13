// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

Item {
    id: page

    property var pop
    property int depth

    Rectangle { anchors.fill: parent; color: "black" }

    Flickable {
        anchors.fill: parent
        contentHeight: column.height
        boundsBehavior: Flickable.DragOverBounds

        Column {
            id: column
            width: parent.width

            readonly property real rowHeight: Dims.l(20)

            Item { width: 1; height: Dims.l(20) }

            LabeledActionButton {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Maps"
                icon: "ios-cloud-download"
                onClicked: layers.push(mapsPage)
            }
            LabeledSwitch {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Trails"
                checked: Engine.outdoorMap
                onClicked: Engine.outdoorMap = checked
            }
            LabeledSwitch {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Contour lines"
                checked: Engine.contourLines
                onClicked: Engine.contourLines = checked
            }
            LabeledSwitch {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Dark map"
                checked: Engine.darkMap
                onClicked: Engine.darkMap = checked
            }
            LabeledSwitch {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Miles and feet"
                checked: Engine.imperialUnits
                onClicked: Engine.imperialUnits = checked
            }
            LabeledSwitch {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "Screen always on"
                checked: options.keepScreenOn
                onClicked: options.keepScreenOn = checked
            }
            LabeledActionButton {
                width: parent.width
                height: column.rowHeight
                iconSize: Dims.l(12)
                text: "About"
                icon: "ios-information-circle-outline"
                onClicked: layers.push(aboutPage)
            }

            Item { width: 1; height: Dims.l(20) }
        }
    }

    PageHeader { text: "Options" }

    Component { id: mapsPage; CountryPage { onDevice: true; title: "Maps" } }
    Component { id: aboutPage; AboutPage {} }
}
