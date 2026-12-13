// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.asteroid.controls
import Maps

/*
 * Maps on the watch when onDevice is set, otherwise the maps to download
 * inside parentId.
 */
Item {
    id: page

    property var pop
    property int depth
    property bool onDevice: false
    property string parentId
    property string title

    Rectangle { anchors.fill: parent; color: "black" }

    CountryModel {
        id: countries
        onDevice: page.onDevice
        parentId: page.parentId
    }

    ListView {
        id: list
        anchors.fill: parent
        model: countries
        // A row takes longer to make than a frame may last, so they are used again.
        reuseItems: true
        cacheBuffer: height
        // It's a long way from A to Z.
        maximumFlickVelocity: 6000
        flickDeceleration: 1200
        header: Item { width: 1; height: Dims.l(20) }
        footer: Item {
            width: list.width
            height: page.onDevice ? addMap.height + Dims.l(22) : Dims.l(22)

            LabeledActionButton {
                id: addMap
                visible: page.onDevice
                width: parent.width
                height: Dims.l(20)
                iconSize: Dims.l(12)
                text: "Add maps"
                icon: "ios-add-circle-outline"
                onClicked: layers.push(countryPage, { title: "Add maps" })
            }
        }

        delegate: Item {
            id: row

            required property string mapId
            required property string name
            required property string size
            required property int mapState
            required property real progress
            required property bool isGroup

            readonly property bool busy: mapState === CountryModel.Downloading || mapState === CountryModel.Queued
                                         || mapState === CountryModel.WaitingForNetwork

            width: list.width
            height: Dims.l(21)

            HighlightBar {
                onClicked: {
                    if (row.isGroup) {
                        layers.push(countryPage, { parentId: row.mapId, title: row.name })
                        return
                    }
                    switch (row.mapState) {
                    case CountryModel.Downloading:
                    case CountryModel.Queued:
                        countries.cancel(row.mapId)
                        break
                    case CountryModel.WaitingForNetwork:
                        if (Engine.connecting)
                            countries.cancel(row.mapId)
                        else
                            countries.download(row.mapId)
                        break
                    case CountryModel.Downloaded:
                        layers.push(removePage, { mapId: row.mapId, name: row.name, size: row.size })
                        break
                    case CountryModel.UpdateAvailable:
                        countries.update(row.mapId)
                        break
                    default:
                        countries.download(row.mapId)
                    }
                }
            }

            Column {
                anchors {
                    left: parent.left
                    leftMargin: Dims.l(15)
                    right: action.left
                    rightMargin: Dims.l(2)
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    text: row.name
                    // Elided already. Clipping each text would only cost time.
                    clip: false
                    font.pixelSize: Dims.l(7)
                }
                Label {
                    width: parent.width
                    clip: false
                    color: row.mapState === CountryModel.DownloadFailed ? "#ff7070" : "#bbbbbb"
                    font.pixelSize: Dims.l(5)
                    text: {
                        switch (row.mapState) {
                        case CountryModel.Downloading: return Math.round(row.progress * 100) + "% of " + row.size
                        case CountryModel.Queued: return "Waiting"
                        case CountryModel.WaitingForNetwork:
                            return Engine.connecting ? "Connecting to Wi-Fi…" : "No Wi-Fi, tap to retry"
                        case CountryModel.UpdateAvailable: return "Update · " + row.size
                        case CountryModel.DownloadFailed: return "Failed, tap to retry"
                        }
                        return row.size
                    }
                }
            }

            Icon {
                id: action
                anchors { right: parent.right; rightMargin: Dims.l(13); verticalCenter: parent.verticalCenter }
                width: Dims.l(10)
                height: width
                name: row.isGroup ? "ios-arrow-forward"
                    : row.mapState === CountryModel.WaitingForNetwork && !Engine.connecting ? "ios-refresh"
                    : row.busy ? "ios-close-circle-outline"
                    : row.mapState === CountryModel.Downloaded ? (page.onDevice ? "ios-trash-outline" : "ios-checkmark-circle")
                    : row.mapState === CountryModel.UpdateAvailable || row.mapState === CountryModel.DownloadFailed ? "ios-refresh"
                    : "ios-download-outline"
            }

            Rectangle {
                visible: row.mapState === CountryModel.Downloading
                anchors { left: parent.left; bottom: parent.bottom }
                width: parent.width * row.progress
                height: Dims.l(1)
                color: "#0381fe"
            }
        }
    }

    Label {
        visible: page.onDevice && countries.count === 0
        anchors { centerIn: parent; verticalCenterOffset: Dims.l(14) }
        width: Dims.l(70)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: "#bbbbbb"
        text: "Maps you add work without internet. Downloads use Wi-Fi."
        font.pixelSize: Dims.l(6)
    }

    PageHeader { text: page.title }

    ScrollHandle {
        list: list
        letterAt: function(row) { return countries.letterAt(row) }
    }

    // Not inline: a component can't contain itself.
    Component {
        id: countryPage
        Loader {
            id: loader
            property var pop
            property int depth
            property string parentId
            property string title
            Component.onCompleted: setSource("CountryPage.qml", {
                parentId: Qt.binding(function() { return loader.parentId }),
                title: Qt.binding(function() { return loader.title })
            })
        }
    }

    Component {
        id: removePage
        Item {
            id: remove
            property var pop
            property int depth
            property string mapId
            property string name
            property string size

            Rectangle { anchors.fill: parent; color: "black" }
            Column {
                anchors.centerIn: parent
                spacing: Dims.l(4)
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Dims.l(76)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: "Delete " + remove.name + "?"
                    font.pixelSize: Dims.l(7)
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Frees " + remove.size
                    color: "#bbbbbb"
                    font.pixelSize: Dims.l(5.5)
                }
                IconButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    iconName: "ios-trash-circle"
                    onClicked: {
                        countries.remove(remove.mapId)
                        remove.pop()
                    }
                }
            }
        }
    }
}
