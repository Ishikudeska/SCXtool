import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// A headline number with a caption. `emphasis` marks the one that matters most.
ColumnLayout {
    id: stat

    property string value
    property string caption
    property bool emphasis: false
    property color valueColor: emphasis ? Theme.accent : Theme.title

    visible: value !== ""
    Layout.fillWidth: true
    Layout.preferredWidth: 100
    spacing: 1

    Label {
        text: stat.value
        color: stat.valueColor
        font.pixelSize: 24
        font.weight: Font.DemiBold
        font.letterSpacing: -0.3
    }
    Label {
        text: stat.caption
        color: Theme.placeholder
        font.pixelSize: Theme.smallFont
        font.letterSpacing: 0.3
    }
}
