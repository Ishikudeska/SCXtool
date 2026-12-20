pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// A loadout's slots as compact rows under section headings: the slot, what is
// in it, and the one figure that matters most for it. Clicking a row that can
// change emits pick().
//
// `sections` is the controllers' shape: [{title, cards: [{rows: [{path, label,
// size, depth, editable, item: {name, maker, grade, cls, stats}}]}]}], where a
// card is a slot with what hangs off it (a weapon and its attachments).
ColumnLayout {
    id: list

    property var sections: []
    property string emptyText: qsTr("loadout.empty_slot")
    // Stat keys in order of preference for each row's headline figure.
    property var headline: []
    // A second figure every row shows when it has it, such as weight.
    property string extra: ""

    signal pick(string path, string label)

    function statFor(item, keys) {
        if (!item)
            return null
        for (const key of keys) {
            const stat = item.stats.find(s => s.key === key)
            if (stat)
                return stat
        }
        return null
    }

    spacing: 16

    Repeater {
        model: list.sections
        delegate: ColumnLayout {
            id: section
            required property var modelData
            Layout.fillWidth: true
            spacing: 6

            Label {
                Layout.leftMargin: 4
                text: section.modelData.title.toUpperCase()
                color: Theme.placeholder
                font.pixelSize: Theme.smallFont
                font.weight: Font.DemiBold
                font.letterSpacing: 1.2
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: groups.implicitHeight + 8
                color: Theme.panel
                border.color: Theme.border
                radius: Theme.radiusLarge

                ColumnLayout {
                    id: groups
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 4
                    spacing: 0

                    Repeater {
                        model: section.modelData.cards
                        delegate: ColumnLayout {
                            id: group
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            spacing: 0

                            Rectangle {
                                visible: group.index > 0
                                Layout.fillWidth: true
                                Layout.leftMargin: 10
                                Layout.rightMargin: 10
                                Layout.topMargin: 3
                                Layout.bottomMargin: 3
                                implicitHeight: 1
                                color: Theme.border
                            }

                            Repeater {
                                model: group.modelData.rows
                                delegate: Rectangle {
                                    id: row
                                    required property var modelData
                                    readonly property var item: modelData.item
                                    readonly property bool child: modelData.depth > 0
                                    readonly property bool canChange: modelData.editable
                                    readonly property var lead: list.statFor(item, list.headline)
                                    readonly property var second: list.extra !== ""
                                                                  ? list.statFor(item, [list.extra]) : null
                                    readonly property int indent: child ? 22 : 0

                                    Layout.fillWidth: true
                                    implicitHeight: child && !item ? 32 : 46
                                    radius: Theme.radius
                                    color: rowHover.hovered && canChange ? Theme.raised : "transparent"

                                    HoverHandler {
                                        id: rowHover
                                        cursorShape: row.canChange ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    }
                                    TapHandler {
                                        enabled: row.canChange
                                        onTapped: list.pick(row.modelData.path, row.modelData.label)
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10 + row.indent
                                        anchors.rightMargin: 8
                                        spacing: 12

                                        ColumnLayout {
                                            Layout.preferredWidth: 150 - row.indent
                                            Layout.maximumWidth: 150 - row.indent
                                            spacing: 0
                                            Label {
                                                Layout.fillWidth: true
                                                text: row.modelData.label
                                                color: Theme.dim
                                                font.pixelSize: row.child ? Theme.smallFont + 1 : Theme.fontSize
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                visible: text !== "" && !(row.child && !row.item)
                                                text: row.modelData.size
                                                color: Theme.placeholder
                                                font.pixelSize: Theme.smallFont
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 1
                                            Label {
                                                Layout.fillWidth: true
                                                text: row.item ? row.item.name : list.emptyText
                                                color: row.item ? Theme.title : Theme.placeholder
                                                font.weight: row.item ? Font.DemiBold : Font.Normal
                                                font.pixelSize: row.child && row.item ? Theme.fontSize - 1
                                                                                      : Theme.fontSize
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                visible: text !== ""
                                                text: row.item ? [row.item.maker, row.item.cls,
                                                                  row.item.grade ? App.fmt(qsTr("loadout.grade"),
                                                                                           { grade: row.item.grade })
                                                                                 : ""]
                                                                 .filter(s => s !== undefined && s !== "")
                                                                 .join("  ·  ")
                                                               : ""
                                                color: Theme.placeholder
                                                font.pixelSize: Theme.smallFont
                                                elide: Text.ElideRight
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.preferredWidth: 110
                                            spacing: 0
                                            Label {
                                                Layout.alignment: Qt.AlignRight
                                                text: row.lead ? row.lead.value : ""
                                                color: Theme.text
                                                font.weight: Font.DemiBold
                                            }
                                            Label {
                                                Layout.alignment: Qt.AlignRight
                                                text: row.lead ? row.lead.label : ""
                                                color: Theme.placeholder
                                                font.pixelSize: Theme.smallFont
                                            }
                                        }

                                        Label {
                                            visible: list.extra !== ""
                                            Layout.preferredWidth: 64
                                            horizontalAlignment: Text.AlignRight
                                            text: row.second ? row.second.value : ""
                                            color: Theme.dim
                                        }

                                        Label {
                                            Layout.preferredWidth: 12
                                            opacity: row.canChange ? 1 : 0
                                            text: "›"
                                            color: rowHover.hovered ? Theme.accent : Theme.placeholder
                                            font.pixelSize: 20
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
