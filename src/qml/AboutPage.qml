// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

Item {
    property var pop
    property int depth

    Rectangle { anchors.fill: parent; color: "black" }

    Flickable {
        anchors.fill: parent
        contentHeight: text.height + Dims.l(46)

        Label {
            id: text
            y: Dims.l(23)
            anchors.horizontalCenter: parent.horizontalCenter
            width: Dims.l(76)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            elide: Text.ElideNone
            font.pixelSize: Dims.l(5.5)
            text: "Based on CoMaps " + Engine.version + "\ncomaps.app\n\n"
                  + "Map data © OpenStreetMap contributors\nopenstreetmap.org/copyright\n\n"
                  + "Maps from " + Engine.mapDataVersion + "\n\n"
                  + "Routes can be wrong. Take a paper map where a dead battery would be a problem."
        }
    }

    PageHeader { text: "About" }
}
