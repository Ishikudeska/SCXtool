import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// A label on the left and its value on the right; hidden when there's no value.
RowLayout {
    id: row

    property string label
    property string value
    property color valueColor: Theme.text

    visible: value !== ""
    Layout.fillWidth: true
    spacing: 10

    Label {
        text: row.label
        color: Theme.dim
        Layout.fillWidth: true
        elide: Text.ElideRight
    }
    Label {
        text: row.value
        color: row.valueColor
        font.weight: Font.DemiBold
    }
}
