// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Nemo.Configuration
import org.asteroid.controls
import Maps

Item {
    id: page

    property bool choosingMode: false
    readonly property int route: Engine.routeState
    readonly property bool navigating: route === Engine.Navigating

    readonly property var modeIcons: ["ios-walk", "ios-bicycle", "ios-car"]

    function modeItem(mode) {
        return {
            icon: modeIcons[mode],
            active: Engine.travelMode === mode,
            trigger: function() {
                Engine.travelMode = mode
                page.choosingMode = false
            }
        }
    }

    readonly property var positionItem: ({
        // The same steps as in CoMaps: search, show, follow, follow and turn the map.
        icon: Engine.positionMode === Engine.FollowingHeading ? "ios-compass"
            : Engine.positionMode === Engine.NoPosition ? "ios-locate-outline"
            : Engine.positionMode === Engine.Searching ? "ios-more" : "ios-locate",
        active: Engine.positionMode === Engine.Following || Engine.positionMode === Engine.FollowingHeading,
        trigger: Engine.nextPositionMode
    })
    readonly property var cancelItem: ({ icon: "ios-close", trigger: Engine.stopRoute })

    readonly property var barItems: {
        switch (route) {
        case Engine.Building:
        case Engine.WaitingForPosition:
            return [cancelItem]
        case Engine.MapsNeeded:
            return [cancelItem, { icon: "ios-download", active: true, trigger: Engine.downloadRouteMaps }]
        case Engine.Failed:
            return [cancelItem, modeItem(0), modeItem(1), modeItem(2),
                    { icon: "ios-refresh", trigger: Engine.retryRoute }]
        case Engine.Planned:
            return [cancelItem, modeItem(0), modeItem(1), modeItem(2),
                    { icon: "ios-navigate", active: true, highlight: "#1e9e4a", trigger: Engine.startNavigation }]
        case Engine.Navigating:
            return [cancelItem, positionItem]
        case Engine.Arrived:
            return [{ icon: "ios-checkmark", active: true, trigger: Engine.stopRoute }]
        }
        if (Engine.placeSelected)
            return [{ icon: "ios-close", trigger: Engine.closePlace },
                    { icon: "ios-navigate", active: true, trigger: Engine.routeToPlace }]
        if (choosingMode)
            return [modeItem(0), modeItem(1), modeItem(2)]
        return [{ icon: "ios-search", trigger: function() { layers.push(searchPage) } },
                { icon: modeIcons[Engine.travelMode], trigger: function() { page.choosingMode = true } },
                positionItem,
                { icon: "ios-menu", trigger: function() { layers.push(menuPage) } }]
    }

    ConfigurationValue {
        id: use12h
        key: "/org/asteroidos/settings/use-12h-format"
        defaultValue: false
    }

    // Touching the map makes room for it. Controls come back a moment after the finger lifts.
    property bool controlsHidden: false
    Timer { id: hideDelay; interval: 120; onTriggered: page.controlsHidden = true }
    Timer { id: showDelay; interval: 500; onTriggered: page.controlsHidden = false }

    MapItem {
        id: map
        anchors.fill: parent
        // The arc hides the lowest part of the screen, and the left is the only free edge.
        compassPosition: Qt.point(Dims.l(11), height / 2)
        rulerPosition: Qt.point(width / 2, Dims.l(75))
        visibleArea: {
            // Route and place pictures need some distance to the edges of the screen.
            var top = topPanel.title !== "" ? topPanel.height : Dims.l(22)
            return page.route === Engine.Planned ? Qt.rect(Dims.l(14), top + Dims.l(13), Dims.l(72), Dims.l(59) - top)
                                                 : Qt.rect(0, top, width, Dims.l(78) - top)
        }

        onInteractingChanged: {
            if (interacting) {
                page.choosingMode = false
                showDelay.stop()
                hideDelay.start()
            } else {
                hideDelay.stop()
                showDelay.start()
            }
        }
    }

    TopPanel {
        id: topPanel

        readonly property bool missingMap: Engine.missingMapName !== "" && Engine.routeState === Engine.NoRoute
                                           && !Engine.placeSelected

        shown: title !== "" && !(page.controlsHidden && !page.navigating)
        warning: page.navigating && Engine.offRoute

        picture: page.navigating ? Engine.turnIcon : ""
        pictureText: page.navigating && Engine.roundaboutExit > 0 ? Engine.roundaboutExit : ""

        title: {
            switch (page.route) {
            case Engine.WaitingForPosition: return "Waiting for GPS"
            case Engine.Building: return "Planning route"
            case Engine.Planned: return Engine.timeLeft + " · " + Engine.distanceLeft
            case Engine.Navigating: return Engine.turnDistance
            case Engine.Arrived: return "You've arrived"
            case Engine.MapsNeeded: return "Maps needed"
            case Engine.Failed: return "No route"
            }
            return Engine.placeSelected ? Engine.placeTitle : missingMap ? Engine.missingMapName : ""
        }
        detail: {
            switch (page.route) {
            case Engine.WaitingForPosition: return "Best with a clear view of the sky"
            case Engine.Building:
            case Engine.Planned: return Engine.destination
            case Engine.Navigating: return Engine.offRoute ? "Off route" : Engine.nextStreet
            case Engine.Arrived: return ""
            case Engine.MapsNeeded:
                return Engine.connecting ? "Connecting to Wi-Fi…"
                     : Engine.downloadsWaiting ? "No Wi-Fi connection" : Engine.routeMissingMaps.join(", ")
            case Engine.Failed: return Engine.routeError
            }
            if (Engine.placeSelected)
                return Engine.placeSubtitle
            if (!missingMap)
                return ""
            if (Engine.missingMapWaiting)
                return Engine.connecting ? "Connecting to Wi-Fi…" : "No Wi-Fi · Tap to retry"
            if (Engine.missingMapProgress >= 0)
                return "Downloading " + Math.round(Engine.missingMapProgress * 100) + "%"
            return (Engine.missingMapFailed ? "Failed · Tap to retry · " : "Tap to download · ") + Engine.missingMapSize
        }
        footer: {
            if (page.route === Engine.Planned)
                return Engine.ascent !== "" ? "↑ " + Engine.ascent + "   ↓ " + Engine.descent : ""
            if (page.navigating)
                return Engine.distanceLeft + " · " + Qt.formatTime(Engine.arrivalTime, use12h.value ? "h:mm AP" : "HH:mm")
            if (page.route === Engine.NoRoute && Engine.placeSelected)
                return [Engine.placeDistance, Engine.placeAddress].filter(function(t) { return t !== "" }).join(" · ")
            return ""
        }
        progress: page.route === Engine.Building ? Engine.buildProgress / 100
                : page.navigating ? Engine.routeProgress
                : missingMap ? Engine.missingMapProgress : -1

        onClicked: if (missingMap && Engine.missingMapProgress < 0) Engine.downloadMissingMap()
    }

    ArcBar {
        anchors.fill: parent
        centerAngle: 90
        shown: Engine.ready && !page.controlsHidden
        items: page.barItems
    }

    ArcBar {
        anchors.fill: parent
        centerAngle: 0
        shown: Engine.ready && !page.controlsHidden && !page.choosingMode
               // Five buttons reach too far up to leave room.
               && page.barItems.length < 5
        items: [{ icon: "ios-add", trigger: Engine.zoomIn }, { icon: "ios-remove", trigger: Engine.zoomOut }]
    }

    Component { id: searchPage; SearchPage {} }
    Component { id: menuPage; MenuPage {} }
}
