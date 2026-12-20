import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// A titled surface for a group of figures and rows.
Rectangle {
    id: card

    property string title
    property string subtitle
    default property alias content: body.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 28
    color: Theme.panel
    border.color: Theme.border
    radius: Theme.radiusLarge

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: card.title !== "" || card.subtitle !== ""
            Label {
                text: card.title
                color: Theme.title
                font.pixelSize: Theme.headingFont - 1
                font.weight: Font.DemiBold
                visible: text !== ""
            }
            Label {
                Layout.fillWidth: true
                text: card.subtitle
                color: Theme.placeholder
                font.pixelSize: Theme.smallFont
                elide: Text.ElideRight
                visible: text !== ""
            }
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 5
        }
    }
}
