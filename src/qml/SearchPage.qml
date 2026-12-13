// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.VirtualKeyboard
import org.asteroid.controls
import Maps

Item {
    id: page

    property var pop
    property int depth

    // Queries are category names from CoMaps' categories.txt.
    readonly property var categories: [
        { query: "Water", icon: "ios-water" },
        { query: "Toilet", icon: "ios-man" },
        { query: "Where to eat", icon: "ios-restaurant" },
        { query: "Groceries", icon: "ios-cart" },
        { query: "Sights", icon: "ios-camera" },
        { query: "Hotel", icon: "ios-bed" },
        { query: "Transport", icon: "ios-bus" },
        { query: "Parking", icon: "ios-car" },
        { query: "Gas", icon: "ios-speedometer" },
        { query: "Pharmacy", icon: "ios-medkit" }
    ]
    property bool showCategories: field.text === "" && !results.searching && results.count === 0

    function leave() {
        page.forceActiveFocus()
        page.pop()
    }

    Rectangle { anchors.fill: parent; color: "black" }

    SearchModel { id: results }

    // Wait for a pause in typing: searching is heavy on a watch.
    Timer {
        id: typing
        interval: 400
        onTriggered: results.search(field.text, false)
    }

    ListView {
        id: list
        anchors.fill: parent
        visible: !keyboard.active
        cacheBuffer: height
        model: page.showCategories ? page.categories : results
        header: Item { width: 1; height: Dims.l(31) }
        footer: Item { width: 1; height: Dims.l(24) }
        delegate: page.showCategories ? categoryRow : resultRow
    }

    Component {
        id: categoryRow
        ListItem {
            required property var modelData
            title: modelData.query
            iconName: modelData.icon
            height: Dims.l(18)
            labelFontSize: Dims.l(7)
            onClicked: results.search(modelData.query, true)
        }
    }

    Component {
        id: resultRow
        Item {
            id: row

            required property int index
            required property string title
            required property string subtitle
            required property string distance
            required property string suggestion

            width: ListView.view.width
            height: Dims.l(21)

            HighlightBar {
                onClicked: {
                    if (row.suggestion !== "") {
                        field.text = row.suggestion
                        results.search(row.suggestion, false)
                        return
                    }
                    results.open(row.index)
                    page.leave()
                }
            }

            Column {
                anchors { verticalCenter: parent.verticalCenter; horizontalCenter: parent.horizontalCenter }
                width: Dims.l(76)

                Label {
                    width: parent.width
                    text: row.title
                    font.pixelSize: Dims.l(7)
                }
                Label {
                    width: parent.width
                    color: "#bbbbbb"
                    font.pixelSize: Dims.l(5)
                    text: [row.distance, row.subtitle].filter(function(t) { return t !== "" }).join(" · ")
                }
            }
        }
    }

    Label {
        anchors.centerIn: parent
        visible: !keyboard.active && !page.showCategories && results.count === 0
        text: results.searching ? "Searching…" : "Nothing found"
        color: "#bbbbbb"
        font.pixelSize: Dims.l(7)
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: Dims.l(28)
        visible: !keyboard.active
        gradient: Gradient {
            GradientStop { position: 0.75; color: "black" }
            GradientStop { position: 1; color: "transparent" }
        }
    }

    TextField {
        id: field
        anchors.horizontalCenter: parent.horizontalCenter
        y: Dims.l(8)
        width: Dims.l(58)
        previewText: "Search"
        inputMethodHints: Qt.ImhNoPredictiveText
        onTextChanged: if (keyboard.active) typing.restart()
        // Enter shows the results that the keyboard hides.
        Keys.onReturnPressed: submit()
        Keys.onEnterPressed: submit()

        function submit() {
            typing.stop()
            results.search(text, false)
            page.forceActiveFocus()
        }
    }

    InputPanel {
        id: keyboard
        z: 99
        visible: active
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        externalLanguageSwitchEnabled: false
    }
}
