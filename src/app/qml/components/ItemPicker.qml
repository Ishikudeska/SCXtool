pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// Chooses the item for a loadout slot. Each stat is a column: click its header
// to sort by it, highest first, and click again for lowest first. Every column
// keeps its own direction, and the sort carries over to the next slot that
// shows the same stat.
//
// `controller` provides compatibleItems(path) (a pickerTable) and
// setItem(path, itemId).
Popup {
    id: picker

    property var controller: null
    property string emptyText: qsTr("loadout.empty_slot")
    property string matchText: ""

    property string path
    property string label
    property var columns: []
    property var items: []
    property string filter: ""
    property string sortKey: ""
    property var directions: ({})

    readonly property int nameWidth: 300
    readonly property int columnWidth: 96
    readonly property int tableWidth: nameWidth + columns.length * columnWidth + 12
    readonly property var headers: [{ key: "name", label: qsTr("loadout.picker_item") }].concat(columns)

    readonly property var shown: {
        const q = filter.trim().toLowerCase()
        const list = q === "" ? items.slice()
                              : items.filter(i => (i.name + " " + i.maker + " " + i.cls).toLowerCase().includes(q))
        const key = sortKey
        if (key === "")
            return list
        const dir = direction(key) === "asc" ? 1 : -1
        return list.sort((a, b) => {
            if (key === "name")
                return dir * a.name.localeCompare(b.name)
            const ca = a.cells[key], cb = b.cells[key]
            if (!ca || !cb)
                return ca ? -1 : cb ? 1 : a.name.localeCompare(b.name)
            const byValue = typeof ca.sort === "number" && typeof cb.sort === "number"
                            ? ca.sort - cb.sort : String(ca.value).localeCompare(String(cb.value))
            return byValue !== 0 ? dir * byValue : a.name.localeCompare(b.name)
        })
    }

    function direction(key) {
        return directions[key] ?? (key === "name" ? "asc" : "desc")
    }

    function sortBy(key) {
        const dirs = Object.assign({}, directions)
        dirs[key] = sortKey === key ? (direction(key) === "desc" ? "asc" : "desc") : direction(key)
        directions = dirs
        sortKey = key
        // After the list has taken the new order, or it keeps part of the old offset.
        Qt.callLater(() => list.positionViewAtBeginning())
    }

    function openFor(slotPath, slotLabel) {
        path = slotPath
        label = slotLabel
        const table = controller.compatibleItems(slotPath)
        columns = table.columns ?? []
        items = table.items ?? []
        if (sortKey !== "name" && !columns.some(c => c.key === sortKey))
            sortKey = ""
        filter = ""
        search.text = ""
        list.contentX = 0
        list.contentY = list.originY
        open()
        search.forceActiveFocus()
    }

    // Start on the fitted item, so its rank in the current sort shows.
    onOpened: {
        const i = shown.findIndex(x => x.current)
        if (i >= 0)
            list.positionViewAtIndex(i, ListView.Center)
    }

    function choose(itemId) {
        controller.setItem(path, itemId)
        close()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 40 : 1100, Math.max(640, tableWidth + 30))
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 40 : 640, 680)
    modal: true
    padding: 14
    background: Rectangle {
        color: Theme.panel
        border.color: Theme.borderStrong
        radius: Theme.radiusLarge
    }

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: App.fmt(qsTr("loadout.picker_title"), { slot: picker.label })
            color: Theme.title
            font.pixelSize: Theme.headingFont + 1
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        TextField {
            id: search
            Layout.fillWidth: true
            placeholderText: qsTr("loadout.picker_search")
            onTextEdited: picker.filter = text
        }
        Label {
            Layout.fillWidth: true
            visible: picker.columns.length > 0
            text: qsTr("loadout.picker_sort_hint")
            color: Theme.placeholder
            font.pixelSize: Theme.smallFont
            elide: Text.ElideRight
        }

        Item {
            Layout.fillWidth: true
            implicitHeight: 34
            clip: true

            Row {
                x: -list.contentX
                height: parent.height
                Repeater {
                    model: picker.headers
                    delegate: Item {
                        id: header
                        required property var modelData
                        required property int index
                        readonly property bool active: picker.sortKey === modelData.key
                        width: index === 0 ? picker.nameWidth : picker.columnWidth
                        height: parent.height

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            radius: Theme.radius
                            color: Theme.raised
                            visible: headerHover.hovered && !header.active
                        }
                        Label {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            text: header.modelData.label
                                  + (header.active ? (picker.direction(header.modelData.key) === "desc" ? " ↓" : " ↑") : "")
                            horizontalAlignment: header.index === 0 ? Text.AlignLeft : Text.AlignRight
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            lineHeight: 0.95
                            color: header.active ? Theme.accent : headerHover.hovered ? Theme.text : Theme.dim
                            font.pixelSize: Theme.smallFont
                            font.weight: Font.DemiBold
                        }
                        HoverHandler {
                            id: headerHover
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: picker.sortBy(header.modelData.key)
                        }
                    }
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.border
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: picker.shown
            contentWidth: Math.max(width, picker.tableWidth)
            flickableDirection: Flickable.AutoFlickIfNeeded
            boundsBehavior: Flickable.StopAtBounds
            spacing: 1
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

            header: ItemDelegate {
                width: Math.max(list.width, picker.tableWidth)
                text: picker.emptyText
                font.italic: true
                onClicked: picker.choose("")
            }

            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                width: Math.max(list.width, picker.tableWidth)
                height: 46
                radius: Theme.radius
                color: modelData.current ? Theme.highlight
                     : rowHover.hovered ? Theme.raised
                     : index % 2 ? Theme.alternateBase : "transparent"

                HoverHandler {
                    id: rowHover
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: picker.choose(row.modelData.id)
                }
                Rectangle {
                    visible: row.modelData.current
                    anchors.verticalCenter: parent.verticalCenter
                    width: 3
                    height: parent.height - 14
                    radius: 1.5
                    color: Theme.accent
                }

                Row {
                    anchors.fill: parent

                    Column {
                        width: picker.nameWidth
                        anchors.verticalCenter: parent.verticalCenter
                        leftPadding: 12
                        rightPadding: 8
                        spacing: 2
                        Row {
                            spacing: 8
                            width: picker.nameWidth - 20
                            Label {
                                width: Math.min(implicitWidth, parent.width - (fits.visible ? fits.width + 8 : 0))
                                text: row.modelData.name
                                color: Theme.title
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Pill {
                                id: fits
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.matches ? picker.matchText : ""
                                tint: Theme.accent
                            }
                        }
                        Label {
                            width: picker.nameWidth - 20
                            text: [row.modelData.size, row.modelData.maker, row.modelData.cls,
                                   row.modelData.grade ? App.fmt(qsTr("loadout.grade"), { grade: row.modelData.grade })
                                                       : ""]
                                  .filter(s => s !== undefined && s !== "").join("  ·  ")
                            color: Theme.placeholder
                            font.pixelSize: Theme.smallFont
                            elide: Text.ElideRight
                        }
                    }

                    Repeater {
                        model: picker.columns
                        delegate: Label {
                            id: cell
                            required property var modelData
                            readonly property var value: row.modelData.cells[modelData.key]
                            readonly property bool sorted: picker.sortKey === modelData.key
                            width: picker.columnWidth
                            height: row.height
                            rightPadding: 10
                            horizontalAlignment: Text.AlignRight
                            verticalAlignment: Text.AlignVCenter
                            text: value ? value.value : "–"
                            color: !value ? Theme.disabled : sorted ? Theme.accent : Theme.text
                            font.weight: sorted ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        Label {
            visible: picker.shown.length === 0
            text: qsTr("loadout.picker_none")
            color: Theme.placeholder
        }
    }
}
