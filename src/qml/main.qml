// SPDX-License-Identifier: GPL-3.0-or-later
import QtCore
import QtQuick
import org.asteroid.controls
import Maps

// Not Application: its animated background would keep the watch busy below the map, where nobody sees it.
Application_p {
    id: app

    anchors.fill: parent

    /// Called by LayerStack to point out gestures. The map has no place for that.
    function animIndicators() {}

    Settings {
        id: options
        property bool keepScreenOn: false
    }

    Rectangle { anchors.fill: parent; color: "black" }

    // Created after the splash screen is visible, when the engine is there.
    Loader {
        id: content
        anchors.fill: parent
        active: Engine.started
        sourceComponent: Item {
            LayerStack {
                id: layers
                firstPage: Component { MapPage {} }
                win: app
            }

            AmbientView {
                anchors.fill: parent
                z: 100
            }

            Connections {
                target: Engine
                function onWifiNeeded() { layers.push(wifiPage) }
            }

            Component { id: wifiPage; WifiPage {} }
        }
    }

    SplashView {
        anchors.fill: parent
        done: Engine.mapDrawn
    }

    Loader {
        id: services
        active: Engine.started
        source: "WatchServices.qml"
        onLoaded: item.keepScreenOn = Qt.binding(function() { return options.keepScreenOn })
    }
}
