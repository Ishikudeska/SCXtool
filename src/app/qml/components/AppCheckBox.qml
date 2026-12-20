import QtQuick
import QtQuick.Controls
import ScApp

// A styled check box with an optional tooltip and wrapping label.
CheckBox {
    id: control

    property string tip: ""

    hoverEnabled: true
    ToolTip.visible: tip !== "" && hovered
    ToolTip.text: tip
    ToolTip.delay: 600

    contentItem: Text {
        leftPadding: control.indicator.width + control.spacing
        text: control.text
        color: control.enabled ? Theme.text : Theme.disabled
        font.pixelSize: Theme.fontSize
        font.family: control.font.family
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
    }
}
