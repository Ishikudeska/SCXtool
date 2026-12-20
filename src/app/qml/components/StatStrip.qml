import QtQuick
import QtQuick.Layouts
import ScApp

// A loadout's headline figures in one band above everything else, so they
// stay in view while the gear below changes. Holds Stat items.
Rectangle {
    id: strip

    default property alias content: row.data

    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + 26
    color: Theme.panel
    border.color: Theme.border
    radius: Theme.radiusLarge

    RowLayout {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 24
    }
}
