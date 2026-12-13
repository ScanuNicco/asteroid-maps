// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Nemo.KeepAlive
import Nemo.Ngf
import Maps

/*
 * Vibration and power management. Separate from main.qml because these
 * modules only exist on the watch.
 */
Item {
    property bool keepScreenOn: false

    // Without this the watch suspends when the screen turns off: turn alerts and downloads would stop.
    KeepAlive { enabled: Engine.busy }

    DisplayBlanking { preventBlanking: keepScreenOn && Qt.application.state === Qt.ApplicationActive }

    NonGraphicalFeedback { id: gentle; event: "press" }
    NonGraphicalFeedback { id: strong; event: "notif_strong" }

    Connections {
        target: Engine
        function onTurnAlert(now) { (now ? strong : gentle).play() }
    }
}
